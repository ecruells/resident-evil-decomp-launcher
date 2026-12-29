#pragma once
// The imports behind the setup wizard's steps. Each one takes a source the
// player picked, checks that it is what the step expects, and adds it to the
// installation in `target`:
//
//   <target>/BIO      the base tree: the PC release's data, every language, the
//                     PS1's better sounds, the alternative soundtracks
//   <target>/DC       what the Director's Cut changes or adds
//   <target>/SATURN   the same for the Sega Saturn, whatever its region
//   <target>/HD       high-resolution replacements
//
// They can be run again and in any order after the base import: files are
// replaced, languages only ever gain what is missing.
//
// Every function returns false with a readable `error`, "cancelled" when
// Progress::cancelled said so.

#include "core/Formats.h"
#include "core/HdPack.h"
#include "core/Identify.h"
#include "core/Types.h"

#include <string>
#include <vector>

namespace re1 {

struct ImportTarget {
    std::string root;
    ImportFormats formats;

    std::string bio() const;
    std::string dc() const;
    std::string saturn() const;
};

// Step 2. A PC release (any region) from a folder or an image. The first one
// becomes the base tree; a later one of another language adds its language and
// the files only it has.
bool importBase(const std::string& source, const ImportTarget& target,
                const Progress& progress, std::string* error);

// Step 3. A Director's Cut disc, either version.
struct DcImportOptions {
    std::string image;
    // The disc's sound effects and voices (44.1 kHz stereo) in place of the
    // PC's 22 kHz ones, and its music - except from the Dual Shock disc, whose
    // music is a different soundtrack.
    bool audio = true;
    // The disc's movies in place of the base tree's.
    bool movies = false;
};
bool importDirectorsCut(const DcImportOptions& o, const ImportTarget& target,
                        const Progress& progress, std::string* error);

// Step 4. What only the Dual Shock Ver. has.
struct DualShockImportOptions {
    std::string image;
    bool music = true;       // BIO/Sound/alt/DUALSHOCK
    bool vibration = true;   // room scripts, in BIO and DC
    bool movies = false;     // BIO/Movie/DUALSHOCK
    bool warning = false;    // BIO/Data/GWARNIN1
};
bool importDualShock(const DualShockImportOptions& o, const ImportTarget& target,
                     const Progress& progress, std::string* error);

// Step 5. A Sega Saturn disc of any region (core/SaturnOverlay.cpp).
struct SaturnImportOptions {
    std::string image;
    bool music = true;       // every room's music, BIO/Sound/alt/SATURN
};
bool importSaturn(const SaturnImportOptions& o, const ImportTarget& target,
                  const Progress& progress, std::string* error);

// Step 7. An HD pack: a .zip holding hires / movie / bio1dc, or those folders.
struct HdImportOptions {
    std::string zip;         // when set, the folders below are found inside it
    std::string hires;
    std::string movie;
    std::string bio1dc;      // the folder itself or its hires
    HdCapcomIntro capcom = HdCapcomIntro::PackDefault;
    HdDm7Clip dm7 = HdDm7Clip::PackDefault;
};
bool importHd(const HdImportOptions& o, const ImportTarget& target,
              const Progress& progress, std::string* error);

// Adds a language from any release of the game, touching nothing else.
bool importLanguage(const std::string& source, const ImportTarget& target,
                    const Progress& progress, std::string* error);

// --- shared by the importers ------------------------------------------------

// The directory under `dir` whose name matches `name` without regard to case,
// or `dir/name` when there is none yet.
std::string childDir(const std::string& dir, const std::string& name);

}  // namespace re1
