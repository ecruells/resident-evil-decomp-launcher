#include "core/LocaleExport.h"

#include "core/Jimaku.h"
#include "core/JsonMerge.h"
#include "core/LanguageText.h"
#include "core/LayoutFiles.h"
#include "core/Pak.h"
#include "core/Process.h"
#include "core/Ps1Text.h"
#include "core/SaturnLz77.h"
#include "core/Util.h"

// The game's own text codec: the same bytes -> text the game's exporter
// writes ([Debug] ExportLocale=1) and its loader reads back.
#include "game/LocaleTextCodec.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace re1 {
namespace {

// ---------------------------------------------------------------------------
// Files
// ---------------------------------------------------------------------------

// The entry of `dir` named `name` without regard to case, or "".
std::string findCI(const std::string& dir, const std::string& name) {
    const std::string want = toLower(name);
    for (const auto& e : listDirectory(dir))
        if (toLower(e) == want) return e;
    return std::string();
}

// `dir/name` with an existing entry's spelling, so a case-sensitive tree does
// not end up with two.
std::string childPath(const std::string& dir, const std::string& name) {
    const std::string e = findCI(dir, name);
    return joinPath(dir, e.empty() ? name : e);
}

bool exists(const std::string& path) {
    std::error_code ec;
    return fs::exists(path, ec);
}

// Writes `data` to `path` unless something is there already.
void writeIfAbsent(const std::string& path, const std::vector<uint8_t>& data,
                   const Progress& progress, LocaleExportStats* stats) {
    if (exists(path)) {
        ++stats->kept;
        return;
    }
    if (!makeDirs(fs::path(path).parent_path().string()) || !writeFile(path, data)) {
        progress.info("  cannot write " + path);
        ++stats->failed;
        return;
    }
    ++stats->written;
}

// ---------------------------------------------------------------------------
// JSON: the one shape this module writes, {"messages": ["...", ...]}, and
// reads back to compare a mode room with the standard one. The escapes are
// the game's Json_AppendString (src/system/Json.cpp).
// ---------------------------------------------------------------------------

void appendJsonString(std::string& out, const std::string& s) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break;
        case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break;
        case '\r': out += "\\r"; break;
        case '\t': out += "\\t"; break;
        default:
            if (c < 0x20) {
                char b[8];
                std::snprintf(b, sizeof(b), "\\u%04x", c);
                out += b;
            } else {
                out += (char)c;
            }
        }
    }
    out += '"';
}

// `"key": [strings]`; an empty string is written as null, which the game reads
// as "use the built-in text".
std::string jsonArray(const char* key, const std::vector<std::string>& texts, bool emptyIsNull) {
    std::string json = std::string("  \"") + key + "\": [\n";
    for (size_t k = 0; k < texts.size(); ++k) {
        json += "    ";
        if (emptyIsNull && texts[k].empty()) json += "null";
        else appendJsonString(json, texts[k]);
        json += (k + 1 < texts.size()) ? ",\n" : "\n";
    }
    return json + "  ]";
}

std::string messagesJson(const std::vector<std::string>& texts, bool emptyIsNull) {
    return "{\n" + jsonArray("messages", texts, emptyIsNull) + "\n}\n";
}

void appendUtf8(std::string& out, unsigned cp) {
    if (cp < 0x80) {
        out += (char)cp;
    } else if (cp < 0x800) {
        out += (char)(0xC0 | (cp >> 6));
        out += (char)(0x80 | (cp & 0x3F));
    } else {
        out += (char)(0xE0 | (cp >> 12));
        out += (char)(0x80 | ((cp >> 6) & 0x3F));
        out += (char)(0x80 | (cp & 0x3F));
    }
}

// The strings of the first array in `json` (null -> ""). Enough for the
// files messagesJson writes and for hand edits of them; anything else simply
// compares unequal, which only costs a room written that need not have been.
bool readMessages(const std::string& json, std::vector<std::string>* out) {
    out->clear();
    size_t i = json.find('[');
    if (i == std::string::npos) return false;
    ++i;
    while (i < json.size()) {
        const char c = json[i];
        if (c == ']') return true;
        if (c == 'n' && json.compare(i, 4, "null") == 0) {
            out->push_back(std::string());
            i += 4;
            continue;
        }
        if (c != '"') {
            ++i;
            continue;
        }
        std::string s;
        for (++i; i < json.size() && json[i] != '"'; ++i) {
            if (json[i] != '\\') {
                s += json[i];
                continue;
            }
            if (++i >= json.size()) return false;
            switch (json[i]) {
            case 'n': s += '\n'; break;
            case 'r': s += '\r'; break;
            case 't': s += '\t'; break;
            case 'b': s += '\b'; break;
            case 'f': s += '\f'; break;
            case 'u':
                if (i + 4 >= json.size()) return false;
                appendUtf8(s, (unsigned)std::strtoul(json.substr(i + 1, 4).c_str(), nullptr, 16));
                i += 4;
                break;
            default: s += json[i]; break;
            }
        }
        out->push_back(s);
        ++i;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Rooms
// ---------------------------------------------------------------------------

LtCharmap charmapFor(Lang lang) {
    LtCharmap map;
    map.japanese = langInfo(lang).japanese;
    for (const ExtraGlyph& g : extraGlyphs(lang)) map.custom[g.codepoint] = {g.cell};
    return map;
}

// The PAL discs count the time a page stays up in 50 Hz frames (75 where the
// others say 90); the game runs on 60 Hz ones.
std::string toNtscTiming(const std::string& text) {
    std::string out;
    size_t i = 0;
    while (i < text.size()) {
        for (const char* tag : {"{page:", "{end:"}) {
            const size_t len = std::strlen(tag);
            if (text.compare(i, len, tag) != 0) continue;
            char* stop = nullptr;
            const long v = std::strtol(text.c_str() + i + len, &stop, 10);
            if (stop == nullptr || *stop != '}') continue;
            out += tag + std::to_string(std::min(255L, (v * 6 + 2) / 5));
            i = (size_t)(stop - text.c_str());
            break;
        }
        out += text[i++];
    }
    return out;
}

// One room's message table as text, the way LocaleText.cpp's RoomTexts reads
// it: the header's +0x74 points at an offset table whose first entry / 2 is
// the count; each message runs to the next one's start.
bool roomTexts(const std::vector<uint8_t>& d, const LtCharmap& map,
               std::vector<std::string>* out) {
    out->clear();
    const size_t size = d.size();
    if (size < 0x78) return false;
    const uint32_t base = readU32(d.data(), size, 0x74);
    if (base == 0 || (size_t)base + 2 > size) return false;
    const unsigned count = readU16(d.data(), size, base) / 2u;
    if (count == 0 || count > 64 || (size_t)base + count * 2 > size) return false;
    std::vector<size_t> starts;
    for (unsigned k = 0; k < count; ++k)
        starts.push_back(base + (size_t)readU16(d.data(), size, base + k * 2));
    for (unsigned k = 0; k < count; ++k) {
        const size_t at = starts[k];
        if (at >= size) {
            out->push_back(std::string());
            continue;
        }
        size_t limit = size;
        for (size_t s : starts)
            if (s > at && s < limit) limit = s;
        out->push_back(LtDecode(d.data() + at, limit - at, LT_MESSAGE, map, nullptr));
    }
    return true;
}

// The Yes/No prompt of a message with the actions behind it, "" without one:
// what has to match for one text to stand in for another.
std::string yesNoBlock(const std::string& text) {
    const size_t at = text.find("{yesno}");
    return at == std::string::npos ? std::string() : text.substr(at);
}

// Fits a room's messages to those of the room the game will load, `base`. The
// Director's Cut appends messages to some rooms, and the PC's wardrobes ask
// about a second outfit with a message the PS1 does not have. An entry with no
// counterpart comes back empty (written as null: the room's own text).
std::vector<std::string> fitToRoom(const std::vector<std::string>& texts,
                                   const std::vector<std::string>& base, bool wardrobe) {
    std::vector<std::string> out(base.size());
    for (size_t i = 0; i < base.size(); ++i) {
        const std::string want = yesNoBlock(base[i]);
        if (i < texts.size() && yesNoBlock(texts[i]) == want) {
            out[i] = texts[i];
        } else if (wardrobe && !want.empty()) {
            for (size_t k = 0; k < texts.size() && out[i].empty(); ++k)
                if (yesNoBlock(texts[k]) == want) out[i] = texts[k];
        }
    }
    return out;
}

// ---------------------------------------------------------------------------
// Pictures
// ---------------------------------------------------------------------------

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};

uint8_t expand5(unsigned v) { return (uint8_t)((v & 0x1F) * 255 / 31); }

// A PSX colour as the game's upload builds it (v * 255 / 31). `key` says
// whether this kind of picture has transparent texels.
void put555(uint8_t* p, uint16_t c, bool transparent) {
    p[0] = expand5(c);
    p[1] = expand5(c >> 5);
    p[2] = expand5(c >> 10);
    p[3] = transparent ? 0 : 0xFF;
}

// A TIM as the game's textures show it: a 4/8 bpp one through its first CLUT
// row, colour 0x0000 transparent (docs: mask CLUT key is the colour, not the
// index); a 16 bpp one with 0x0000 / 0x8000 transparent - unless `opaque`
// (a full-screen picture drawn as it is). `stpBlack`: a 4/8 bpp 0x8000 (black
// with the STP bit) is transparent too - the Japanese reader's TEXTM pages,
// whose whole background is that colour: drawn semi-transparent it adds
// nothing, so the backdrop shows through, but a replacement picture has no
// STP bit, so the knock-out has to be in the picture.
bool timImage(const std::vector<uint8_t>& t, bool opaque, Image* img, std::string* why,
              bool stpBlack = false) {
    const size_t n = t.size();
    if (n < 20 || readU32(t.data(), n, 0) != 0x10) {
        *why = "not a TIM";
        return false;
    }
    const uint32_t flags = readU32(t.data(), n, 4);
    const int mode = (int)(flags & 3);
    size_t off = 8;
    std::vector<uint16_t> clut;
    if (flags & 8) {
        const uint32_t len = readU32(t.data(), n, off);
        const int cw = readU16(t.data(), n, off + 8);
        if (len < 12 || off + len > n || cw <= 0) {
            *why = "bad CLUT block";
            return false;
        }
        for (int i = 0; i < cw; ++i) clut.push_back(readU16(t.data(), n, off + 12 + i * 2));
        off += len;
    }
    const int words = readU16(t.data(), n, off + 8);
    const int h = readU16(t.data(), n, off + 10);
    const size_t pix = off + 12;
    if (words <= 0 || h <= 0 || pix + (size_t)words * 2 * h > n) {
        *why = "truncated image block";
        return false;
    }
    int w = 0;
    if (mode == 0) w = words * 4;
    else if (mode == 1) w = words * 2;
    else if (mode == 2) w = words;
    else {
        *why = "24 bpp TIM";
        return false;
    }
    if (mode < 2 && clut.size() < (mode == 0 ? 16u : 256u)) {
        *why = "the CLUT is too small";
        return false;
    }
    img->w = w;
    img->h = h;
    img->rgba.assign((size_t)w * h * 4, 0);
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            uint8_t* p = &img->rgba[((size_t)y * w + x) * 4];
            if (mode == 2) {
                const uint16_t c = readU16(t.data(), n, pix + ((size_t)y * w + x) * 2);
                put555(p, c, !opaque && (c == 0x0000 || c == 0x8000));
                continue;
            }
            int idx;
            if (mode == 1) {
                idx = t[pix + (size_t)y * words * 2 + x];
            } else {
                const uint8_t b = t[pix + (size_t)y * words * 2 + x / 2];
                idx = (x & 1) ? (b >> 4) : (b & 0xF);
            }
            const uint16_t c = clut[idx];
            put555(p, c, !opaque && (c == 0x0000 || (stpBlack && c == 0x8000)));
        }
    }
    return true;
}

// A raw 320x240 16 bpp picture (TITLE.PIX): opaque, as display_image draws it.
bool pixImage(const std::vector<uint8_t>& d, Image* img, std::string* why) {
    if (d.size() != 320u * 240u * 2u) {
        *why = "not a 320x240 16 bpp picture";
        return false;
    }
    img->w = 320;
    img->h = 240;
    img->rgba.resize(320u * 240u * 4u);
    for (size_t i = 0; i < 320u * 240u; ++i)
        put555(&img->rgba[i * 4], readU16(d.data(), d.size(), i * 2), false);
    return true;
}

// Lossless WebP through ffmpeg, the encoder the rest of the tool uses.
bool encodeWebp(const std::string& ffmpeg, const Image& img, const std::string& tmpBase,
                std::vector<uint8_t>* out, std::string* why) {
    const std::string raw = tmpBase + ".rgba";
    const std::string webp = tmpBase + ".webp";
    if (!writeFile(raw, img.rgba)) {
        *why = "cannot write " + raw;
        return false;
    }
    const std::vector<std::string> args = {
        "-hide_banner", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba",
        "-s", std::to_string(img.w) + "x" + std::to_string(img.h), "-i", raw,
        "-c:v", "libwebp", "-lossless", "1", "-compression_level", "4",
        "-f", "image2", webp};
    int code = -1;
    std::string so, se, err;
    const bool ran = ChildProcess::run(ffmpeg, args, false, &code, &so, &se, &err);
    std::error_code ec;
    fs::remove(raw, ec);
    const bool ok = ran && code == 0 && readFile(webp, out);
    fs::remove(webp, ec);
    if (!ok) {
        *why = !ran ? "cannot run ffmpeg (" + err + ")"
                    : "ffmpeg could not encode WebP (it needs libwebp)" +
                          (se.empty() ? std::string() : ": " + se);
        return false;
    }
    return true;
}

// The Data pictures with writing on them (docs/LOCALIZATION.md, data/). The
// 320x240 ones are full-screen pictures. `alt` is the name the French discs
// use. SELECT.TIM and the other PS1-only sheets have no PC texture.
struct DataPicture {
    const char* file;
    const char* alt;
    bool opaque;
};
const DataPicture kDataPictures[] = {
    {"BIO.TIM", nullptr, false},      {"DIED.TIM", nullptr, false},
    {"EN05.TIM", "EN05F.TIM", false}, {"EN07.TIM", "EN07F.TIM", false},
    {"JOPT06.TIM", nullptr, true},    {"OPT11.TIM", nullptr, true},
    {"OPTKEY03.TIM", nullptr, false}, {"STATUS.TIM", nullptr, false},
    {"T_PRESS.TIM", nullptr, false},  {"T_START.TIM", nullptr, false},
    {"UMB00.TIM", nullptr, false},    {"UMB01.TIM", nullptr, false},
    {"UMBRELLA.TIM", nullptr, false}, {"GWARNIN1.TIM", nullptr, true},
    {"TITLE.PIX", nullptr, true},
};
// The maps whose labels are words (the rest are plans with no text).
const char* const kMaps[] = {"MAP00.TIM", "MAP0C.TIM", "MAP0D.TIM", "MAP0E.TIM"};

// A PS1 document file, FILEM_<x><k>.PIX: two 16-colour palettes, then 512x192
// 4 bpp - two pages side by side, 2k and 2k+1 of document <x>, each the top of
// the PC's 256x256 page. False for an unused (blank) half.
bool ps1DocumentPage(const std::vector<uint8_t>& d, int half, Image* img) {
    constexpr size_t kPixels = 64;
    if (d.size() != kPixels + 256u * 192u) return false;
    img->w = 256;
    img->h = 256;
    img->rgba.assign(256u * 256u * 4u, 0);
    int seen[16] = {0};
    for (int y = 0; y < 192; ++y) {
        for (int x = 0; x < 256; ++x) {
            const int sx = x + 256 * half;
            const uint8_t b = d[kPixels + (size_t)y * 256 + sx / 2];
            const int idx = (sx & 1) ? (b >> 4) : (b & 0xF);
            ++seen[idx];
            const uint16_t c = readU16(d.data(), d.size(), (size_t)half * 32 + idx * 2);
            put555(&img->rgba[((size_t)y * 256 + x) * 4], c, c == 0);
        }
    }
    int used = 0;
    for (int n : seen) used += n > 0;
    return used > 1;
}

std::string stemOf(const std::string& name) {
    const size_t dot = name.rfind('.');
    return dot == std::string::npos ? name : name.substr(0, dot);
}

struct PictureWriter {
    const std::string& ffmpeg;
    const std::string& tmp;
    const Progress& progress;
    LocaleExportStats* stats;
    bool ffmpegFailed = false;
    std::string ffmpegError;
    int serial = 0;
    int done = 0;

    // Encodes `img` to `out` unless the file is there already.
    void put(const Image& img, const std::string& out) {
        // About how many a release has; the count only drives the progress bar.
        constexpr int kUsual = 110;
        progress.phase(std::min(done++, kUsual), kUsual, "Converting pictures with text");
        if (exists(out)) {
            ++stats->kept;
            return;
        }
        if (ffmpegFailed) return;
        std::vector<uint8_t> webp;
        std::string why;
        if (!encodeWebp(ffmpeg, img, joinPath(tmp, "pic" + std::to_string(serial++)), &webp,
                        &why)) {
            ffmpegFailed = true;
            ffmpegError = why;
            return;
        }
        writeIfAbsent(out, webp, progress, stats);
    }

    // A TIM / PIX file of the source into `out`; false when it has none.
    // `width` crops the picture to its left part (0 = all of it).
    bool putFile(const AssetSource& src, const char* folder, const std::string& file,
                 bool opaque, const std::string& out, bool stpBlack = false, int width = 0) {
        std::vector<uint8_t> data;
        if (!src.read(folder, file, &data)) return false;
        Image img;
        std::string why;
        if (!(extensionOf(file) == ".pix" ? pixImage(data, &img, &why)
                                          : timImage(data, opaque, &img, &why, stpBlack))) {
            progress.info("  " + file + ": " + why + " - skipped");
            ++stats->failed;
            return true;
        }
        if (width > 0 && width < img.w) {
            Image part;
            part.w = width;
            part.h = img.h;
            for (int y = 0; y < img.h; ++y) {
                const uint8_t* row = &img.rgba[(size_t)y * img.w * 4];
                part.rgba.insert(part.rgba.end(), row, row + (size_t)width * 4);
            }
            img = std::move(part);
        }
        put(img, out);
        return true;
    }
};

}  // namespace

std::string localeDir(const std::string& bioTree, Lang lang) {
    return joinPath(joinPath(bioTree, "locales"), langInfo(lang).id);
}

void exportLocaleRooms(const AssetSource& src, const std::string& locale,
                       const std::string& mode, const RoomTextSource& how,
                       const Progress& progress, LocaleExportStats* stats) {
    // "standard" taken from a Director's Cut or Saturn disc stands in for the
    // original release's text; that replaces it when it comes.
    const std::string standIn =
        joinPath(joinPath(joinPath(locale, "stages"), "standard"), "STANDIN.TXT");
    const bool replace = mode == "standard" && !how.standIn && isRegularFile(standIn);
    LtCharmap map = charmapFor(how.lang);
    const std::string modeDir = joinPath(joinPath(locale, "stages"), mode);
    const std::string standardDir = joinPath(joinPath(locale, "stages"), "standard");
    makeDirs(modeDir);
    // The rooms the game loads in this mode, when they are the base tree's.
    const std::string bio = fs::path(locale).parent_path().parent_path().string();
    auto baseTexts = [&](const std::string& stage, const std::string& file,
                         std::vector<std::string>* out) {
        std::vector<uint8_t> d;
        map.lab = LtRoomIsLab(mode, toLower(stage), stemOf(toLower(file)));
        const std::string dir = childPath(bio, stage);
        return mode == "standard" && readFile(childPath(dir, file), &d) && roomTexts(d, map, out);
    };
    int rooms = 0;
    const int sameBefore = stats->same;
    progress.phase(0, 7, "Reading the text");
    for (const auto& stage : src.folders()) {
        const std::string stageLow = toLower(stage);
        if (stageLow.size() != 6 || stageLow.rfind("stage", 0) != 0) continue;
        // The arrange stages and the Battle Game's are never "standard".
        if (mode == "standard" && (stageLow[5] < '1' || stageLow[5] > '7')) continue;
        // The Battle Game's rooms keep the campaign's Japanese text even on
        // the USA disc, and nothing in them ever shows it: no western export.
        if (!map.japanese && stageLow == "stage8") continue;
        progress.phase(std::min(7, stageLow[5] - '0'), 7, "Reading the text");
        for (const auto& f : src.list(stage)) {
            const std::string low = toLower(f);
            if (low.rfind("room", 0) != 0 || extensionOf(low) != ".rdt") continue;
            if (progress.isCancelled()) return;
            std::vector<uint8_t> data;
            std::vector<std::string> texts;
            if (!src.read(stage, f, &data)) {
                ++stats->failed;
                continue;
            }
            if (how.saturnPacked) {
                std::vector<uint8_t> plain;
                std::string why;
                if (!saturnLz77Decode(data.data(), data.size(), &plain, nullptr, &why)) {
                    ++stats->failed;
                    continue;
                }
                data.swap(plain);
            }
            // The Japanese laboratory's text uses another kanji page.
            map.lab = LtRoomIsLab(mode, stageLow, stemOf(low));
            if (!roomTexts(data, map, &texts)) continue;   // a room with no messages
            if (how.pal)
                for (auto& t : texts) t = toNtscTiming(t);
            const std::string rel = joinPath(stageLow, stemOf(low) + ".json");
            std::vector<std::string> base;
            const bool fitted = baseTexts(stage, f, &base) && base.size() != texts.size();
            if (fitted) texts = fitToRoom(texts, base, low.compare(5, 2, "1c") == 0);
            if (mode != "standard") {
                std::vector<uint8_t> std8;
                std::vector<std::string> standard;
                if (readFile(joinPath(standardDir, rel), &std8) &&
                    readMessages(std::string(std8.begin(), std8.end()), &standard) &&
                    standard == texts) {
                    ++stats->same;
                    continue;
                }
            }
            const std::string json = messagesJson(texts, fitted);
            // A stand-in room from before they were fitted: the game could not
            // use a file with another number of messages.
            std::vector<uint8_t> old;
            std::vector<std::string> oldTexts;
            const bool unusable = how.standIn && fitted &&
                                  readFile(joinPath(modeDir, rel), &old) &&
                                  readMessages(std::string(old.begin(), old.end()), &oldTexts) &&
                                  oldTexts.size() != base.size();
            if (replace || unusable) {
                std::error_code ec;
                fs::remove(joinPath(modeDir, rel), ec);
            }
            writeIfAbsent(joinPath(modeDir, rel), std::vector<uint8_t>(json.begin(), json.end()),
                          progress, stats);
            ++rooms;
        }
    }
    if (how.standIn) {
        // The Director's Cut has one file for a room both characters share;
        // the original has ROOMxxx0 and ROOMxxx1, with the same messages.
        for (int s = 1; s <= 7; ++s) {
            const std::string stage = "stage" + std::to_string(s);
            for (const auto& f : listDirectory(childPath(bio, stage))) {
                const std::string low = toLower(f);
                if (low.size() != 12 || low.rfind("room", 0) != 0 || low[7] != '1' ||
                    extensionOf(low) != ".rdt")
                    continue;
                std::string first = low;
                first[7] = '0';
                const std::string dir = joinPath(modeDir, stage);
                std::vector<std::string> a, b;
                std::vector<uint8_t> json;
                if (exists(joinPath(dir, stemOf(low) + ".json")) ||
                    !readFile(joinPath(dir, stemOf(first) + ".json"), &json) ||
                    !baseTexts(stage, low, &a) || !baseTexts(stage, first, &b) || a != b)
                    continue;
                writeIfAbsent(joinPath(dir, stemOf(low) + ".json"), json, progress, stats);
                ++rooms;
            }
        }
    }
    if (mode == "standard") {
        const std::string note = "Taken from a Director's Cut or Saturn disc; adding an original "
                                 "release of this language replaces it.\n";
        std::error_code ec;
        if (how.standIn) writeFile(standIn, std::vector<uint8_t>(note.begin(), note.end()));
        else fs::remove(standIn, ec);
    }
    progress.info("  stages/" + mode + ": " + std::to_string(rooms) + " room(s) with text" +
                  (mode != "standard" ? ", " + std::to_string(stats->same - sameBefore) +
                                            " the same as standard (not written)"
                                      : std::string()));
}

namespace {

// Writes a JSON file, or completes the one that is there (JsonMerge.h).
void writeText(const std::string& path, const std::string& text, const Progress& progress,
               LocaleExportStats* stats) {
    std::vector<uint8_t> there;
    if (readFile(path, &there)) {
        std::string json(there.begin(), there.end());
        const int added = mergeJson(&json, text);
        if (added < 0) progress.info("  " + path + " is not valid JSON - left as it is");
        if (added > 0 && !writeFile(path, std::vector<uint8_t>(json.begin(), json.end()))) {
            progress.info("  cannot write " + path);
            ++stats->failed;
        } else {
            ++(added > 0 ? stats->written : stats->kept);
        }
        return;
    }
    writeIfAbsent(path, std::vector<uint8_t>(text.begin(), text.end()), progress, stats);
}

// The text tables of an executable into globals/ and items/.
void exportTables(const Ps1TextTables& t, const std::string& locale, Lang lang,
                  bool pal, bool directorsCut, const Progress& progress,
                  LocaleExportStats* stats) {
    LtCharmap map = charmapFor(lang);
    auto decode = [&](const std::vector<std::vector<uint8_t>>& raw, LtKind kind,
                      bool globals = false) {
        std::vector<std::string> out;
        for (std::vector<uint8_t> r : raw) {
            // FF is the PS1's narrow space, which the French disc squeezes long
            // names with. The PC's message renderer never gets past one.
            std::replace(r.begin(), r.end(), (uint8_t)0xFF, (uint8_t)0x00);
            map.lab = globals && LtGlobalIsLab((int)out.size());
            std::string s = r.empty() ? std::string()
                                      : LtDecode(r.data(), r.size(), kind, map, nullptr);
            out.push_back(pal ? toNtscTiming(s) : s);
        }
        return out;
    };
    writeText(joinPath(locale, "globals/messages.json"),
              "{\n" + jsonArray("messages", decode(t.messages, LT_MESSAGE, true), true) + "\n}\n",
              progress, stats);
    writeText(joinPath(locale, "items/names.json"),
              "{\n" + jsonArray("names", decode(t.names, LT_NAME), true) + ",\n" +
                  jsonArray("unexamined", decode(t.unknownNames, LT_NAME), true) + "\n}\n",
              progress, stats);
    writeText(joinPath(locale, "items/descriptions.json"),
              "{\n" + jsonArray("descriptions", decode(t.descriptions, LT_MESSAGE), true) + "\n}\n",
              progress, stats);
    if (directorsCut) {
        // The port keeps the PC's two sub machine guns at 110/111 in this mode.
        auto names = t.dcNames;
        names[110].clear();
        names[111].clear();
        writeText(joinPath(locale, "items/dc/names.json"),
                  "{\n" + jsonArray("names", decode(names, LT_NAME), true) + ",\n" +
                      jsonArray("unexamined", decode(t.unknownNames, LT_NAME), true) + "\n}\n",
                  progress, stats);
        writeText(joinPath(locale, "items/dc/descriptions.json"),
                  "{\n" + jsonArray("descriptions", decode(t.dcDescriptions, LT_MESSAGE), true) +
                      "\n}\n",
                  progress, stats);
    }
}

void exportPictures(const AssetSource& src, const ReleaseInfo& info, const std::string& locale,
                    PictureWriter& w) {
    const bool japanese = langInfo(info.lang).japanese;
    const std::string outData = joinPath(locale, "data");
    const std::string outMaps = joinPath(locale, "maps");
    const std::string outFiles = joinPath(locale, "files");
    // A Director's Cut's own title screen belongs to that mode, not to the
    // language; its PS1 staff logo is every release's.
    const bool standard = info.edition == Edition::Original;

    for (const DataPicture& p : kDataPictures) {
        const std::string out = joinPath(outData, stemOf(p.file) + ".webp");
        if (!standard && std::strcmp(p.file, "TITLE.PIX") == 0) continue;
        if (!w.putFile(src, "Data", p.file, p.opaque, out) && p.alt)
            w.putFile(src, "Data", p.alt, p.opaque, out);
    }
    // The font sheet. The PS1's western FONT.TIM is three 256-wide pages of
    // which the first is the PC's fontus.tim.
    const std::string outFont = joinPath(outData, "font.webp");
    if (japanese) w.putFile(src, "Data", "FONT.TIM", false, outFont);
    else if (!w.putFile(src, "Data", "FONTUS.TIM", false, outFont) && standard)
        w.putFile(src, "Data", "FONT.TIM", false, outFont, false, 256);
    for (const char* m : kMaps)
        w.putFile(src, "Item_m2", m, false, joinPath(outMaps, stemOf(m) + ".webp"));

    for (const auto& f : src.list("Item_m2")) {
        const std::string low = toLower(f);
        const std::string stem = toUpper(stemOf(f));
        const std::string ext = extensionOf(low);
        if (japanese) {
            // The Japanese reader: FILEI<nn> backdrops and TEXTM_<x><n> pages.
            if (ext == ".tim" && (low.rfind("filei", 0) == 0 || low.rfind("textm_", 0) == 0))
                w.putFile(src, "Item_m2", f, false, joinPath(outFiles, stem + ".webp"),
                          low.rfind("textm_", 0) == 0);
            continue;
        }
        if (info.platform == Platform::Ps1 || low.rfind("filem_", 0) != 0 || stem.size() != 8 ||
            (ext != ".pix" && ext != ".gpx"))   // .GPX: the German PC release
            continue;
        std::vector<uint8_t> pak;
        if (!src.read("Item_m2", f, &pak) || pak.size() < 64) {
            ++w.stats->failed;
            continue;
        }
        // PC: a 16-entry offset table, then one LZW-packed TIM per page.
        for (int page = 0; page < 16; ++page) {
            const uint32_t at = readU32(pak.data(), pak.size(), (size_t)page * 4);
            if (at == 0 || at >= pak.size()) break;
            std::vector<uint8_t> tim;
            std::string err, why;
            Image img;
            if (!lzwUnpack(pak.data() + at, pak.size() - at, &tim, &err) ||
                !timImage(tim, false, &img, &why)) {
                w.progress.info("  " + f + " page " + std::to_string(page) + ": " +
                                (err.empty() ? why : err) + " - skipped");
                ++w.stats->failed;
                continue;
            }
            w.put(img, joinPath(outFiles, stem + std::to_string(page) + ".webp"));
        }
    }

    if (info.platform == Platform::Ps1 && !japanese) {
        for (const auto& doc : westernPs1Documents(src)) {
            const int file = doc.first[7] - '0';
            for (int half = 0; half < 2; ++half) {
                Image img;
                if (ps1DocumentPage(doc.second, half, &img))
                    w.put(img, joinPath(outFiles, doc.first.substr(0, 7) + "0" +
                                                      std::to_string(file * 2 + half) + ".webp"));
            }
        }
    }

    // The prologue's subtitles, with their level as alpha.
    for (int plane = 0; plane < 3; ++plane) {
        const std::string name = "JIMAKU0" + std::to_string(plane) + ".RGB";
        std::vector<uint8_t> d;
        if (!src.read("Data", name, &d)) continue;
        std::vector<uint8_t> grey;
        if (!decodeJimakuPlane(d, &grey)) {
            w.progress.info("  " + name + ": unexpected size - skipped");
            ++w.stats->failed;
            continue;
        }
        Image img;
        img.w = 320;
        img.h = (int)(grey.size() / 320);
        for (uint8_t v : grey) img.rgba.insert(img.rgba.end(), {v, v, v, (uint8_t)(v ? 255 : 0)});
        w.put(img, joinPath(outData, "jimaku0" + std::to_string(plane) + ".webp"));
    }
}

}  // namespace

bool exportReleaseLocale(const AssetSource& src, const ReleaseInfo& info,
                         const std::string& bioTree, const std::string& ffmpeg,
                         const Progress& progress, std::string* error) {
    const LangInfo& li = langInfo(info.lang);
    const std::string dir = localeDir(bioTree, info.lang);
    progress.info(std::string("language ") + li.id + " <- " + info.title);

    if (!addLayoutFiles(src, info, bioTree, progress, error)) return false;
    if (!hasLayoutFiles(bioTree, li.japanese))
        progress.info(std::string("  ") + li.name + " cannot be selected yet: the base tree has no " +
                      (li.japanese ? "Japanese" : "western") + " font and documents. A PC or "
                      "PlayStation release of that kind has them.");

    RoomTextSource how;
    how.lang = info.lang;
    how.saturnPacked = info.platform == Platform::Saturn && src.isImage();
    how.pal = info.pal;
    LocaleExportStats rooms, rest;
    const char* mode = info.platform == Platform::Saturn ? "saturn"
                       : info.edition == Edition::Original ? "standard" : "dc";
    // A language that only comes from a Director's Cut or Saturn disc still
    // has to cover the original game: their stages 1-7 are its rooms.
    if (std::strcmp(mode, "standard") == 0 ||
        !isDirectory(joinPath(dir, "stages/standard")) ||
        isRegularFile(joinPath(dir, "stages/standard/STANDIN.TXT"))) {
        RoomTextSource first = how;
        first.standIn = std::strcmp(mode, "standard") != 0;
        exportLocaleRooms(src, dir, "standard", first, progress, &rooms);
    }
    if (std::strcmp(mode, "standard") != 0)
        exportLocaleRooms(src, dir, mode, how, progress, &rooms);
    progress.info("  room text: " + describeStats(rooms));
    if (progress.isCancelled()) {
        if (error) *error = "cancelled";
        return false;
    }

    const std::string font = fontJson(info.lang);
    if (!font.empty()) writeText(joinPath(dir, "data/font.json"), font, progress, &rest);

    // English and Japanese are built into the game.
    std::vector<uint8_t> exe;
    const bool ps1Exe = info.platform == Platform::Ps1 && readPs1BootExe(src, &exe);
    if (info.lang == Lang::French || info.lang == Lang::German) {
        Ps1TextTables tables;
        if (ps1Exe ? findPs1Text(exe, &tables)
                   : info.platform == Platform::Pc && readPcExe(src, &exe) &&
                         findPcText(exe, &tables))
            exportTables(tables, dir, info.lang, info.pal, ps1Exe && info.edition != Edition::Original,
                         progress, &rest);
        else
            progress.info("  no text tables in this release's executable: item names and most "
                          "messages stay in English until another one is added");
    }
    // The interface, and what the tables lack.
    for (const LanguageFile& f : languageText(info.lang))
        if (!f.onlyIfPresent || exists(joinPath(dir, f.path)))
            writeText(joinPath(dir, f.path), std::string(f.json) + "\n", progress, &rest);

    if (ps1Exe) {
        SubtitleTracks tracks;
        if (info.hasSubtitles && findPs1Subtitles(exe, &tracks)) {
            const int frames = li.japanese ? kPrologueUncutJapaneseFrames
                               : info.edition == Edition::Original ? kPrologueCutFrames
                                                                   : kPrologueUncutFrames;
            writeText(joinPath(dir, "data/jimaku.json"), subtitleCuesJson(tracks, frames),
                      progress, &rest);
        }
    }

    // The Saturn's own pictures are stored in its formats; its overlay brings
    // the ones the game uses.
    if (info.platform != Platform::Saturn) {
        std::error_code ec;
        const std::string tmp = uniqueTempPath("locale");
        fs::remove_all(tmp, ec);
        if (!makeDirs(tmp)) {
            if (error) *error = "cannot create " + tmp;
            return false;
        }
        PictureWriter w{ffmpeg, tmp, progress, &rest};
        exportPictures(src, info, dir, w);
        fs::remove_all(tmp, ec);
        if (w.ffmpegFailed) {
            if (error) *error = "language pictures: " + w.ffmpegError;
            return false;
        }
    }
    progress.info("  pictures and tables: " + describeStats(rest));
    if (!info.note.empty()) progress.info("  " + info.note);
    else if (rooms.written + rest.written == 0)
        progress.info(std::string("  ") + li.name + " was already installed: nothing to add");
    return registerLocale(bioTree, info.lang, progress);
}

std::vector<std::string> installedLocales(const std::string& bioTree) {
    std::vector<std::string> out;
    const std::string dir = joinPath(bioTree, "locales");
    for (const auto& e : listDirectory(dir))
        if (isDirectory(joinPath(dir, e))) out.push_back(e);
    std::sort(out.begin(), out.end());
    return out;
}

void coverModeForOtherLocales(const std::string& bioTree, const std::string& mode,
                              Lang overlayLang, const Progress& progress) {
    for (const auto& id : installedLocales(bioTree)) {
        if (id == langInfo(overlayLang).id) continue;
        const std::string stages = joinPath(joinPath(joinPath(bioTree, "locales"), id), "stages");
        if (!isDirectory(joinPath(stages, "standard")) || isDirectory(joinPath(stages, mode)))
            continue;
        if (makeDirs(joinPath(stages, mode)))
            progress.info("  " + id + ": its standard text also covers the " + mode + " rooms");
    }
}

bool registerLocale(const std::string& bioTree, Lang lang, const Progress& progress) {
    const LangInfo& li = langInfo(lang);
    const std::string id = li.id;
    const std::string dir = joinPath(bioTree, "locales");
    const std::string path = childPath(dir, "locales.json");
    const std::string entry = "    { \"id\": \"" + id + "\", \"name\": \"" + li.name +
                              "\", \"layout\": \"" + (li.japanese ? "japanese" : "western") +
                              "\" }";
    std::vector<uint8_t> data;
    if (!readFile(path, &data)) {
        const std::string json = "{\n  \"default\": \"" + id + "\",\n  \"locales\": [\n" + entry +
                                 "\n  ]\n}\n";
        if (!makeDirs(dir) || !writeFile(path, std::vector<uint8_t>(json.begin(), json.end()))) {
            progress.info("  cannot write " + path);
            return false;
        }
        progress.info("  locales.json: created with " + id);
        return true;
    }
    std::string json(data.begin(), data.end());
    // Append to the "locales" array: before its closing bracket.
    const size_t key = json.find("\"locales\"");
    const size_t open = key == std::string::npos ? std::string::npos : json.find('[', key);
    const size_t close = open == std::string::npos ? std::string::npos : json.find(']', open);
    if (close == std::string::npos) {
        progress.info("  locales.json has no \"locales\" array - " + id +
                      " not added; add it by hand");
        return false;
    }
    const size_t there = json.find("\"" + id + "\"", open);
    if (there != std::string::npos && there < close) return true;
    size_t last = close;
    while (last > open && std::isspace((unsigned char)json[last - 1])) --last;
    const bool empty = last == open + 1;
    json.insert(last, (empty ? "\n" : ",\n") + entry);
    if (!writeFile(path, std::vector<uint8_t>(json.begin(), json.end()))) {
        progress.info("  cannot write " + path);
        return false;
    }
    progress.info("  locales.json: " + id + " added");
    return true;
}

std::string describeStats(const LocaleExportStats& s) {
    std::string r = std::to_string(s.written) + " written, " + std::to_string(s.kept) +
                    " already there (kept)";
    if (s.failed) r += ", " + std::to_string(s.failed) + " failed";
    return r;
}

}  // namespace re1
