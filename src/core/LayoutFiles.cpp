#include "core/LayoutFiles.h"

#include "core/Pak.h"
#include "core/Util.h"

#include <algorithm>
#include <cstring>
#include <map>

namespace re1 {
namespace {

using Bytes = std::vector<uint8_t>;

void put16(Bytes* b, unsigned v) {
    b->push_back((uint8_t)v);
    b->push_back((uint8_t)(v >> 8));
}
void put32(Bytes* b, uint32_t v) {
    put16(b, v & 0xFFFF);
    put16(b, v >> 16);
}

// A TIM with one palette at `clutY` and its picture at VRAM (0,0), 256 rows of
// `words` 16-bit words: how all of these files are laid out.
Bytes makeTim(int bpp, const uint8_t* clut, int colours, int clutY, const Bytes& pixels,
              int words) {
    Bytes t;
    put32(&t, 0x10);
    put32(&t, bpp == 4 ? 8 : 9);
    put32(&t, 12 + (uint32_t)colours * 2);
    for (int v : {0, clutY, colours, 1}) put16(&t, (unsigned)v);
    t.insert(t.end(), clut, clut + colours * 2);
    put32(&t, 12 + (uint32_t)pixels.size());
    for (int v : {0, 0, words, 256}) put16(&t, (unsigned)v);
    t.insert(t.end(), pixels.begin(), pixels.end());
    return t;
}

std::string dirIn(const std::string& bio, const char* name) {
    for (const auto& e : listDirectory(bio))
        if (toLower(e) == toLower(name)) return joinPath(bio, e);
    return joinPath(bio, name);
}

bool has(const std::string& dir, const std::string& name) {
    for (const auto& e : listDirectory(dir))
        if (toLower(e) == toLower(name)) return true;
    return false;
}

// PS1 FONT.TIM, 768x256 4 bpp with a row of palettes -> FONTUS.TIM: its first
// 256-wide page and first palette.
bool westernFont(const Bytes& ps1, Bytes* out) {
    const size_t n = ps1.size();
    if (n < 64 || readU32(ps1.data(), n, 0) != 0x10 || readU32(ps1.data(), n, 4) != 8) return false;
    const size_t img = 8 + (size_t)readU32(ps1.data(), n, 8);
    if (img + 12 > n || readU16(ps1.data(), n, img + 8) != 192 ||
        readU16(ps1.data(), n, img + 10) != 256 || img + 12 + 384u * 256u > n)
        return false;
    Bytes pixels;
    for (int y = 0; y < 256; ++y) {
        const uint8_t* row = &ps1[img + 12 + (size_t)y * 384];
        pixels.insert(pixels.end(), row, row + 128);
    }
    *out = makeTim(4, &ps1[20], 16, 480, pixels, 64);
    (*out)[13] = 1;   // the palette at VRAM x 256, as the PC file has it
    return true;
}

// One half of a western PS1 document file as the PC's page: 256x256 4 bpp, the
// 192 rows it has and background below. False for an unused half.
bool westernPage(const Bytes& d, int half, Bytes* tim) {
    if (d.size() != 64 + 256u * 192u) return false;
    const uint8_t blank = d[64];
    Bytes pixels;
    for (int y = 0; y < 192; ++y) {
        const uint8_t* row = &d[64 + (size_t)y * 256 + half * 128];
        pixels.insert(pixels.end(), row, row + 128);
    }
    bool used = false;
    for (uint8_t v : pixels) used = used || v != pixels[0];
    if (!used) return false;
    pixels.resize(128 * 256, blank);
    *tim = makeTim(4, &d[half * 32], 16, 480, pixels, 64);
    return true;
}

// A Japanese PS1 text page, 512x136 4 bpp -> TEXTM: 256x256 8 bpp, the two
// halves one above the other. The PC gives each 128 rows, so when a half uses
// its last ones, blank rows between its lines go.
bool japanesePage(const Bytes& d, Bytes* tim) {
    constexpr int kRows = 136;
    if (d.size() < 32 + 256u * kRows) return false;
    const uint8_t blank = d[32] & 15;
    Bytes pixels;
    for (int half = 0; half < 2; ++half) {
        std::vector<Bytes> rows;
        for (int y = 0; y < kRows; ++y) {
            Bytes r(256);
            for (int x = 0; x < 256; ++x) {
                const uint8_t b = d[32 + (size_t)y * 256 + half * 128 + x / 2];
                r[x] = (x & 1) ? (b >> 4) : (b & 15);
            }
            rows.push_back(std::move(r));
        }
        const Bytes empty(256, blank);
        while (rows.size() > 128) {
            if (rows.back() == empty) {
                rows.pop_back();
                continue;
            }
            // One row out of the widest gap between two lines.
            size_t bestAt = 0, best = 0, run = 0;
            for (size_t y = 0; y < rows.size(); ++y) {
                run = rows[y] == empty ? run + 1 : 0;
                if (run > best && run <= y) {
                    best = run;
                    bestAt = y;
                }
            }
            if (best == 0) return false;
            rows.erase(rows.begin() + bestAt);
        }
        for (const Bytes& r : rows) pixels.insert(pixels.end(), r.begin(), r.end());
    }
    Bytes clut(d.begin(), d.begin() + 32);
    clut.resize(512, 0);
    *tim = makeTim(8, clut.data(), 256, 480, pixels, 128);
    return true;
}

}  // namespace

std::vector<std::pair<std::string, Bytes>> westernPs1Documents(const AssetSource& src) {
    constexpr size_t kSize = 64 + 256u * 192u, kPadded = 25 * 2048;
    std::vector<std::pair<std::string, Bytes>> out;
    Bytes d;
    for (const auto& f : src.list("Item_m2")) {
        const std::string low = toLower(f);
        if (low.rfind("filem_", 0) == 0 && low.size() == 12 && extensionOf(low) == ".pix" &&
            src.read("Item_m2", f, &d) && d.size() == kSize)
            out.push_back({toUpper(f), d});
    }
    if (!out.empty() || !src.read("Item_m2", "FILEM.PIX", &d)) return out;
    // Files per document, in the archive's order.
    static const struct {
        char document;
        int files;
    } kOrder[] = {{'L', 2}, {'M', 3}, {'N', 6}, {'O', 2}, {'P', 1}, {'Q', 3}, {'R', 4}, {'S', 4},
                  {'T', 5}, {'U', 3}, {'V', 3}, {'W', 2}, {'X', 2}, {'Y', 2}, {'Z', 2}, {'0', 2}};
    if (d.size() != 46 * kPadded) return out;
    size_t at = 0;
    for (const auto& o : kOrder)
        for (int k = 0; k < o.files; ++k, at += kPadded)
            out.push_back({std::string("FILEM_") + o.document + std::to_string(k) + ".PIX",
                           Bytes(d.begin() + at, d.begin() + at + kSize)});
    std::sort(out.begin(), out.end());
    return out;
}

bool hasLayoutFiles(const std::string& bio, bool japanese) {
    const std::string data = dirIn(bio, "Data"), item = dirIn(bio, "Item_m2");
    return japanese ? has(data, "FONT.TIM") && has(item, "FILEI01.TIM") && has(item, "TEXTM_N0.TIM")
                    : has(data, "FONTUS.TIM") && has(item, "FILEM_N0.PIX");
}

bool addLayoutFiles(const AssetSource& src, const ReleaseInfo& info, const std::string& bio,
                    const Progress& progress, std::string* error) {
    const bool japanese = langInfo(info.lang).japanese;
    if (japanese && !has(dirIn(bio, "Data"), "FONT02.PIX")) {
        // The kanji of the laboratory (stage 5), which FONT.TIM does not hold.
        // Checked on its own: trees made before the game read it lack it.
        Bytes lab;
        if (src.read("Data", "FONT02.PIX", &lab) &&
            !writeFile(joinPath(dirIn(bio, "Data"), "FONT02.PIX"), lab)) {
            if (error) *error = "cannot write FONT02.PIX";
            return false;
        }
    }
    if (hasLayoutFiles(bio, japanese) || info.platform == Platform::Saturn) return true;
    const std::string data = dirIn(bio, "Data"), item = dirIn(bio, "Item_m2");
    int written = 0;
    auto write = [&](const std::string& dir, const std::string& name, const Bytes& d) {
        if (has(dir, name)) return true;
        if (!writeFile(joinPath(dir, name), d)) {
            if (error) *error = "cannot write " + joinPath(dir, name);
            return false;
        }
        ++written;
        return true;
    };
    const bool ps1 = info.platform == Platform::Ps1;
    Bytes d;
    if (japanese) {
        if (src.read("Data", "FONT.TIM", &d) && !write(data, "FONT.TIM", d)) return false;
    } else {
        Bytes font;
        if (src.read("Data", "FONTUS.TIM", &d) ? !write(data, "FONTUS.TIM", d)
            : src.read("Data", "FONT.TIM", &d) && westernFont(d, &font) &&
                  !write(data, "FONTUS.TIM", font))
            return false;
    }

    std::map<std::string, std::vector<Bytes>> documents;   // western PS1: FILEM_N0 -> pages
    for (const auto& f : src.list("Item_m2")) {
        const std::string low = toLower(f);
        if (ps1 && !japanese) break;   // westernPs1Documents, below
        const bool page = low.rfind("filem_", 0) == 0 && low.size() == 12 &&
                          (extensionOf(low) == ".pix" || extensionOf(low) == ".gpx");
        const bool plain = japanese ? extensionOf(low) == ".tim" &&
                                          (low.rfind("filei", 0) == 0 || low.rfind("textm_", 0) == 0)
                                    : page && !ps1;
        if (!plain && !(page && ps1)) continue;
        if (!src.read("Item_m2", f, &d)) continue;
        Bytes tim;
        if (plain) {
            // The German PC release calls its documents .GPX.
            if (!write(item, page ? toUpper(low.substr(0, 8)) + ".PIX" : toUpper(f), d))
                return false;
        } else {
            if (!japanesePage(d, &tim)) progress.info("  " + f + ": unexpected layout - skipped");
            else if (!write(item, "TEXTM_" + toUpper(low.substr(6, 2)) + ".TIM", tim)) return false;
        }
    }
    if (ps1 && !japanese) {
        // They come sorted: FILEM_N0, FILEM_N1, ... two pages each.
        for (const auto& file : westernPs1Documents(src)) {
            Bytes tim;
            for (int half = 0; half < 2; ++half)
                if (westernPage(file.second, half, &tim))
                    documents[file.first.substr(0, 7) + "0.PIX"].push_back(tim);
        }
    }
    // A document with an odd number of pages leaves the last half to a filler,
    // the same one in eight documents. Two of the real ones also end alike.
    std::map<Bytes, int> lastPages;
    for (const auto& doc : documents) ++lastPages[doc.second.back()];
    for (auto& doc : documents)
        if (doc.second.size() > 1 && lastPages[doc.second.back()] > 2) doc.second.pop_back();
    for (const auto& doc : documents) {
        // A 16-entry table - each page's offset, then the file's end - and the
        // pages, packed.
        Bytes body, out;
        std::vector<uint32_t> at;
        for (const Bytes& t : doc.second) {
            at.push_back(64 + (uint32_t)body.size());
            const Bytes packed = lzwPack(t);
            body.insert(body.end(), packed.begin(), packed.end());
        }
        at.push_back(64 + (uint32_t)body.size());
        at.resize(16, 0);
        for (uint32_t v : at) put32(&out, v);
        out.insert(out.end(), body.begin(), body.end());
        if (!write(item, doc.first, out)) return false;
    }
    if (written)
        progress.info("  " + std::to_string(written) + " file(s) the game needs for " +
                      (japanese ? "Japanese" : "western") + " text added to the base tree");
    return true;
}

}  // namespace re1
