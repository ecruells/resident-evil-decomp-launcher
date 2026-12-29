#pragma once
// The Dual Shock Ver.'s room vibration, grafted into rooms that do not have it.
//
// That disc drives the pad from its event scripts with four commands (0x4F..
// 0x52) no other release has. Taking them out again gives the script as it was
// before, so the difference is known without the original disc. It is applied
// to the PC's script, which Capcom edited in its own ways, by a three-way merge
// one script instruction at a time; an addition whose surroundings the PC
// changed is left out.

#include "core/Types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

struct VibrationGraft {
    int applied = 0;   // edits taken over
    int dropped = 0;   // edits the PC's own changes left no place for
};

// `ds`: the room as the Dual Shock disc has it; `pc`: the same room, patched in
// place. True when it was changed. A room with no vibration returns false with
// `why` empty.
bool graftVibration(const std::vector<uint8_t>& ds, std::vector<uint8_t>* pc,
                    VibrationGraft* stats, std::string* why);

// The list of patched rooms, <tree>/VIBRATION.TXT: 0x4F and 0x50 are the PC
// release's costume commands, so the game has to know which rooms mean the
// other thing.
inline const char* vibrationListName() { return "VIBRATION.TXT"; }

}  // namespace re1
