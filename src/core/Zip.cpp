#include "core/Zip.h"

#include "core/Util.h"

#include <miniz.h>

#include <cstring>

namespace re1 {
namespace {

class Reader {
public:
    ~Reader() {
        if (m_open) mz_zip_reader_end(&m_zip);
    }
    bool open(const std::string& path, std::string* error) {
        std::memset(&m_zip, 0, sizeof(m_zip));
        m_open = mz_zip_reader_init_file(&m_zip, path.c_str(), 0) != 0;
        if (!m_open && error)
            *error = "cannot read " + path + ": " +
                     mz_zip_get_error_string(mz_zip_get_last_error(&m_zip));
        return m_open;
    }
    mz_zip_archive* get() { return &m_zip; }
    unsigned count() { return mz_zip_reader_get_num_files(&m_zip); }
    // The entry's name with '/' separators; "" for one that cannot be read.
    std::string name(unsigned i) {
        mz_zip_archive_file_stat st;
        if (!mz_zip_reader_file_stat(&m_zip, i, &st)) return std::string();
        std::string n = st.m_filename;
        for (char& c : n)
            if (c == '\\') c = '/';
        return n;
    }

private:
    mz_zip_archive m_zip;
    bool m_open = false;
};

// No absolute paths, drives or "..".
bool safeName(const std::string& n) {
    if (n.empty() || n[0] == '/' || n.find(':') != std::string::npos) return false;
    size_t i = 0;
    while (i <= n.size()) {
        size_t e = n.find('/', i);
        if (e == std::string::npos) e = n.size();
        if (n.compare(i, e - i, "..") == 0 && e - i == 2) return false;
        i = e + 1;
    }
    return true;
}

bool extractPrefix(Reader& z, const std::string& prefix, const std::string& dest,
                   const Progress& progress, std::string* error) {
    const unsigned n = z.count();
    for (unsigned i = 0; i < n; ++i) {
        const std::string name = z.name(i);
        if (name.size() <= prefix.size() || name.compare(0, prefix.size(), prefix) != 0 ||
            name.back() == '/')
            continue;
        if (progress.isCancelled()) {
            if (error) *error = "cancelled";
            return false;
        }
        if (i % 16 == 0) progress.phase((int)i, (int)n, "Unpacking");
        const std::string rel = name.substr(prefix.size());
        if (!safeName(rel)) {
            if (error) *error = "the archive holds an unsafe path: " + name;
            return false;
        }
        const std::string out = joinPath(dest, rel);
        const size_t slash = out.find_last_of('/');
        if (!makeDirs(out.substr(0, slash)) ||
            !mz_zip_reader_extract_to_file(z.get(), i, out.c_str(), 0)) {
            if (error)
                *error = "cannot unpack " + name + ": " +
                         mz_zip_get_error_string(mz_zip_get_last_error(z.get()));
            return false;
        }
    }
    return true;
}

}  // namespace

bool extractZip(const std::string& zip, const std::string& prefix, const std::string& dest,
                const Progress& progress, std::string* error) {
    Reader z;
    return z.open(zip, error) && extractPrefix(z, prefix, dest, progress, error);
}

bool inspectHdZip(const std::string& zip, HdZipLayout* out, std::string* error) {
    Reader z;
    if (!z.open(zip, error)) return false;
    *out = HdZipLayout();
    // The shallowest folder of each name; a hires inside bio1dc is not the
    // original game's.
    auto take = [](std::string* slot, const std::string& path) {
        if (slot->empty() || path.size() < slot->size()) *slot = path;
    };
    for (unsigned i = 0; i < z.count(); ++i) {
        const std::string name = z.name(i);
        const std::string low = toLower(name);
        size_t start = 0;
        for (size_t e = low.find('/'); e != std::string::npos; e = low.find('/', start)) {
            const std::string part = low.substr(start, e - start);
            const std::string path = name.substr(0, e + 1);
            start = e + 1;
            if (part == "bio1dc") {
                take(&out->bio1dc, path);
                break;
            }
            if (part == "hires") {
                take(&out->hires, path);
                break;
            }
            if (part == "movie") {
                take(&out->movie, path);
                break;
            }
        }
    }
    if (out->any()) return true;
    if (error) *error = "no hires, movie or bio1dc folder in " + baseName(zip);
    return false;
}

bool extractHdZip(const std::string& zip, const HdZipLayout& l, const std::string& dest,
                  const Progress& progress, std::string* error) {
    Reader z;
    if (!z.open(zip, error)) return false;
    const std::pair<std::string, const char*> parts[] = {
        {l.hires, "hires"}, {l.movie, "movie"}, {l.bio1dc, "bio1dc"}};
    for (const auto& p : parts)
        if (!p.first.empty() &&
            !extractPrefix(z, p.first, joinPath(dest, p.second), progress, error))
            return false;
    return true;
}

}  // namespace re1
