#pragma once
// The unified BIO tree's locales (the game's docs/LOCALIZATION.md): what a
// release's files carry in its language, written as <BIO>/locales/<id>/.
//
//   stages/<mode>/<stageN>/<roomXYYZ>.json  every RDT's message table, as the
//       game's own codec reads it (src/shared/game/LocaleTextCodec.cpp). For a
//       mode other than "standard" only the rooms whose text differs from the
//       locale's standard room are written: the game falls back to standard/.
//   globals/messages.json, items/*.json     the text a PS1 disc keeps in its
//       executable, or a PC one, for the languages the game has not built in
//   data/  maps/  files/                    the pictures that carry text, as
//       lossless WebP: the game shows a locale picture in place of the texture
//       it builds from the file of the same name
//   data/font.json, data/jimaku*            the accented letters' cells, and the
//       prologue's subtitles with their timing
//   ../locales.json                         the registry; entries are added,
//       never removed or renamed.
//
//   globals/*.json                          the interface (LanguageText.h)
//
// Nothing that exists is overwritten: a locale is the user's to edit once it
// is there, so a later run only fills in what is missing - whole files, and
// keys or null entries of the globals/ and items/ ones (JsonMerge.h).

#include "core/AssetSource.h"
#include "core/Identify.h"
#include "core/Language.h"
#include "core/Types.h"

#include <string>

namespace re1 {

struct LocaleExportStats {
    int written = 0;   // files written
    int kept = 0;      // already there, left alone
    int same = 0;      // mode rooms whose text is the standard room's
    int failed = 0;    // could not be read, decoded or written
};

// <BIO>/locales/<id>
std::string localeDir(const std::string& bioTree, Lang lang);

// Everything `src` carries in its own language, into the BIO tree's locale of
// that language, creating and registering the locale when it is new. This is
// what "add a language" runs, and what every import does for its source.
bool exportReleaseLocale(const AssetSource& src, const ReleaseInfo& info,
                         const std::string& bioTree, const std::string& ffmpeg,
                         const Progress& progress, std::string* error);

struct RoomTextSource {
    Lang lang = Lang::English;
    bool saturnPacked = false;   // LZ77-packed RDTs (a Saturn disc)
    bool pal = false;            // page timings count 50 Hz frames
    bool standIn = false;        // "standard" from a release that is not the original
};

// Every STAGE*/ROOM*.RDT of `src` into <locale>/stages/<mode>/.
void exportLocaleRooms(const AssetSource& src, const std::string& locale,
                       const std::string& mode, const RoomTextSource& how,
                       const Progress& progress, LocaleExportStats* stats);

// A mode's overlay carries its rooms in one language. For every other locale
// that has nothing for that mode, create its (empty) stages/<mode> folder: the
// game then takes the locale's standard text for the rooms both share, instead
// of showing the overlay's language.
void coverModeForOtherLocales(const std::string& bioTree, const std::string& mode,
                              Lang overlayLang, const Progress& progress);

// Add the language to <BIO>/locales/locales.json when it is not listed,
// creating the file when there is none.
bool registerLocale(const std::string& bioTree, Lang lang, const Progress& progress);

// The locale ids that have a folder in the tree.
std::vector<std::string> installedLocales(const std::string& bioTree);

// One line for the log: "N written, N kept, ...".
std::string describeStats(const LocaleExportStats& s);

}  // namespace re1
