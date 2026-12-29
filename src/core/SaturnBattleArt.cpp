#include "core/SaturnBattleArt.h"

#include "core/Util.h"

#include <cstdlib>

namespace re1 {
namespace {

constexpr size_t kBattleSize = 225280, kWapon3Size = 6824;
constexpr size_t kFontA = 0x0030, kFontPal = 0x1430, kFontB = 0x1630, kBmp = 0x10000;
constexpr size_t kLabels = 0x0028, kLabelsPal = 0x18A8;   // in WAPON3.BIN's layout
constexpr size_t kJpnLabels = 0x35000, kJpnPrompts = 0x31EB0, kJpnPromptPal = 0x32EB0;
constexpr int kPromptV = 80;

uint16_t be16(const uint8_t* p) { return (uint16_t)((p[0] << 8) | p[1]); }

struct Palette {
    uint16_t c[16];
};
Palette readPalette(const uint8_t* p) {
    Palette pal;
    for (int i = 0; i < 16; ++i) pal.c[i] = be16(p + 2 * i) & 0x7FFF;
    return pal;
}

SaturnArtPicture blank(int w, int h) {
    SaturnArtPicture p;
    p.w = w;
    p.h = h;
    p.rgba.assign((size_t)w * h * 4, 0);
    return p;
}

// Index 0 is the hole; so is black, the colour the game keys on.
void put(SaturnArtPicture* p, int x, int y, const Palette& pal, int index) {
    const uint16_t c = pal.c[index];
    if (index == 0 || c == 0) return;
    uint8_t* d = &p->rgba[((size_t)y * p->w + x) * 4];
    for (int k = 0; k < 3; ++k) d[k] = (uint8_t)(((c >> (5 * k)) & 31) * 255 / 31);
    d[3] = 255;
}

// One 8x8 4 bpp cell, left pixel in the high nibble.
void cell(SaturnArtPicture* p, const uint8_t* src, int x, int y, const Palette& pal) {
    for (int row = 0; row < 8; ++row)
        for (int col = 0; col < 8; ++col) {
            const uint8_t b = src[row * 4 + col / 2];
            put(p, x + col, y + row, pal, (col & 1) ? (b & 15) : (b >> 4));
        }
}

int luma(uint16_t c) { return (c & 31) + ((c >> 5) & 31) + ((c >> 10) & 31); }

}  // namespace

bool buildSaturnBattleArt(const std::vector<uint8_t>& bat, const std::vector<uint8_t>& wap,
                          SaturnRegion region, SaturnBattleArt* out, std::string* why) {
    const bool jpn = region == SaturnRegion::Jpn;
    if (bat.size() != kBattleSize || bat[kBmp] != 'B' || bat[kBmp + 1] != 'M' ||
        (!jpn && wap.size() != kWapon3Size)) {
        *why = "the Battle Game's art files are not the expected ones";
        return false;
    }

    out->fonts = blank(256, 144);
    const Palette font = readPalette(&bat[kFontPal]);
    for (int k = 0; k < 40; ++k) {
        const uint8_t* g = &bat[kFontB + k * 64];
        const int x = (k % 32) * 8, y = (k / 32) * 16;
        cell(&out->fonts, g, x, y, font);
        cell(&out->fonts, g + 32, x, y + 8, font);
    }
    for (int k = 0; k < 40; ++k) {
        const uint8_t* g = &bat[kFontA + k * 128];
        const int x = (k % 16) * 16, y = 32 + (k / 16) * 16;
        cell(&out->fonts, g, x, y, font);
        cell(&out->fonts, g + 32, x + 8, y, font);
        cell(&out->fonts, g + 64, x, y + 8, font);
        cell(&out->fonts, g + 96, x + 8, y + 8, font);
    }
    if (jpn) {
        // The prompts have a grey ramp of their own; the page has the fonts'
        // one palette, so each shade goes to that ramp's nearest.
        const Palette prompt = readPalette(&bat[kJpnPromptPal]);
        int remap[16] = {0};
        for (int i = 1; i < 16; ++i) {
            int best = 1;
            for (int k = 2; k < 16; ++k)
                if (std::abs(luma(font.c[k]) - luma(prompt.c[i])) <
                    std::abs(luma(font.c[best]) - luma(prompt.c[i])))
                    best = k;
            remap[i] = best;
        }
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 128; ++x) {
                const uint8_t b = bat[kJpnPrompts + (size_t)y * 64 + x / 2];
                put(&out->fonts, x, kPromptV + y, font, remap[(x & 1) ? (b & 15) : (b >> 4)]);
            }
    }

    out->labels = blank(256, 64);
    const uint8_t* lab = jpn ? &bat[kJpnLabels] : wap.data();
    const Palette label = readPalette(lab + kLabelsPal);
    for (int n = 0; n < 7; ++n)
        for (int c = 0; c < 14; ++c) {
            const uint8_t* g = lab + kLabels + (n * 14 + c) * 64;
            const int x = (n % 2) * 112 + c * 8, y = (n / 2) * 16;
            cell(&out->labels, g, x, y, label);
            cell(&out->labels, g + 32, x, y + 8, label);
        }

    // The backdrop: an 8 bpp Windows bitmap, bottom row first.
    out->backdrop = blank(320, 240);
    const size_t n = bat.size();
    const size_t bits = kBmp + readU32(bat.data(), n, kBmp + 10);
    const size_t pal = kBmp + 14 + readU32(bat.data(), n, kBmp + 14);
    const int w = (int)readU32(bat.data(), n, kBmp + 18), h = (int)readU32(bat.data(), n, kBmp + 22);
    const int stride = (w + 3) & ~3;
    if (w <= 0 || h <= 0 || bits + (size_t)stride * h > n || pal + 1024 > n) {
        *why = "the Battle Game's backdrop is damaged";
        return false;
    }
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 320; ++x) {
            uint8_t* d = &out->backdrop.rgba[((size_t)y * 320 + x) * 4];
            d[3] = 255;
            if (x >= w || y >= h) continue;
            const uint8_t* e = &bat[pal + bat[bits + (size_t)(h - 1 - y) * stride + x] * 4u];
            for (int k = 0; k < 3; ++k) d[k] = (uint8_t)((e[2 - k] >> 3) * 255 / 31);
        }
    return true;
}

}  // namespace re1
