#pragma once
// The languages the official releases come in, and how each one's text is
// encoded.
//
// Every western release - USA, European, Asian and Russian PC discs, both PS1
// versions, the Saturn - shares one font layout, whose sheet already carries
// the accented letters of the French and German discs. Those two only differ
// from English in which cells their text uses, which a locale states in
// data/font.json (the game's docs/LOCALIZATION.md, section 3).

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

enum class Lang { English, Japanese, French, German };

struct LangInfo {
    const char* id;     // the locale's folder: "en_us"
    const char* name;   // what the game's LANGUAGE option shows (A-Z only)
    bool japanese;      // the Japanese text layout (FONT.TIM)
};

const LangInfo& langInfo(Lang lang);

// A glyph a language's text uses beyond the game's built-in western table.
struct ExtraGlyph {
    unsigned codepoint;
    uint8_t cell;
};
// Empty for English and Japanese, whose tables are built into the game.
const std::vector<ExtraGlyph>& extraGlyphs(Lang lang);

// data/font.json for the language, "" when it needs none.
std::string fontJson(Lang lang);

// Which language raw message bytes are written in: the Japanese encoding uses
// two-byte glyphs, French and German their own accented cells. Feed it a few
// rooms' messages; a handful of lines settles it.
class LanguageVote {
public:
    // One message, up to its terminator.
    void add(const uint8_t* text, size_t size);
    size_t glyphs() const { return m_glyphs; }
    Lang result() const;

private:
    size_t m_glyphs = 0;
    size_t m_twoByte = 0;
    size_t m_german = 0;
    size_t m_french = 0;
};

}  // namespace re1
