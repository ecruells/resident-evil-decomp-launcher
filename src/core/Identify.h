#pragma once
// What a folder or disc image the user picked is: which machine, which edition,
// which region and language. The setup wizard shows it, checks it against the
// step it was picked for, and derives the locale from it.

#include "core/AssetSource.h"
#include "core/Language.h"

#include <string>

namespace re1 {

enum class Platform { Unknown, Pc, Ps1, Saturn };
enum class Edition {
    Original,
    DirectorsCut,
    DualShock,     // Director's Cut - Dual Shock Ver.
    BonusDisc,     // the Japanese Dual Shock's second disc: movies and saves only
    Demo,
};

struct ReleaseInfo {
    Platform platform = Platform::Unknown;
    Edition edition = Edition::Original;
    Lang lang = Lang::English;
    std::string region;     // "USA", "Europe", "Japan", "France", "Germany", "Russia", ""
    std::string serial;     // PS1 boot executable, "SLUS-00551"
    std::string title;      // "Resident Evil: Director's Cut (USA)"
    std::string note;       // something to tell whoever picked it, or ""
    bool isImage = false;
    bool rawAudio = false;  // the image keeps CD-XA audio (voices, movies)
    bool pal = false;       // 50 Hz text timing
    bool hasSubtitles = false;   // JIMAKU*.RGB

    bool known() const { return platform != Platform::Unknown; }
};

// Fills `info` for the source. False (with `error`) when nothing usable is
// there; a readable disc of some other game comes back as Platform::Unknown.
bool identifyRelease(const AssetSource& src, ReleaseInfo* info);
bool identifyRelease(const std::string& path, ReleaseInfo* info, std::string* error);

}  // namespace re1
