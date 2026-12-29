#include "core/RdtPatch.h"

#include "core/Util.h"

namespace re1 {
namespace {

void setU32(std::vector<uint8_t>* d, size_t off, uint32_t v) {
    for (int i = 0; i < 4; ++i) (*d)[off + i] = (uint8_t)(v >> (8 * i));
}

}  // namespace

void shiftRdtOffsets(std::vector<uint8_t>* rdt, uint32_t from, int32_t grow) {
    std::vector<uint8_t>& d = *rdt;
    const size_t n = d.size();
    auto at = [&](size_t p) { return readU32(d.data(), n, p); };
    auto fix = [&](size_t p) {
        const uint32_t v = at(p);
        // Past the end is no offset: the effect tables mark an empty slot -1.
        if (p + 4 <= n && v != 0 && v >= from && v <= n) setU32(&d, p, v + (uint32_t)grow);
    };
    uint32_t hdr[kRdtSlotCount];
    for (int i = 0; i < kRdtSlotCount; ++i) hdr[i] = at(0x48 + 4 * i);

    for (int c = 0; c < d[1]; ++c)
        for (int k = 0; k < 2; ++k) fix(0x94 + c * 0x2C + 4 * k);
    // object_models / item_models: {TMD, TIM} pairs, 0 = empty.
    for (int t = 2; t <= 3; ++t)
        for (int i = 0; i < d[t]; ++i)
            for (int k = 0; k < 2; ++k) fix(hdr[t] + 8 * i + 4 * k);
    // Effect sprites: offsets read backwards from +0x80 (one per index byte
    // until 0xFF) and from +0x84 (eight).
    constexpr int kEffIndex = 13, kEffData = 14, kEffSprite = 15;
    if (hdr[kEffData] >= 4 * 8)
        for (int i = 0; i < 8 && hdr[kEffIndex] + i < n && d[hdr[kEffIndex] + i] != 0xFF; ++i)
            fix(hdr[kEffData] - 4 * i);
    if (hdr[kEffSprite] >= 4 * 8)
        for (int i = 0; i < 8; ++i) fix(hdr[kEffSprite] - 4 * i);
    for (int i = 0; i < kRdtSlotCount; ++i) fix(0x48 + 4 * i);
}

bool rdtBlock(const std::vector<uint8_t>& d, int slot, size_t* begin, size_t* end) {
    if (d.size() < 0x94) return false;
    *begin = readU32(d.data(), d.size(), 0x48 + 4 * slot);
    if (*begin < 0x94 || *begin >= d.size()) return false;
    *end = d.size();
    for (int i = 0; i < kRdtSlotCount; ++i) {
        const size_t v = readU32(d.data(), d.size(), 0x48 + 4 * i);
        if (v > *begin && v < *end) *end = v;
    }
    return true;
}

bool replaceRdtBlock(std::vector<uint8_t>* rdt, int slot, std::vector<uint8_t> block,
                     std::string* why) {
    size_t begin = 0, end = 0;
    if (!rdtBlock(*rdt, slot, &begin, &end) || begin % 4 || end % 4) {
        *why = "the room's block layout is not the expected one";
        return false;
    }
    while (block.size() % 4) block.push_back(0);
    const int32_t grow = (int32_t)block.size() - (int32_t)(end - begin);
    shiftRdtOffsets(rdt, (uint32_t)end, grow);
    rdt->erase(rdt->begin() + begin, rdt->begin() + end);
    rdt->insert(rdt->begin() + begin, block.begin(), block.end());
    return true;
}

}  // namespace re1
