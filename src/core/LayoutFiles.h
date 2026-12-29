#pragma once
// What the game loads for one text layout and not for the other. A base tree
// made from a single release has only its own layout's:
//
//   western   Data/FONTUS.TIM, Item_m2/FILEM_<x>0.PIX (documents as pages)
//   Japanese  Data/FONT.TIM, Item_m2/FILEI<nn>.TIM (backdrops), TEXTM_<x><n>.TIM
//
// A PC release has the files as they are. A PlayStation disc of the layout has
// the same material in its own containers, and the files are rebuilt from it.
// A Saturn disc has it in neither form.

#include "core/AssetSource.h"
#include "core/Identify.h"
#include "core/Types.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace re1 {

// The documents of a western PS1 disc, 0xC040 bytes each, by the names the
// original release gives them ("FILEM_N0.PIX"). The Director's Cut has the same
// 46 files one after another in FILEM.PIX, each padded to 25 sectors.
std::vector<std::pair<std::string, std::vector<uint8_t>>> westernPs1Documents(
    const AssetSource& src);

// Whether the tree can show text of this layout.
bool hasLayoutFiles(const std::string& bio, bool japanese);

// Adds the files of the source's layout that the tree lacks. False only when
// writing fails; whether the layout is complete afterwards is hasLayoutFiles'.
bool addLayoutFiles(const AssetSource& src, const ReleaseInfo& info, const std::string& bio,
                    const Progress& progress, std::string* error);

}  // namespace re1
