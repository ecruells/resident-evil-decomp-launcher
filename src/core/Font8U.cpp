#include "core/Font8U.h"

namespace re1 {
namespace {
#include "core/Font8UGlyphs.inc"
}  // namespace

std::vector<uint8_t> buildFont8UWebp() {
    return std::vector<uint8_t>(kFont8UWebp, kFont8UWebp + sizeof(kFont8UWebp));
}

std::vector<uint8_t> buildFont8UJson() {
    return std::vector<uint8_t>(kFont8UJson, kFont8UJson + sizeof(kFont8UJson));
}

}  // namespace re1
