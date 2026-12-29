#include "core/Language.h"

#include <cstdio>

namespace re1 {

const LangInfo& langInfo(Lang lang) {
    static const LangInfo kInfo[] = {
        {"en_us", "ENGLISH", false},
        {"ja_jp", "JAPANESE", true},
        {"fr_fr", "FRANCAIS", false},
        {"de_de", "DEUTSCH", false},
    };
    return kInfo[(int)lang];
}

const std::vector<ExtraGlyph>& extraGlyphs(Lang lang) {
    // The font sheet's fifth to seventh text rows (8x14 cells, 18 to a row,
    // the first cell of row 0 being code 0x00).
    static const std::vector<ExtraGlyph> kNone;
    static const std::vector<ExtraGlyph> kAccents = {
        {0xC4, 0x57}, {0xE4, 0x58}, {0xD6, 0x59}, {0xF6, 0x5A}, {0xDC, 0x5B}, {0xFC, 0x5C},
        {0xDF, 0x5D}, {0xC0, 0x5E}, {0xE0, 0x5F}, {0xC2, 0x60}, {0xE2, 0x61}, {0xC8, 0x62},
        {0xE8, 0x63}, {0xC9, 0x64}, {0xE9, 0x65}, {0xCA, 0x66}, {0xEA, 0x67}, {0xCF, 0x68},
        {0xEF, 0x69}, {0xCE, 0x6A}, {0xEE, 0x6B}, {0xD4, 0x6C}, {0xF4, 0x6D}, {0xD9, 0x6E},
        {0xF9, 0x6F}, {0xDB, 0x70}, {0xFB, 0x71}, {0xC7, 0x72}, {0xE7, 0x73}, {0xB7, 0x3C},
        {0x2026, 0x7A}, {0x2049, 0x1C},
        {'+', 0x7D},  {'=', 0x7E},  {'&', 0x7F},
    };
    return lang == Lang::French || lang == Lang::German ? kAccents : kNone;
}

std::string fontJson(Lang lang) {
    const auto& glyphs = extraGlyphs(lang);
    if (glyphs.empty()) return std::string();
    std::string s = "{\n  \"glyphs\": {";
    for (size_t i = 0; i < glyphs.size(); ++i) {
        const unsigned c = glyphs[i].codepoint;
        s += i == 0 ? "\n    \"" : (i % 8 == 0 ? ",\n    \"" : ", \"");
        if (c < 0x80) {
            s += (char)c;
        } else if (c < 0x800) {
            s += (char)(0xC0 | (c >> 6));
            s += (char)(0x80 | (c & 0x3F));
        } else {
            s += (char)(0xE0 | (c >> 12));
            s += (char)(0x80 | ((c >> 6) & 0x3F));
            s += (char)(0x80 | (c & 0x3F));
        }
        s += "\": " + std::to_string((int)glyphs[i].cell);
    }
    s += "\n  }\n}\n";
    return s;
}

void LanguageVote::add(const uint8_t* p, size_t n) {
    for (size_t i = 0; i < n;) {
        const uint8_t b = p[i];
        if (b == 0x01 || b == 0x08) return;   // end / yes-no block
        if (b >= 0x03 && b <= 0x06) {         // control code + operand
            i += 2;
            continue;
        }
        if (b == 0xF8 || b == 0xF9 || b == 0xFA) {
            ++m_twoByte;
            ++m_glyphs;
            i += 2;
            continue;
        }
        if (b >= 0x0C && b < 0xF8) {
            ++m_glyphs;
            if (b == 0x58 || b == 0x5A || b == 0x5C || b == 0x5D) ++m_german;
            if (b == 0x5F || b == 0x63 || b == 0x65 || b == 0x67 || b == 0x73) ++m_french;
        }
        ++i;
    }
}

Lang LanguageVote::result() const {
    if (m_glyphs == 0) return Lang::English;
    // Kana live on the one-byte cells too, the accented ones included, so the
    // two-byte test comes first.
    if (m_twoByte * 50 > m_glyphs) return Lang::Japanese;
    if ((m_german + m_french) * 200 < m_glyphs) return Lang::English;
    return m_german > m_french ? Lang::German : Lang::French;
}

}  // namespace re1
