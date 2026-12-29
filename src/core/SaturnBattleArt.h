#pragma once
// The pictures of the Battle Game's results screens, out of the Saturn disc's
// BATTLE.BIN and WAPON3.BIN: the pages the game used to assemble from those
// files at run time (its src/game/saturn/SaturnBattle.cpp has the layout).

#include "core/SaturnRegion.h"

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

struct SaturnArtPicture {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};

struct SaturnBattleArt {
    // 256x144: both fonts, and below them (y 80) the Japanese yes/no prompts -
    // blank from a western disc, which has none.
    SaturnArtPicture fonts;
    SaturnArtPicture labels;     // 256x64: the seven weapon labels
    SaturnArtPicture backdrop;   // 320x240
};

// `wapon3` is only on the western discs; the Japanese labels are in BATTLE.BIN.
bool buildSaturnBattleArt(const std::vector<uint8_t>& battle, const std::vector<uint8_t>& wapon3,
                          SaturnRegion region, SaturnBattleArt* out, std::string* why);

}  // namespace re1
