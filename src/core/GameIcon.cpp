#include "core/GameIcon.h"

#include "core/AssetSource.h"
#include "core/Util.h"

#include <miniz.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace re1 {
namespace {

using Bytes = std::vector<uint8_t>;

constexpr int kMaxSide = 1024;
constexpr size_t kMaxFile = 32u << 20;   // no executable of the game comes close

uint32_t be32(const uint8_t* p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

// 8-bit, non-interlaced PNG: what icon editors store in an .ico.
bool decodePng(const uint8_t* d, size_t n, IconImage* out) {
    static const uint8_t kSig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
    if (n < 8 || std::memcmp(d, kSig, 8) != 0) return false;
    uint32_t w = 0, h = 0;
    int type = -1;
    Bytes palette, alpha, idat;
    for (size_t at = 8; at + 12 <= n;) {
        const uint32_t len = be32(d + at);
        const uint8_t *tag = d + at + 4, *body = d + at + 8;
        if (len > n - at - 12) return false;
        if (std::memcmp(tag, "IHDR", 4) == 0) {
            if (len < 13 || body[8] != 8 || body[12] != 0) return false;
            w = be32(body);
            h = be32(body + 4);
            type = body[9];
        } else if (std::memcmp(tag, "PLTE", 4) == 0) {
            palette.assign(body, body + len);
        } else if (std::memcmp(tag, "tRNS", 4) == 0) {
            alpha.assign(body, body + len);
        } else if (std::memcmp(tag, "IDAT", 4) == 0) {
            idat.insert(idat.end(), body, body + len);
        }
        at += 12 + (size_t)len;
    }
    const int ch = type == 0 || type == 3 ? 1 : type == 4 ? 2 : type == 2 ? 3 : type == 6 ? 4 : 0;
    if (ch == 0 || w == 0 || h == 0 || w > (uint32_t)kMaxSide || h > (uint32_t)kMaxSide) return false;
    const size_t row = (size_t)w * ch;
    Bytes raw((row + 1) * h);
    if (tinfl_decompress_mem_to_mem(raw.data(), raw.size(), idat.data(), idat.size(),
                                    TINFL_FLAG_PARSE_ZLIB_HEADER) != raw.size())
        return false;

    out->width = (int)w;
    out->height = (int)h;
    out->rgba.assign((size_t)w * h * 4, 255);
    const Bytes zero(row, 0);
    const uint8_t* up = zero.data();
    for (uint32_t y = 0; y < h; ++y) {
        uint8_t* cur = &raw[y * (row + 1) + 1];
        const uint8_t filter = cur[-1];
        if (filter > 4) return false;
        for (size_t i = 0; i < row; ++i) {
            const int a = i >= (size_t)ch ? cur[i - ch] : 0, b = up[i],
                      c = i >= (size_t)ch ? up[i - ch] : 0;
            int add = 0;
            if (filter == 1) add = a;
            else if (filter == 2) add = b;
            else if (filter == 3) add = (a + b) / 2;
            else if (filter == 4) {
                const int pa = std::abs(b - c), pb = std::abs(a - c), pc = std::abs(a + b - 2 * c);
                add = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
            }
            cur[i] = (uint8_t)(cur[i] + add);
        }
        for (uint32_t x = 0; x < w; ++x) {
            const uint8_t* p = cur + (size_t)x * ch;
            uint8_t* o = &out->rgba[((size_t)y * w + x) * 4];
            if (type == 3) {
                if ((size_t)p[0] * 3 + 3 > palette.size()) return false;
                std::memcpy(o, &palette[(size_t)p[0] * 3], 3);
                if (p[0] < alpha.size()) o[3] = alpha[p[0]];
            } else {
                for (int k = 0; k < 3; ++k) o[k] = p[ch >= 3 ? k : 0];
                if (type == 4 || type == 6) o[3] = p[ch - 1];
            }
        }
        up = cur;
    }
    return true;
}

// The picture of one .ico entry: a PNG, or a DIB whose height counts the
// 1-bit transparency mask under the picture as well.
bool decodeEntry(const uint8_t* d, size_t n, IconImage* out) {
    if (decodePng(d, n, out)) return true;
    const uint32_t header = readU32(d, n, 0);
    const int w = (int)readU32(d, n, 4), h = (int)readU32(d, n, 8) / 2;
    const int bpp = readU16(d, n, 14);
    if (header < 40 || header > n || readU32(d, n, 16) != 0) return false;   // only BI_RGB
    if (w <= 0 || h <= 0 || w > kMaxSide || h > kMaxSide) return false;
    if (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32) return false;
    size_t colours = 0;
    if (bpp <= 8) {
        colours = readU32(d, n, 32);
        if (colours == 0 || colours > (size_t)1 << bpp) colours = (size_t)1 << bpp;
    }
    const size_t palette = header, pixels = palette + colours * 4;
    const size_t stride = ((size_t)w * bpp + 31) / 32 * 4, maskStride = ((size_t)w + 31) / 32 * 4;
    const size_t mask = pixels + stride * h;
    if (mask > n) return false;
    const bool hasMask = mask + maskStride * h <= n;

    out->width = w;
    out->height = h;
    out->rgba.assign((size_t)w * h * 4, 255);
    bool anyAlpha = false;
    for (int y = 0; y < h; ++y) {
        const uint8_t* row = d + pixels + stride * (h - 1 - y);
        for (int x = 0; x < w; ++x) {
            uint8_t* o = &out->rgba[((size_t)y * w + x) * 4];
            const uint8_t* bgr;
            if (bpp <= 8) {
                const unsigned i =
                    row[(size_t)x * bpp / 8] >> (8 - bpp - x * bpp % 8) & ((1u << bpp) - 1);
                if (i >= colours) return false;
                bgr = d + palette + i * 4;
            } else {
                bgr = row + (size_t)x * bpp / 8;
            }
            o[0] = bgr[2];
            o[1] = bgr[1];
            o[2] = bgr[0];
            if (bpp == 32) anyAlpha |= (o[3] = bgr[3]) != 0;
        }
    }
    if (anyAlpha) return true;
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            const bool clear =
                hasMask && (d[mask + maskStride * (h - 1 - y) + x / 8] >> (7 - x % 8) & 1);
            out->rgba[((size_t)y * w + x) * 4 + 3] = clear ? 0 : 255;
        }
    return true;
}

// Keeps the entry with the most colours of each size.
struct Sizes {
    std::vector<IconImage> images;
    std::vector<int> depths;

    void add(const uint8_t* d, size_t n, int depth) {
        IconImage img;
        if (!decodeEntry(d, n, &img)) return;
        for (size_t i = 0; i < images.size(); ++i) {
            if (images[i].width != img.width || images[i].height != img.height) continue;
            if (depth > depths[i]) {
                images[i] = std::move(img);
                depths[i] = depth;
            }
            return;
        }
        images.push_back(std::move(img));
        depths.push_back(depth);
    }
};

void put16(Bytes& b, uint32_t v) {
    b.push_back((uint8_t)v);
    b.push_back((uint8_t)(v >> 8));
}
void put32(Bytes& b, uint32_t v) {
    put16(b, v);
    put16(b, v >> 16);
}

IconImage enlarged(const IconImage& src, int times) {
    IconImage out;
    out.width = src.width * times;
    out.height = src.height * times;
    out.rgba.resize((size_t)out.width * out.height * 4);
    for (int y = 0; y < out.height; ++y)
        for (int x = 0; x < out.width; ++x)
            std::memcpy(&out.rgba[((size_t)y * out.width + x) * 4],
                        &src.rgba[((size_t)(y / times) * src.width + x / times) * 4], 4);
    return out;
}

void addIcon(std::vector<GameIcon>* all, GameIcon::Kind kind, const std::string& from,
             std::vector<IconImage> images) {
    if (images.empty()) return;
    GameIcon icon;
    icon.kind = kind;
    icon.from = from;
    icon.images = std::move(images);
    for (const GameIcon& o : *all)
        if (o.largest().rgba == icon.largest().rgba) return;
    all->push_back(std::move(icon));
}

// `name` is an icon or an executable that can be the game's, not a store's
// branding or some installer.
bool interesting(const std::string& name, GameIcon::Kind* kind) {
    const std::string n = toLower(name), ext = extensionOf(n);
    if (ext == ".ico") {
        *kind = GameIcon::IcoFile;
        return n != "gog.ico" && n != "support.ico";
    }
    if (ext != ".exe") return false;
    *kind = GameIcon::Executable;
    for (const char* skip : {"unins", "isuninst", "setup", "_setup", "_isdel", "dxsetup", "dxcfg",
                             "install", "autorun"})
        if (n.rfind(skip, 0) == 0) return false;
    return true;
}

void addFile(std::vector<GameIcon>* all, GameIcon::Kind kind, const std::string& name,
             const Bytes& data) {
    addIcon(all, kind, name,
            kind == GameIcon::IcoFile ? decodeIco(data) : decodeExecutableIcon(data));
}

void addFolder(std::vector<GameIcon>* all, const std::string& dir) {
    std::vector<std::string> names = listDirectory(dir);
    std::sort(names.begin(), names.end());
    for (const std::string& name : names) {
        GameIcon::Kind kind;
        Bytes data;
        const std::string path = joinPath(dir, name);
        if (interesting(name, &kind) && isRegularFile(path) && readFile(path, &data))
            addFile(all, kind, name, data);
    }
}

}  // namespace

const IconImage& GameIcon::largest() const {
    return *std::max_element(
        images.begin(), images.end(),
        [](const IconImage& a, const IconImage& b) { return a.width < b.width; });
}

std::vector<IconImage> decodeIco(const Bytes& f) {
    Sizes sizes;
    const uint8_t* d = f.data();
    const size_t n = f.size();
    if (n < 6 || readU16(d, n, 0) != 0 || readU16(d, n, 2) != 1) return {};
    const int count = readU16(d, n, 4);
    for (int i = 0; i < count; ++i) {
        const size_t e = 6 + (size_t)i * 16;
        const size_t len = readU32(d, n, e + 8), at = readU32(d, n, e + 12);
        if (e + 16 > n || at >= n || len > n - at) break;
        sizes.add(d + at, len, readU16(d, n, e + 6));
    }
    return sizes.images;
}

std::vector<IconImage> decodeExecutableIcon(const Bytes& f) {
    const uint8_t* d = f.data();
    const size_t n = f.size();
    const size_t pe = readU32(d, n, 0x3C);
    if (n < 0x40 || d[0] != 'M' || d[1] != 'Z' || readU32(d, n, pe) != 0x4550) return {};
    const int sections = readU16(d, n, pe + 6);
    const size_t opt = pe + 24, table = opt + readU16(d, n, pe + 20);
    const size_t dirs = opt + (readU16(d, n, opt) == 0x20B ? 112 : 96);
    auto offsetOf = [&](uint32_t rva) -> size_t {
        for (int i = 0; i < sections; ++i) {
            const size_t s = table + (size_t)i * 40;
            const uint32_t va = readU32(d, n, s + 12), raw = readU32(d, n, s + 16);
            if (rva >= va && rva - va < raw) return (size_t)(rva - va) + readU32(d, n, s + 20);
        }
        return n;
    };
    const uint32_t rsrcRva = readU32(d, n, dirs + 2 * 8);
    const size_t base = rsrcRva ? offsetOf(rsrcRva) : n;
    if (base >= n) return {};

    // The entry `id` of the directory at `dir`, or its first one; 0 = none.
    // The top bit says it is a directory again.
    auto child = [&](size_t dir, int id) -> uint32_t {
        const int count = readU16(d, n, dir + 12) + readU16(d, n, dir + 14);
        for (int i = 0; i < count; ++i)
            if (id < 0 || readU32(d, n, dir + 16 + (size_t)i * 8) == (uint32_t)id)
                return readU32(d, n, dir + 20 + (size_t)i * 8);
        return 0;
    };
    // The data of resource `id` (or the first) of `type`, in its first language.
    auto resource = [&](int type, int id, size_t* len) -> size_t {
        uint32_t at = child(base, type);
        for (const int next : {id, -1}) {
            if (!(at & 0x80000000u)) return n;
            at = child(base + (at & 0x7FFFFFFF), next);
        }
        if (at == 0 || (at & 0x80000000u)) return n;
        const size_t off = offsetOf(readU32(d, n, base + at));
        *len = readU32(d, n, base + at + 4);
        return off < n && *len <= n - off ? off : n;
    };

    size_t groupLen = 0;
    const size_t group = resource(14, -1, &groupLen);   // RT_GROUP_ICON
    if (group >= n) return {};
    Sizes sizes;
    const int count = readU16(d, n, group + 4);
    for (int i = 0; i < count && 6 + ((size_t)i + 1) * 14 <= groupLen; ++i) {
        const size_t e = group + 6 + (size_t)i * 14;
        size_t len = 0;
        const size_t at = resource(3, readU16(d, n, e + 12), &len);   // RT_ICON
        if (at < n) sizes.add(d + at, len, readU16(d, n, e + 6));
    }
    return sizes.images;
}

bool decodeSaveIcon(const Bytes& f, IconImage* out) {
    // "SC", then 0x11-0x13 = one to three frames; the palette is at 0x60 and
    // the 16x16 4 bpp frames follow it.
    if (f.size() < 0x100 || f[0] != 'S' || f[1] != 'C' || f[2] < 0x11 || f[2] > 0x13) return false;
    out->width = out->height = 16;
    out->rgba.assign(16 * 16 * 4, 255);
    for (int i = 0; i < 256; ++i) {
        const int index = f[0x80 + i / 2] >> (i % 2 * 4) & 15;
        const int c = readU16(f.data(), f.size(), 0x60 + index * 2);
        uint8_t* o = &out->rgba[i * 4];
        for (int k = 0; k < 3; ++k) o[k] = (uint8_t)((c >> (k * 5) & 31) * 255 / 31);
        if (c == 0) o[3] = 0;   // as the console draws it: only 0x0000 is clear
    }
    return true;
}

std::vector<uint8_t> encodeIco(const std::vector<IconImage>& source) {
    std::vector<IconImage> images;
    for (const IconImage& i : source)
        if (i.width > 0 && i.height > 0 && i.width <= 256 && i.height <= 256) images.push_back(i);
    if (images.empty()) return {};
    std::sort(images.begin(), images.end(),
              [](const IconImage& a, const IconImage& b) { return a.width < b.width; });
    const IconImage big = images.back();
    if (big.width <= 48)
        for (int times = 2; big.width * times <= 256 && big.height * times <= 256; ++times)
            for (const int side : {32, 48, 64, 128, 256})
                if (big.width * times == side) images.push_back(enlarged(big, times));

    Bytes out, body;
    put16(out, 0);
    put16(out, 1);
    put16(out, (uint32_t)images.size());
    const size_t start = 6 + images.size() * 16;
    for (const IconImage& i : images) {
        const size_t at = body.size(), maskSize = ((size_t)i.width + 31) / 32 * 4 * i.height;
        put32(body, 40);
        put32(body, (uint32_t)i.width);
        put32(body, (uint32_t)i.height * 2);
        put16(body, 1);
        put16(body, 32);
        for (int k = 0; k < 6; ++k) put32(body, 0);
        for (int y = i.height - 1; y >= 0; --y)
            for (int x = 0; x < i.width; ++x) {
                const uint8_t* p = &i.rgba[((size_t)y * i.width + x) * 4];
                body.insert(body.end(), {p[2], p[1], p[0], p[3]});
            }
        const size_t mask = body.size();
        body.resize(mask + maskSize, 0);
        for (int y = 0; y < i.height; ++y)
            for (int x = 0; x < i.width; ++x)
                if (i.rgba[((size_t)(i.height - 1 - y) * i.width + x) * 4 + 3] == 0)
                    body[mask + maskSize / i.height * y + x / 8] |= (uint8_t)(0x80 >> x % 8);
        out.push_back((uint8_t)i.width);   // 256 is written as 0
        out.push_back((uint8_t)i.height);
        put16(out, 0);
        put16(out, 1);
        put16(out, 32);
        put32(out, (uint32_t)(body.size() - at));
        put32(out, (uint32_t)(start + at));
    }
    out.insert(out.end(), body.begin(), body.end());
    return out;
}

std::vector<GameIcon> findGameIcons(const std::string& source) {
    std::vector<GameIcon> all;
    AssetSource src;
    std::string err;
    if (!src.open(source, &err)) return all;
    if (src.isImage()) {
        for (const DiscEntry& e : src.image().entries()) {
            GameIcon::Kind kind;
            Bytes data;
            const std::string name = baseName(e.path);
            if (!e.directory && e.size <= kMaxFile && interesting(name, &kind) &&
                src.image().readFile(e, &data))
                addFile(&all, kind, name, data);
        }
    } else {
        addFolder(&all, source);
        // The data folder (USA) itself was picked: the executable is beside it.
        std::string dir = source;
        while (dir.size() > 1 && (dir.back() == '/' || dir.back() == '\\')) dir.pop_back();
        const size_t cut = dir.find_last_of("/\\");
        if (all.empty() && src.root() == source && cut != std::string::npos && cut > 0)
            addFolder(&all, dir.substr(0, cut));
    }
    Bytes card;
    IconImage img;
    // The PC release has this file too: enough for a data folder without its game.
    if (all.empty() && src.read("DATA", "BIO_CARD.DAT", &card) && decodeSaveIcon(card, &img))
        addIcon(&all, GameIcon::MemoryCard, "BIO_CARD.DAT", {img});
    std::stable_sort(all.begin(), all.end(),
                     [](const GameIcon& a, const GameIcon& b) { return a.kind < b.kind; });
    return all;
}

}  // namespace re1
