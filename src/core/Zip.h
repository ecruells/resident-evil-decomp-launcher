#pragma once
// Reading .zip archives: the game's Windows release and HD packs.

#include "core/Types.h"

#include <string>
#include <vector>

namespace re1 {

// Extracts entries under `prefix` ("" = all) into `dest`, without the prefix.
// Names that would leave `dest` are refused.
bool extractZip(const std::string& zip, const std::string& prefix, const std::string& dest,
                const Progress& progress, std::string* error);

// Where an HD pack's folders sit inside its archive ("" = not in it), each
// ending in '/'. Any nesting above them is fine.
struct HdZipLayout {
    std::string hires, movie, bio1dc;
    bool any() const { return !hires.empty() || !movie.empty() || !bio1dc.empty(); }
};
bool inspectHdZip(const std::string& zip, HdZipLayout* out, std::string* error);
// The three folders into `dest`/hires, movie and bio1dc.
bool extractHdZip(const std::string& zip, const HdZipLayout& layout, const std::string& dest,
                  const Progress& progress, std::string* error);

}  // namespace re1
