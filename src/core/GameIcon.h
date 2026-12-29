#pragma once
// The icon of the game's window, taken from the releases themselves: the GOG
// version's own .ico, the icon inside the PC executable, or the one a
// PlayStation disc puts on its memory card saves. The chosen one is written to
// <target>/icon.ico, which the game loads at start (platform/win32/main.cpp and
// platform/linux/main.cpp there).

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

struct IconImage {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;   // top row first
};

struct GameIcon {
    // In the order they are preferred.
    enum Kind { IcoFile, Executable, MemoryCard };
    Kind kind = IcoFile;
    std::string from;                // the file it came out of
    std::vector<IconImage> images;   // one per size, never empty

    const IconImage& largest() const;
};

// Every icon of a release (folder or disc image), the preferred kind first and
// without duplicates. Empty when it has none.
std::vector<GameIcon> findGameIcons(const std::string& source);

// An .ico file's images; empty when it is not one that can be read.
std::vector<IconImage> decodeIco(const std::vector<uint8_t>& file);

// The first icon of a Windows executable, as decodeIco.
std::vector<IconImage> decodeExecutableIcon(const std::vector<uint8_t>& exe);

// The first frame of the icon in a memory card save header ("SC").
bool decodeSaveIcon(const std::vector<uint8_t>& save, IconImage* out);

// An .ico of uncompressed 32-bit images, the only kind the game's Linux build
// reads. A picture that only exists small also gets enlarged copies with hard
// pixels, so that the desktop does not blur it.
std::vector<uint8_t> encodeIco(const std::vector<IconImage>& images);

}  // namespace re1
