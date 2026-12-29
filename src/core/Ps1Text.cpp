#include "core/Ps1Text.h"

#include "core/Util.h"

#include <algorithm>
#include <cstring>
#include <filesystem>

namespace re1 {
namespace {

constexpr uint32_t kLoad = 0x80010000u;   // every release's load address
constexpr uint32_t kHeader = 0x800u;      // PS-X EXE header

// File offset of a RAM pointer, or 0.
size_t fileOffset(const std::vector<uint8_t>& exe, uint32_t ptr) {
    if (ptr < kLoad) return 0;
    const size_t off = (size_t)(ptr - kLoad) + kHeader;
    return off < exe.size() ? off : 0;
}

// The string at `off`: through its terminator, following the codec's rules
// for operands so a 01 inside one does not end it early.
std::vector<uint8_t> stringAt(const std::vector<uint8_t>& d, size_t off, bool name) {
    size_t i = off;
    while (i < d.size() && i - off < 1024) {
        const uint8_t b = d[i];
        if (b == 0x01) {
            i += 2;
            break;
        }
        if (name && b == 0x07) {
            i += 2;
            break;
        }
        if (b == 0x08) {
            i += 1 + 3 + (i + 1 < d.size() ? d[i + 1] : 0);
            break;
        }
        i += (b >= 0x03 && b <= 0x06) || b == 0xF8 || b == 0xF9 || b == 0xFA ? 2 : 1;
    }
    i = std::min(i, d.size());
    return std::vector<uint8_t>(d.begin() + off, d.begin() + i);
}

struct Run {
    size_t at;
    size_t count;
};

// Maximal runs of pointers to data shortly before the run itself: how every
// one of these tables is laid out (strings, then their pointers).
std::vector<Run> pointerRuns(const std::vector<uint8_t>& d) {
    std::vector<Run> runs;
    size_t i = kHeader;
    while (i + 4 <= d.size()) {
        size_t n = 0;
        while (i + 4 * (n + 1) <= d.size()) {
            const size_t t = fileOffset(d, readU32(d.data(), d.size(), i + 4 * n));
            if (t == 0 || t >= i + 4 || t + 0x2000 < i) break;
            ++n;
        }
        if (n >= 60) runs.push_back({i, n});
        i += n ? 4 * n : 4;
    }
    return runs;
}

std::vector<std::vector<uint8_t>> table(const std::vector<uint8_t>& d, const Run& r, bool name) {
    std::vector<std::vector<uint8_t>> out;
    for (size_t k = 0; k < r.count; ++k)
        out.push_back(stringAt(d, fileOffset(d, readU32(d.data(), d.size(), r.at + 4 * k)), name));
    return out;
}

}  // namespace

bool readPs1BootExe(const AssetSource& src, std::vector<uint8_t>* exe) {
    if (!src.isImage()) return false;
    for (const auto& e : src.image().entries()) {
        if (e.directory) continue;
        const std::string n = toUpper(baseName(e.path));
        if (n.size() == 11 && n[0] == 'S' && n[4] == '_' && n[8] == '.')
            return src.image().readFile(e, exe) && exe->size() > kHeader &&
                   std::memcmp(exe->data(), "PS-X EXE", 8) == 0;
    }
    return false;
}

bool findPs1Text(const std::vector<uint8_t>& exe, Ps1TextTables* out) {
    const std::vector<Run> runs = pointerRuns(exe);
    const Run *desc = nullptr, *msg = nullptr, *names = nullptr;
    for (const Run& r : runs) {
        if (r.count == 77 && !desc) desc = &r;
        else if (r.count == 62 && desc && !msg) msg = &r;
        else if (r.count == 126 && msg && !names) names = &r;
    }
    if (!desc || !msg || !names) return false;

    out->dcDescriptions = table(exe, *desc, false);
    out->dcNames = table(exe, *names, true);
    const auto messages = table(exe, *msg, false);

    // The PC put a message of its own at 32 (the ink ribbon's) and one at the
    // end, the two sub machine guns at names 110/111 and at the end of the
    // descriptions. The last 16 names are also its "unknown item" list.
    out->messages.assign(64, {});
    for (size_t i = 0; i < messages.size(); ++i) out->messages[i < 32 ? i : i + 1] = messages[i];
    out->names.assign(128, {});
    for (size_t i = 0; i < out->dcNames.size(); ++i)
        out->names[i < 110 ? i : i + 2] = out->dcNames[i];
    out->unknownNames.assign(out->dcNames.begin() + 110, out->dcNames.end());
    out->descriptions = out->dcDescriptions;
    out->descriptions.resize(79);
    return true;
}

bool readPcExe(const AssetSource& src, std::vector<uint8_t>* exe) {
    auto wanted = [](const std::string& name) {
        const std::string n = toLower(name);
        return n.rfind("resident", 0) == 0 && extensionOf(n) == ".exe";
    };
    auto isPe = [&] { return exe->size() > 0x400 && (*exe)[0] == 'M' && (*exe)[1] == 'Z'; };
    if (src.isImage()) {
        for (const auto& e : src.image().entries())
            if (!e.directory && wanted(baseName(e.path)) && src.image().readFile(e, exe) && isPe())
                return true;
        return false;
    }
    // An install has it one or two folders above "USA/Data".
    std::filesystem::path dir(src.root());
    for (int up = 0; up < 3 && !dir.empty(); ++up, dir = dir.parent_path()) {
        for (const auto& f : listDirectory(dir.string()))
            if (wanted(f) && readFile(joinPath(dir.string(), f), exe) && isPe()) return true;
        if (dir == dir.parent_path()) break;
    }
    return false;
}

bool findPcText(const std::vector<uint8_t>& d, Ps1TextTables* out) {
    const size_t n = d.size();
    const size_t pe = readU32(d.data(), n, 0x3C);
    if (pe + 0x100 > n || std::memcmp(&d[pe], "PE\0\0", 4) != 0) return false;
    const uint32_t base = readU32(d.data(), n, pe + 24 + 28);
    const size_t sections = pe + 24 + readU16(d.data(), n, pe + 20);
    // The tables and their strings are all in .data.
    uint32_t va = 0, size = 0, raw = 0;
    for (int i = 0; i < readU16(d.data(), n, pe + 6); ++i) {
        const size_t s = sections + 40 * (size_t)i;
        if (s + 40 > n || std::memcmp(&d[s], ".data\0", 6) != 0) continue;
        va = base + readU32(d.data(), n, s + 12);
        size = readU32(d.data(), n, s + 16);
        raw = readU32(d.data(), n, s + 20);
    }
    if (size == 0 || (size_t)raw + size > n) return false;
    auto target = [&](size_t at) -> size_t {
        const uint32_t p = readU32(d.data(), n, at);
        return p >= va && p - va < size ? raw + (p - va) : 0;
    };
    // Runs of pointers to strings shortly before the run, as on the PS1.
    auto findRun = [&](size_t count, bool name) {
        std::vector<std::vector<uint8_t>> found;
        for (size_t i = raw; i + 4 <= raw + size;) {
            size_t run = 0;
            while (i + 4 * (run + 1) <= raw + size) {
                const size_t t = target(i + 4 * run);
                if (t == 0 || t >= i || t + 0x2000 < i) break;
                ++run;
            }
            if (run == count) {
                for (size_t k = 0; k < count; ++k)
                    found.push_back(stringAt(d, target(i + 4 * k), name));
                return found;
            }
            i += 4 * std::max<size_t>(run, 1);
        }
        return found;
    };
    out->names = findRun(128, true);
    out->messages = findRun(63, false);
    out->descriptions = findRun(79, false);
    if (out->names.empty() || out->messages.empty() || out->descriptions.empty()) return false;
    out->messages.resize(64);
    out->unknownNames.assign(out->names.begin() + 112, out->names.end());
    // The German release describes its two sub machine guns in French.
    out->descriptions[77].clear();
    out->descriptions[78].clear();
    return true;
}

bool findPs1Subtitles(const std::vector<uint8_t>& d, SubtitleTracks* out) {
    out->clear();
    size_t i = kHeader;
    while (i + 16 <= d.size() && out->size() < 3) {
        std::vector<SubtitleCue> cues;
        while (i + 16 * (cues.size() + 1) <= d.size()) {
            const uint8_t* p = d.data() + i + 16 * cues.size();
            auto s16 = [&](int o) { return (int)(int16_t)(p[o] | (p[o + 1] << 8)); };
            const SubtitleCue c = {(int)readU32(p, 16, 0), (int)readU32(p, 16, 4),
                                   s16(8), s16(10), s16(12), s16(14)};
            const int last = cues.empty() ? 100 : cues.back().start;
            const bool lineOk = cues.empty() ? c.line == 0
                                             : c.line > cues.back().line &&
                                                   c.line <= cues.back().line + 3;
            if (c.start < last || c.start > 6000 || c.duration <= 0 || c.duration > 400 ||
                !lineOk || c.lines < 1 || c.lines > 3 || c.x != 0 || c.y < 150 || c.y > 230)
                break;
            cues.push_back(c);
        }
        if (cues.size() >= 4) {
            i += 16 * cues.size();
            out->push_back(std::move(cues));
        } else {
            i += 4;
        }
    }
    return out->size() == 3;
}

std::string subtitleCuesJson(const SubtitleTracks& tracks, int movieFrames) {
    // Frames at which the censored cut drops its 270, on the uncut timeline.
    constexpr int kCutAt = 1500;
    const bool cut = movieFrames <= kPrologueCutFrames + 20;
    const bool japanese = !cut && movieFrames != kPrologueUncutFrames;
    // The French / German uncut movie opens 30 frames later than the Japanese.
    const int lead = japanese ? 0 : 30;

    auto shifted = [&](bool toCut) {
        std::vector<SubtitleCue> v = tracks[0];
        for (SubtitleCue& c : v) {
            if (toCut) c.start -= c.start > kCutAt ? 270 - (30 - lead) : lead;
            else c.start += c.start > kCutAt ? 270 : 30;
        }
        return v;
    };
    auto write = [&](std::string* s, int frames, const std::vector<SubtitleCue>& first) {
        *s += "    { \"frames\": " + std::to_string(frames) + ", \"tracks\": [\n";
        for (size_t t = 0; t < tracks.size(); ++t) {
            const auto& cues = t == 0 ? first : tracks[t];
            *s += "      [";
            for (size_t k = 0; k < cues.size(); ++k) {
                const SubtitleCue& c = cues[k];
                *s += std::string(k ? ", " : "") + "[" + std::to_string(c.start) + ", " +
                      std::to_string(c.duration) + ", " + std::to_string(c.line) + ", " +
                      std::to_string(c.lines) + ", " + std::to_string(c.x) + ", " +
                      std::to_string(c.y) + "]";
            }
            *s += t + 1 < tracks.size() ? "],\n" : "]\n";
        }
        *s += "    ] }";
    };

    std::string s = "{\n  \"movies\": [\n";
    write(&s, movieFrames, tracks[0]);
    s += ",\n";
    if (cut) write(&s, kPrologueUncutFrames, shifted(false));
    else write(&s, kPrologueCutFrames, shifted(true));
    s += "\n  ]\n}\n";
    return s;
}

}  // namespace re1
