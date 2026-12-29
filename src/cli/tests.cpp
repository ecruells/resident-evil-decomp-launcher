// Self-tests that need no game data; `relauncher_cli selftest` runs them.

#include "core/GameIcon.h"
#include "core/PadReader.h"
#include "core/PlayerModel.h"
#include "core/JsonMerge.h"
#include "core/Language.h"
#include "core/LanguageText.h"
#include "core/Ps1Text.h"
#include "core/RdtPatch.h"
#include "core/Util.h"
#include "core/Vibration.h"

#include <cstdio>
#include <cstring>

using namespace re1;
using Bytes = std::vector<uint8_t>;

namespace {

bool check(bool ok, const char* what) {
    if (!ok) std::printf("FAIL %s\n", what);
    return ok;
}

bool testLanguage() {
    auto lang = [](std::initializer_list<uint8_t> text) {
        LanguageVote v;
        const Bytes b(text);
        for (int i = 0; i < 20; ++i) v.add(b.data(), b.size());
        return v.result();
    };
    // "Ja, Rebecca", with an umlaut; "clé"; plain; kana with two-byte glyphs.
    return check(lang({0x26, 0x3D, 0x18, 0x00, 0x49, 0x5A, 0x3F, 0x44, 0x01, 0x00}) == Lang::German,
                 "German is told by its umlauts") &&
           check(lang({0x3F, 0x48, 0x65, 0x00, 0x63, 0x01, 0x00}) == Lang::French,
                 "French is told by its accents") &&
           check(lang({0x35, 0x4B, 0x51, 0x00, 0x43, 0x4B, 0x50, 0x01, 0x00}) == Lang::English,
                 "English has neither") &&
           check(lang({0x5A, 0xF9, 0x20, 0x5C, 0x65, 0x01, 0x00}) == Lang::Japanese,
                 "Japanese is told by its two-byte glyphs first") &&
           check(fontJson(Lang::German).find("\"\xC3\x9F\": 93") != std::string::npos,
                 "font.json maps the sharp s to cell 0x5D");
}

// The string value of `key` in one of LanguageText.cpp's files.
std::string valueOf(const std::string& json, const std::string& key) {
    const std::string k = "\"" + key + "\": \"";
    const size_t at = json.find(k);
    if (at == std::string::npos) return "<missing>";
    return json.substr(at + k.size(), json.find('"', at + k.size()) - at - k.size());
}

int cells(const std::string& utf8) {
    int n = 0;
    for (unsigned char c : utf8) n += (c & 0xC0) != 0x80;
    return n;
}

bool testLocaleFiles() {
    std::string mine = "{ \"a\": \"edited \\\" {x}\", \"m\": {\"k\": 1}, \"t\": [null, \"mine\"] }";
    const std::string extra =
        "{\"a\": \"new\", \"b\": \"added\", \"m\": {\"k\": 2, \"n\": 3}, \"t\": [\"filled\", \"new\", \"end\"]}";
    bool ok = check(mergeJson(&mine, extra) == 4, "four values are missing") &&
              check(mine.find("edited \\\" {x}") != std::string::npos &&
                        mine.find("\"k\": 1") != std::string::npos &&
                        mine.find("\"mine\"") != std::string::npos &&
                        mine.find("new") == std::string::npos,
                    "what a file says is kept") &&
              check(mergeJson(&mine, extra) == 0, "completing it again changes nothing");
    std::string broken = "{ \"a\": ";
    ok = ok && check(mergeJson(&broken, extra) == -1 && broken == "{ \"a\": ",
                     "a file that is not JSON is left alone");

    // The menu's rows: label and value share the panel (GameOptions.cpp).
    static const char* const kRows[][3] = {
        {"window_mode", "fullscreen", "windowed"}, {"analog_stick", "classic", "classic"},
        {"ps1_credits", "on", "off"},       {"ps1_subtitles", "on", "off"},
        {"dual_shock_movies", "on", "off"},        {"skip_fmv", "on", "off"},
        {"western_difficulty", "on", "off"},       {"hd_mode", "on", "off"}};
    for (Lang lang : {Lang::French, Lang::German}) {
        for (const LanguageFile& f : languageText(lang)) {
            std::string copy = f.json;
            ok = ok && check(mergeJson(&copy, f.json) == 0, f.path);
            const std::string path = f.path, json = f.json;
            if (path == "globals/save.json") {
                size_t at = 0;
                while ((at = json.find("\"loc_", at)) != std::string::npos) {
                    const std::string key = json.substr(at + 1, json.find('"', at + 1) - at - 1);
                    ok = ok && check(cells(valueOf(json, key)) <= 19, key.c_str());
                    at += key.size();
                }
            }
            if (path == "globals/save.json" || path == "globals/prompts.json") {
                // The second answer starts five cells after the first.
                const std::string yn = valueOf(json, "yes_no");
                const size_t first = yn.find_first_not_of(' ');
                const size_t second = yn.find_first_not_of(' ', yn.find(' ', first));
                ok = ok && check(second == first + 5, "the second answer is where the cursor is");
            }
            if (path == "globals/prompts.json")
                for (const char* k : {"return_title_1", "return_title_2", "return_title_3",
                                      "exit_game_1", "exit_game_2", "exit_game_3", "exit_game_4"})
                    ok = ok && check(cells(valueOf(json, k)) <= 38, k);
            if (path == "globals/options.json") {
                for (const auto& r : kRows)
                    for (int v = 1; v < 3; ++v)
                        ok = ok && check(cells(valueOf(json, r[0])) + cells(valueOf(json, r[v])) <= 31,
                                         r[0]);
                for (const char* k : {"up", "down", "left", "right", "action", "run_cancel", "aim",
                                      "run", "cancel",
                                      "inventory", "options"})
                    ok = ok && check(cells(valueOf(json, k)) <= 12, k);
                for (const char* k : {"item_turn_right", "item_turn_left", "item_zoom_in", "item_zoom_out"})
                    ok = ok && check(cells(valueOf(json, k)) <= 15, k);
                for (const char* k : {"press_key", "press_button", "no_gamepad"})
                    ok = ok && check(cells(valueOf(json, k)) <= 20, k);
                // Left of the BONUS page's model.
                ok = ok && check(cells(valueOf(json, "no_weapon")) <= 23, "no_weapon");
                for (const char* k : {"general", "keyboard", "gamepad"})
                    ok = ok && check(cells(valueOf(json, k)) <= 10, k);
                for (const char* k : {"hint_menu",
                                      "hint_tabs_keyboard",
                                      "hint_gamepad"})
                    ok = ok && check(cells(valueOf(json, k)) <= 38, k);
            }
        }
    }
    return ok;
}

void put32(Bytes* b, size_t at, uint32_t v) {
    for (int i = 0; i < 4; ++i) (*b)[at + i] = (uint8_t)(v >> (8 * i));
}

// A room with only what the graft touches: a header, an event block at 0x100
// and a block behind it, plus an effect table with an offset and an empty slot.
Bytes room(const std::vector<Bytes>& scripts) {
    Bytes ev(4 * (scripts.size() + 1));
    for (size_t k = 0; k < scripts.size(); ++k) {
        while (ev.size() % 4) ev.push_back(0);
        put32(&ev, 4 * k, (uint32_t)ev.size());
        ev.insert(ev.end(), scripts[k].begin(), scripts[k].end());
    }
    while (ev.size() % 4) ev.push_back(0);
    Bytes d(0x100);
    put32(&d, 0x48 + 4 * kRdtEvents, 0x100);
    d.insert(d.end(), ev.begin(), ev.end());
    const uint32_t after = (uint32_t)d.size();
    d.resize(after + 64);
    put32(&d, 0x48 + 4 * 9, after);              // the next block
    put32(&d, 0x48 + 4 * 15, after + 60);        // effect sprites, read backwards
    for (int i = 0; i < 8; ++i) put32(&d, after + 60 - 4 * i, i == 0 ? after + 8 : 0xFFFFFFFFu);
    return d;
}

bool testVibration() {
    const Bytes wait = {0xF8, 0xF9, 0x05, 0x00};
    const Bytes shake = {0x07, 0x08, 0x50, 0xC8, 0x0A, 0x00, 0x00, 0x00};
    // state 2: [07 ..] is a position there, whatever its third byte says
    const Bytes move = {0x03, 0x07, 0x00, 0x50, 0x00, 0x10, 0x00, 0x20, 0x00, 0x01};
    // if (bit) { vibrate; bgm_stop }: the length byte covers both
    const Bytes block = {0x06, 0x16, 0x13, 0x00, 0x01, 0x0C, 0x04, 0x00, 0x01, 0x00, 0x4F,
                         0x00, 0x05, 0x00, 0x00, 0x00, 0x16, 0x01, 0x00, 0x00, 0x00, 0x00};
    const Bytes plain = {0x06, 0x10, 0x0D, 0x00, 0x01, 0x06, 0x04, 0x00,
                         0x01, 0x00, 0x16, 0x01, 0x00, 0x00, 0x00, 0x00};
    const Bytes end = {0xFF};
    auto script = [](std::initializer_list<Bytes> parts) {
        Bytes s;
        for (const Bytes& p : parts) s.insert(s.end(), p.begin(), p.end());
        return s;
    };
    const Bytes pcOnly = {0x09, 0x02};           // the PC's own addition
    const Bytes ds = room({script({wait, shake, move, block, end})});
    Bytes pc = room({script({wait, move, plain, pcOnly, end})});
    const Bytes want = room({script({wait, shake, move, block, pcOnly, end})});
    VibrationGraft g;
    std::string why;
    bool ok = check(graftVibration(ds, &pc, &g, &why), "a room takes the vibration") &&
              check(g.applied == 2 && g.dropped == 0, "both additions are applied") &&
              check(pc == want, "the PC's edit, the jump lengths, the offsets behind the "
                                "scripts and the empty effect slots are right");
    Bytes none = room({script({wait, move, plain, end})});
    const Bytes before = none;
    ok = ok && check(!graftVibration(none, &none, &g, &why) && why.empty() && none == before,
                     "a room without vibration is left alone");
    return ok;
}

bool testSubtitles() {
    const SubtitleTracks uncut = {{{225, 45, 0, 1, 0, 196}, {2715, 40, 1, 1, 0, 196}}, {}, {}};
    const std::string s = subtitleCuesJson(uncut, kPrologueUncutFrames);
    return check(s.find("\"frames\": 3418") < s.find("[225, 45") &&
                     s.find("[195, 45, 0, 1, 0, 196], [2445, 40") != std::string::npos,
                 "the censored prologue's cues are derived from the uncut one's");
}

// A 15-joint character: `counts` frames in each of `animations`, `parts` mesh
// parts of one triangle, an 8 bpp texture.
Bytes characterModel(int animations, int counts, int parts) {
    Bytes d;
    auto u16 = [&](uint32_t v) { d.push_back((uint8_t)v); d.push_back((uint8_t)(v >> 8)); };
    auto u32 = [&](uint32_t v) { u16(v & 0xFFFF); u16(v >> 16); };
    const int head = 8 + 90 + 2;                 // offsets, padded
    u16(head); u16(head + 64); u16(15); u16(104);
    for (int i = 0; i < 15; ++i) { u16(i); u16(0xFF00); u16(0); }
    u16(0);
    for (int i = 0; i < 15; ++i) { u16(i < 14 ? 1 : 0); u16(60 + 0); }   // child lists
    d.push_back(0); while (d.size() < (size_t)head + 64) d.push_back(0);
    d.resize(d.size() + 104);                    // one key frame
    const uint32_t anim = (uint32_t)d.size();
    for (int i = 0; i < animations; ++i) { u16(counts); u16(4 * animations); }
    for (int i = 0; i < counts; ++i) { u16(0); u16(1); }
    const uint32_t mesh = (uint32_t)d.size();
    u32(0x41); u32(0); u32(parts);
    for (int i = 0; i < parts; ++i) {
        const uint32_t at = 28 * parts + 76 * i;
        u32(at); u32(3); u32(at + 24); u32(3); u32(at + 48); u32(1); u32(0);
    }
    for (int i = 0; i < parts; ++i) {
        for (int v = 0; v < 6; ++v) { u16(v * 10 + i); u16(v); u16(0); u16(0); }
        u32(0x34000609); u32(0x78000000); u32(0x00800000); u32(0);
        for (int v = 0; v < 3; ++v) { u16(v); u16(v); }
    }
    const uint32_t tim = (uint32_t)d.size();
    u32(0x10); u32(9); u32(12 + 512); u16(0); u16(0x1E0); u16(256); u16(1);
    d.resize(d.size() + 512);
    u32(12 + 65536); u16(0); u16(0); u16(128); u16(256);
    d.resize(d.size() + 65536);
    u32(0); u32(0); u32(anim); u32(mesh); u32(tim);
    return d;
}

bool testPlayerModel() {
    std::string why;
    const Bytes player = characterModel(35, 2, 16);
    Bytes same = player, actor = characterModel(50, 3, 15), junk(200, 7);
    bool ok = check(checkPlayerModel(player, &why), "a player model is accepted") &&
              check(!checkPlayerModel(actor, &why), "a cutscene actor is not one");
    completePlayerModel(&same, player);
    completePlayerModel(&actor, player);
    completePlayerModel(&junk, player);
    ok = ok && check(same == player, "a complete model is left alone") &&
         check(checkPlayerModel(actor, &why), "an actor becomes a player model") &&
         check(junk == Bytes(200, 7), "junk is left alone");
    Bytes torn = player;
    torn.resize(torn.size() / 2);
    return ok && check(!checkPlayerModel(torn, &why) && !checkPlayerModel({}, &why),
                       "a damaged file is refused");
}

// controller.ini, as the game reads and writes it too.
bool testControllers() {
    using namespace padcfg;
    Config c;
    const std::string fresh = update("", c);
    bool ok = check(update(fresh, parse(fresh)) == fresh, "controller.ini reads back as written");
    for (int t = 0; t < TYPE_COUNT; ++t) {
        const unsigned* b = parse(fresh).buttons[t];
        ok = ok && check(b[RUN] == 1u << SQUARE && b[ACTION] == 1u << CROSS && b[CANCEL] == 1u << CIRCLE &&
                         b[AIM] == 1u << R1 && b[INVENTORY] == 1u << START && b[OPTIONS] == 1u << SELECT &&
                         b[TURN_RIGHT] == 1u << R1 && b[TURN_LEFT] == 1u << L1 &&
                         b[ZOOM_IN] == 1u << R2 && b[ZOOM_OUT] == 1u << L2, typeInfo(t).id);
    }
    ok = ok && check(fresh.find("[Xbox]\nAction=pad_button_0\nRun=pad_button_2\nCancel=pad_button_1\nAim=pad_button_5\n") != std::string::npos &&
                     fresh.find("ItemTurnRight=pad_button_5\nItemTurnLeft=pad_button_4\nItemZoomIn=pad_button_11\nItemZoomOut=pad_button_10\n") != std::string::npos,
                     "the names in controller.ini");
    // Edited by hand: a comment, two buttons, a wrong name, a pad of the player's.
    const std::string mine = "; mine\r\n[xbox]\r\nRun = Pad_Button_2, pad_button_10\r\nAim=pad_button_12\r\n\r\n[Devices]\r\n"
                             "1234:ABCD=DualSense\r\n";
    c = parse(mine);
    const std::string kept = update(mine, c);
    ok = ok && check(c.buttons[XBOX][RUN] == (1u << SQUARE | 1u << L2) && c.buttons[XBOX][AIM] == 1u << R1,
                     "lists are read, a wrong name keeps the default") &&
         check(c.resolve(0x1234, 0xABCD, GENERIC) == DUALSENSE, "the player says what a pad is") &&
         check(kept.find("; mine\n[xbox]\n") == 0 && kept.find("[Xbox]") == std::string::npos &&
               update(kept, parse(kept)) == kept, "comments and sections are kept");
    // Swapping, and R1 in both sets.
    c = Config();
    c.bind(XBOX, RUN, R1);
    ok = ok && check(c.buttons[XBOX][RUN] == 1u << R1 && c.buttons[XBOX][AIM] == 1u << SQUARE &&
                     c.buttons[XBOX][TURN_RIGHT] == 1u << R1 && c.buttons[DUALSENSE][RUN] == 1u << SQUARE,
                     "a taken button is swapped, on that pad and set only");
    ok = ok && check(c.note(0x2DC8, 1, GENERIC) && !c.note(0x2DC8, 1, GENERIC) && c.note(0x2DC8, 1, XBOX) &&
                     c.resolve(0x2DC8, 1, GENERIC) == XBOX && !c.note(0x28DE, 0x11FF, XBOX),
                     "an unknown pad is replaced once known");
    return ok && check(identify(0x054C, 0x0CE6) == DUALSENSE && identify(0x057E, 0x2009) == SWITCH_PRO &&
                       identify(0x28DE, 0x11FF, true) == STEAM_DECK && identify(0x1234, 1) == -1 &&
                       hidButtons(hidOrder(0x054C, 0x09CC, DUALSHOCK4), 0x202) == (1u << CROSS | 1u << START) &&
                       hidButtons(hidOrder(0x057E, 0x2009, SWITCH_PRO), 0x1) == 1u << CROSS,
                       "pads are told apart and their buttons put in order");
}

bool testGameIcon() {
    // A save header: palette entry 1 is red, 2 opaque black, 0 clear.
    Bytes save(0x180, 0);
    save[0] = 'S', save[1] = 'C', save[2] = 0x11;
    save[0x62] = 0x1F, save[0x65] = 0x80;
    save[0x80] = 0x21;   // the left pixel is the low nibble
    IconImage eye;
    bool ok = check(decodeSaveIcon(save, &eye) && eye.width == 16, "a save header has an icon") &&
              check(eye.rgba[0] == 255 && eye.rgba[1] == 0 && eye.rgba[3] == 255 &&
                    eye.rgba[4] == 0 && eye.rgba[7] == 255 && eye.rgba[11] == 0,
                    "its colours, and only 0x0000 is clear");
    const Bytes ico = encodeIco({eye});
    const auto back = decodeIco(ico);
    ok = ok && check(back.size() == 6 && back[0].rgba == eye.rgba && back[5].width == 256 &&
                     back[5].rgba[15 * 4] == 255 && back[5].rgba[16 * 4] == 0,
                     "an .ico reads back, with enlarged copies");
    // Cut anywhere, it must neither crash nor be read past its end.
    for (size_t n = 0; n < ico.size(); n += 97) decodeIco(Bytes(ico.begin(), ico.begin() + n));
    save[2] = 0;
    return ok && check(!decodeSaveIcon(save, &eye) && decodeIco(save).empty() &&
                       decodeExecutableIcon(save).empty(), "anything else is refused");
}

}  // namespace

bool runDataFreeTests() { return testGameIcon() && testPlayerModel() && testControllers() && testLanguage() && testLocaleFiles() && testVibration() && testSubtitles(); }
