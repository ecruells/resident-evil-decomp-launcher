#pragma once
// The text a release keeps in its executable instead of its files:
// the global messages, the item names and descriptions, and the timing of the
// prologue's subtitles. The game has the English and Japanese versions built in;
// the French one exists only on the PS1 discs, the German one on those and in
// the German PC release.

#include "core/AssetSource.h"

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

// Raw strings, in the PC tables' order; an entry the PS1 has no counterpart
// for is empty.
struct Ps1TextTables {
    std::vector<std::vector<uint8_t>> messages;       // 64
    std::vector<std::vector<uint8_t>> names;          // 128
    std::vector<std::vector<uint8_t>> unknownNames;   // 16
    std::vector<std::vector<uint8_t>> descriptions;   // 79
    // The same in the PS1's own order, which the Director's Cut mode uses.
    std::vector<std::vector<uint8_t>> dcNames;        // 126
    std::vector<std::vector<uint8_t>> dcDescriptions; // 77
};

// The disc's boot executable (SLES_002.27, ...). False when there is none.
bool readPs1BootExe(const AssetSource& src, std::vector<uint8_t>* exe);

// The tables, found by their shape: they are the only runs of exactly 77, 62
// and 126 string pointers, in that order. False when the executable does not
// have them (the Japanese ones are laid out differently, and need none of
// this).
bool findPs1Text(const std::vector<uint8_t>& exe, Ps1TextTables* out);

// The same out of a PC release: its RESIDENT*.EXE, beside the asset folders or
// at the disc's root, and the tables in it (128 names, 63 messages, 79
// descriptions; the Director's Cut ones stay empty).
bool readPcExe(const AssetSource& src, std::vector<uint8_t>* exe);
bool findPcText(const std::vector<uint8_t>& exe, Ps1TextTables* out);

struct SubtitleCue {
    int start, duration;   // movie frames, 15 a second
    int line, lines;       // in the JIMAKU picture
    int x, y;
};
// One list per subtitle track, in the game's order (JIMAKU00, 02, 01).
using SubtitleTracks = std::vector<std::vector<SubtitleCue>>;

bool findPs1Subtitles(const std::vector<uint8_t>& exe, SubtitleTracks* out);

// The prologue comes in two cuts. The one most discs and the PC USA release
// have is 3158 frames; the Japanese discs and the French and German Director's
// Cut have the uncut one, about 3400. A disc's cues fit its own movie, so the
// other cut's are derived: the censored cut drops 270 frames after the title.
constexpr int kPrologueCutFrames = 3158;
constexpr int kPrologueUncutFrames = 3418;
constexpr int kPrologueUncutJapaneseFrames = 3400;

// data/jimaku.json for tracks that fit a prologue of `movieFrames`.
std::string subtitleCuesJson(const SubtitleTracks& tracks, int movieFrames);

}  // namespace re1
