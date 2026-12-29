#pragma once
// The interface text of a language, for the locale's globals/ and the few
// table entries only the PC game has: title menu, save screen, dialogs, key
// configuration, the port's OPTIONS pages and the Battle Game.
//
// No disc holds all of it in a form that can be read out - the title's words
// are pictures, the PS1 save screen talks about memory cards, and the OPTIONS
// pages are the port's own - so it is written here once per language, in the
// words of the official releases where they have them. Existing files are
// completed with it, never overwritten (JsonMerge.h).

#include "core/Language.h"

#include <vector>

namespace re1 {

struct LanguageFile {
    const char* path;       // inside the locale: "globals/title.json"
    const char* json;
    bool onlyIfPresent;     // completes a table read from a disc; useless alone
};

// Empty for English and Japanese, which are built into the game.
const std::vector<LanguageFile>& languageText(Lang lang);

}  // namespace re1
