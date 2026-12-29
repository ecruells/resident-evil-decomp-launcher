#include "core/AssetSource.h"

#include "core/Assets.h"
#include "core/Util.h"

#include <algorithm>

namespace re1 {
namespace {

std::string normalized(const std::string& isoPath) {
    return !isoPath.empty() && isoPath[0] == '/' ? isoPath : "/" + isoPath;
}

// `path` relative to the directory `dir` when it is directly inside it.
bool directChild(const std::string& path, const std::string& dir, std::string* name) {
    const std::string p = normalized(path);
    if (p.size() <= dir.size() + 1 || p[dir.size()] != '/') return false;
    if (toLower(p.substr(0, dir.size())) != toLower(dir)) return false;
    *name = p.substr(dir.size() + 1);
    return name->find('/') == std::string::npos;
}

}  // namespace

bool isDiscImagePath(const std::string& path) {
    const std::string e = extensionOf(path);
    return e == ".bin" || e == ".cue" || e == ".iso" || e == ".img" || e == ".chd";
}

bool AssetSource::open(const std::string& path, std::string* error) {
    if (isDirectory(path)) {
        m_isImage = false;
        return findAssetRootInDir(path, &m_root, error);
    }
    m_isImage = true;
    if (!m_image.open(path, error)) return false;
    std::string prefix;
    if (findAssetPrefixInImage(m_image, &prefix, nullptr) && !prefix.empty())
        m_root = normalized(prefix);
    else
        m_root.clear();
    return true;
}

void AssetSource::openTree(const std::string& root) {
    m_isImage = false;
    m_root = root;
}

std::vector<std::string> AssetSource::folders() const {
    std::vector<std::string> out;
    if (!m_isImage) {
        for (const auto& e : listDirectory(m_root))
            if (isDirectory(joinPath(m_root, e))) out.push_back(e);
    } else {
        std::string name;
        for (const auto& e : m_image.entries())
            if (e.directory && directChild(e.path, m_root, &name)) out.push_back(name);
    }
    std::sort(out.begin(), out.end());
    return out;
}

std::string AssetSource::folderPath(const std::string& folder) const {
    for (const auto& f : folders())
        if (toLower(f) == toLower(folder))
            return m_isImage ? m_root + "/" + f : joinPath(m_root, f);
    return std::string();
}

std::vector<std::string> AssetSource::list(const std::string& folder) const {
    std::vector<std::string> out;
    const std::string dir = folderPath(folder);
    if (dir.empty()) return out;
    if (!m_isImage) {
        for (const auto& e : listDirectory(dir))
            if (isRegularFile(joinPath(dir, e))) out.push_back(e);
    } else {
        std::string name;
        for (const auto& e : m_image.entries())
            if (!e.directory && directChild(e.path, dir, &name)) out.push_back(name);
    }
    std::sort(out.begin(), out.end());
    return out;
}

bool AssetSource::has(const std::string& folder, const std::string& name) const {
    for (const auto& f : list(folder))
        if (toLower(f) == toLower(name)) return true;
    return false;
}

bool AssetSource::read(const std::string& folder, const std::string& name,
                       std::vector<uint8_t>* out) const {
    const std::string dir = folderPath(folder);
    if (dir.empty()) return false;
    if (m_isImage) {
        const DiscEntry* e = m_image.find(dir + "/" + name);
        return e != nullptr && !e->directory && m_image.readFile(*e, out);
    }
    for (const auto& f : listDirectory(dir))
        if (toLower(f) == toLower(name)) return readFile(joinPath(dir, f), out);
    return false;
}

}  // namespace re1
