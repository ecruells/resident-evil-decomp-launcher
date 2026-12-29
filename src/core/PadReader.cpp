#include "PadReader.h"

#ifdef _WIN32
#include <windows.h>
#include <mmsystem.h>
#include <xinput.h>
#elif defined(__linux__)
#include <dirent.h>
#include <fcntl.h>
#include <linux/input.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include <cstring>
#include <fstream>
#include <map>
#endif

namespace re1 {

#ifdef _WIN32

// XInput, then the joystick API for what XInput does not know: the same two, in
// the same order, as the game.
struct PadReader::Impl {
    struct CapsEx { XINPUT_CAPABILITIES caps; WORD vid, pid, version, unk1; DWORD unk2; };
    HMODULE dll = LoadLibraryExW(L"xinput1_4.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
    DWORD(WINAPI* getState)(DWORD, XINPUT_STATE*) = nullptr;
    DWORD(WINAPI* getCaps)(DWORD, DWORD, DWORD, CapsEx*) = nullptr;   // export 108, as SDL uses it

    struct Found { bool xinput; UINT index; unsigned vid, pid; int type; };
    std::vector<Found> found;

    Impl() {
        if (!dll) return;
        getState = reinterpret_cast<decltype(getState)>(GetProcAddress(dll, "XInputGetState"));
        getCaps = reinterpret_cast<decltype(getCaps)>(GetProcAddress(dll, reinterpret_cast<LPCSTR>(108)));
    }
    ~Impl() { if (dll) FreeLibrary(dll); }
};

void PadReader::scan(bool changed) {
    if (changed) joyConfigChanged(0);
    m->found.clear();
    for (DWORD i = 0; m->getState && i < XUSER_MAX_COUNT; ++i) {
        XINPUT_STATE s = {};
        if (m->getState(i, &s) != ERROR_SUCCESS) continue;
        Impl::CapsEx c = {};
        if (!m->getCaps || m->getCaps(1, i, 0, &c) != ERROR_SUCCESS) c.vid = c.pid = 0;
        const int type = padcfg::identify(c.vid, c.pid);
        m->found.push_back({true, i, c.vid, c.pid, type < 0 ? padcfg::XBOX : type});
    }
    const size_t xinput = m->found.size();
    for (UINT i = 0; i < joyGetNumDevs(); ++i) {
        JOYCAPSW c = {};
        JOYINFOEX info = {};
        info.dwSize = sizeof(info);
        info.dwFlags = JOY_RETURNALL;
        if (joyGetPosEx(i, &info) != JOYERR_NOERROR || joyGetDevCapsW(i, &c, sizeof(c)) != JOYERR_NOERROR)
            continue;
        // An XInput pad is on this API too, Microsoft's under another product id.
        bool twice = false;
        for (size_t k = 0; k < xinput; ++k)
            twice |= c.wMid == 0x045E || (m->found[k].vid == c.wMid && m->found[k].pid == c.wPid);
        const int type = padcfg::identify(c.wMid, c.wPid);
        if (!twice) m->found.push_back({false, i, c.wMid, c.wPid, type < 0 ? padcfg::GENERIC : type});
    }
}

std::vector<Pad> PadReader::read() {
    std::vector<Pad> pads;
    for (const Impl::Found& f : m->found) {
        unsigned b = 0;
        if (f.xinput) {
            XINPUT_STATE s = {};
            if (m->getState(f.index, &s) != ERROR_SUCCESS) continue;
            static const struct { WORD x; int bit; } k[] = {
                {XINPUT_GAMEPAD_A, padcfg::CROSS},          {XINPUT_GAMEPAD_B, padcfg::CIRCLE},
                {XINPUT_GAMEPAD_X, padcfg::SQUARE},         {XINPUT_GAMEPAD_Y, padcfg::TRIANGLE},
                {XINPUT_GAMEPAD_LEFT_SHOULDER, padcfg::L1}, {XINPUT_GAMEPAD_RIGHT_SHOULDER, padcfg::R1},
                {XINPUT_GAMEPAD_BACK, padcfg::SELECT},      {XINPUT_GAMEPAD_START, padcfg::START},
                {XINPUT_GAMEPAD_LEFT_THUMB, padcfg::L3},    {XINPUT_GAMEPAD_RIGHT_THUMB, padcfg::R3}};
            for (const auto& e : k)
                if (s.Gamepad.wButtons & e.x) b |= 1u << e.bit;
            if (s.Gamepad.bLeftTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) b |= 1u << padcfg::L2;
            if (s.Gamepad.bRightTrigger > XINPUT_GAMEPAD_TRIGGER_THRESHOLD) b |= 1u << padcfg::R2;
        } else {
            JOYINFOEX info = {};
            info.dwSize = sizeof(info);
            info.dwFlags = JOY_RETURNBUTTONS;
            if (joyGetPosEx(f.index, &info) != JOYERR_NOERROR) continue;
            b = padcfg::hidButtons(padcfg::hidOrder(f.vid, f.pid, f.type), info.dwButtons);
        }
        pads.push_back({f.vid, f.pid, f.type, b & padcfg::kButtonMask});
    }
    return pads;
}

#elif defined(__linux__)

// The kernel's own gamepad events: its drivers already name buttons by position.
struct PadReader::Impl {
    struct Node { int fd; input_id id; int type; bool lettered, triggers; };
    std::map<std::string, Node> nodes;   // by path; fd -1 = not a pad, or not ours to read
    ~Impl() { for (auto& n : nodes) if (n.second.fd >= 0) close(n.second.fd); }
};

namespace {
bool bitSet(const unsigned char* b, int n) { return (b[n / 8] >> (n % 8)) & 1; }

bool steamDeck() {
    std::string s;
    std::getline(std::ifstream("/sys/devices/virtual/dmi/id/product_name"), s);
    return s == "Jupiter" || s == "Galileo";
}
}  // namespace

void PadReader::scan(bool) {
    std::map<std::string, Impl::Node> now;
    DIR* d = opendir("/dev/input");
    while (dirent* e = d ? readdir(d) : nullptr) {
        if (std::strncmp(e->d_name, "event", 5) != 0) continue;
        const std::string path = std::string("/dev/input/") + e->d_name;
        const auto old = m->nodes.find(path);
        input_id id = {};
        if (old != m->nodes.end() && old->second.fd >= 0) {
            if (ioctl(old->second.fd, EVIOCGID, &id) >= 0) {
                now[path] = old->second;
                old->second.fd = -1;   // moved
                continue;
            }
        }
        Impl::Node n = {open(path.c_str(), O_RDONLY | O_NONBLOCK | O_CLOEXEC), {}, 0, false, false};
        unsigned char keys[KEY_MAX / 8 + 1] = {}, axes[ABS_MAX / 8 + 1] = {};
        if (n.fd < 0) continue;
        if (ioctl(n.fd, EVIOCGID, &n.id) < 0 || ioctl(n.fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) < 0 ||
            !bitSet(keys, BTN_SOUTH)) {
            close(n.fd);
            continue;
        }
        ioctl(n.fd, EVIOCGBIT(EV_ABS, sizeof(axes)), axes);
        n.type = padcfg::identify(n.id.vendor, n.id.product, steamDeck());
        if (n.type < 0) n.type = padcfg::GENERIC;
        // xpad and hid-steam send BTN_X / BTN_Y for the letters, which are the codes
        // of the upper and left button; the others go by position.
        n.lettered = n.type != padcfg::DUALSHOCK3 && n.type != padcfg::DUALSHOCK4 &&
                     n.type != padcfg::DUALSENSE && n.type != padcfg::SWITCH_PRO;
        n.triggers = !bitSet(keys, BTN_TL2) && bitSet(axes, ABS_Z) && bitSet(axes, ABS_RZ);
        now[path] = n;
    }
    if (d) closedir(d);
    for (auto& n : m->nodes)
        if (n.second.fd >= 0) close(n.second.fd);
    m->nodes = now;
}

std::vector<Pad> PadReader::read() {
    std::vector<Pad> pads;
    for (const auto& e : m->nodes) {
        const Impl::Node& n = e.second;
        unsigned char keys[KEY_MAX / 8 + 1] = {};
        if (ioctl(n.fd, EVIOCGKEY(sizeof(keys)), keys) < 0) continue;   // unplugged
        const struct { int key, bit; } k[] = {
            {BTN_SOUTH, padcfg::CROSS},   {BTN_EAST, padcfg::CIRCLE},
            {n.lettered ? BTN_X : BTN_WEST, padcfg::SQUARE},
            {n.lettered ? BTN_Y : BTN_NORTH, padcfg::TRIANGLE},
            {BTN_TL, padcfg::L1},         {BTN_TR, padcfg::R1},
            {BTN_TL2, padcfg::L2},        {BTN_TR2, padcfg::R2},
            {BTN_SELECT, padcfg::SELECT}, {BTN_START, padcfg::START},
            {BTN_THUMBL, padcfg::L3},     {BTN_THUMBR, padcfg::R3}};
        unsigned b = 0;
        for (const auto& p : k)
            if (bitSet(keys, p.key)) b |= 1u << p.bit;
        const auto pulled = [&](int axis) {
            input_absinfo a = {};
            return n.triggers && ioctl(n.fd, EVIOCGABS(axis), &a) >= 0 &&
                   a.value - a.minimum > (a.maximum - a.minimum) / 8;
        };
        if (pulled(ABS_Z)) b |= 1u << padcfg::L2;
        if (pulled(ABS_RZ)) b |= 1u << padcfg::R2;
        pads.push_back({n.id.vendor, n.id.product, n.type, b});
    }
    return pads;
}

#else

struct PadReader::Impl {};
void PadReader::scan(bool) {}
std::vector<Pad> PadReader::read() { return {}; }

#endif

PadReader::PadReader() : m(new Impl) {}
PadReader::~PadReader() = default;

}  // namespace re1
