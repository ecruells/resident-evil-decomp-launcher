#pragma once
// Editing a room file (.RDT) in place: replacing one block and moving every
// offset behind it.

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

// Header pointer slots, RDT +0x48 + 4*n.
enum RdtSlot : int { kRdtEvents = 8, kRdtSlotCount = 19 };

// Adds `grow` to every offset in the file that is >= `from`: the header's
// slots, the cameras' mask pointers, the object / item model pairs and the two
// effect tables read backwards from their header slots. The data itself is not
// moved.
void shiftRdtOffsets(std::vector<uint8_t>* rdt, uint32_t from, int32_t grow);

// The block a header slot points at, up to the next block the header knows.
bool rdtBlock(const std::vector<uint8_t>& rdt, int slot, size_t* begin, size_t* end);

// Puts `block` in the place of a slot's block. It is padded to 4 bytes.
bool replaceRdtBlock(std::vector<uint8_t>* rdt, int slot, std::vector<uint8_t> block,
                     std::string* why);

}  // namespace re1
