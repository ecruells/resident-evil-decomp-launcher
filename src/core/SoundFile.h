#pragma once
// Reads one sound effect of an installed asset tree back, for the launcher to play.

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

// `name` (no extension, any case) from `tree`/Sound as a WAV file in memory. As
// in the game, an .ogg is taken before a .wav. False when it is not there or
// cannot be read.
bool loadSoundEffect(const std::string& tree, const std::string& name, std::vector<uint8_t>* wav);

}  // namespace re1
