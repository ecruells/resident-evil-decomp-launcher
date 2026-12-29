#include "core/SoundFile.h"

#include "core/AudioWriter.h"
#include "core/Util.h"

#include <cstdlib>
#include <cstring>

#ifdef _MSC_VER
#pragma warning(push, 0)
#pragma warning(disable : 4244 4245 4456 4457 4701 4703)
#else
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#endif
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#include "third_party/stb_vorbis.c"
#ifdef _MSC_VER
#pragma warning(pop)
#else
#pragma GCC diagnostic pop
#endif

namespace re1 {

bool loadSoundEffect(const std::string& tree, const std::string& name, std::vector<uint8_t>* wav) {
    std::string ogg, pcm;
    for (const auto& e : listDirectory(tree)) {
        if (toLower(e) != "sound") continue;
        const std::string dir = joinPath(tree, e);
        for (const auto& f : listDirectory(dir)) {
            const std::string low = toLower(f), want = toLower(name);
            if (low == want + ".ogg") ogg = joinPath(dir, f);
            if (low == want + ".wav") pcm = joinPath(dir, f);
        }
    }
    std::vector<uint8_t> file;
    if (ogg.empty()) {
        if (pcm.empty() || !readFile(pcm, &file) || file.size() < 44 ||
            std::memcmp(file.data(), "RIFF", 4) != 0)
            return false;
        *wav = std::move(file);
        return true;
    }
    if (!readFile(ogg, &file)) return false;
    Clip c;
    short* samples = nullptr;
    const int frames = stb_vorbis_decode_memory(file.data(), (int)file.size(), &c.channels, &c.rate,
                                                &samples);
    if (frames > 0) c.pcm.assign(samples, samples + (size_t)frames * c.channels);
    std::free(samples);
    if (frames <= 0) return false;
    *wav = buildWav(c);
    return true;
}

}  // namespace re1
