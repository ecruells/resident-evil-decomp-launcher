#pragma once
// The files of a release, wherever they are: a folder (an install, an
// extracted disc, a tree this tool built) or a disc image. Lookups ignore
// case; a disc's wrapper folder (/PSX, /PSXUSA, /USA) is found by itself.

#include "core/DiscImage.h"

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

// True for a path DiscImage reads: .bin .cue .iso .img .chd
bool isDiscImagePath(const std::string& path);

class AssetSource {
public:
    // A folder or a disc image picked by the user.
    bool open(const std::string& path, std::string* error);
    // A folder used exactly as given (an overlay, a built tree).
    void openTree(const std::string& root);

    bool isImage() const { return m_isImage; }
    const DiscImage& image() const { return m_image; }
    // The folder holding the asset folders (folder sources).
    const std::string& root() const { return m_root; }

    // The folders beside the asset folders ("Data", "STAGE1", ...).
    std::vector<std::string> folders() const;
    // File names in `folder`, sorted; empty when there is no such folder.
    std::vector<std::string> list(const std::string& folder) const;
    bool has(const std::string& folder, const std::string& name) const;
    bool read(const std::string& folder, const std::string& name,
              std::vector<uint8_t>* out) const;

private:
    std::string folderPath(const std::string& folder) const;

    bool m_isImage = false;
    std::string m_root;     // folder source: the folder; image: "/PSX" or ""
    DiscImage m_image;
};

}  // namespace re1
