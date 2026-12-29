#pragma once
// The two format choices of the general setup, which every importer follows.

#include "core/AudioWriter.h"
#include "core/BackgroundWebp.h"

#include <string>

namespace re1 {

struct ImportFormats {
    // Pictures as lossless WebP where the game can read one in the original's
    // place; the originals otherwise.
    bool webp = true;
    // Sounds as Ogg Vorbis; WAV otherwise.
    bool ogg = true;
    int oggQuality = 6;
    std::string ffmpeg = "ffmpeg";

    AudioFormat audio() const { return ogg ? AudioFormat::Ogg : AudioFormat::Wav; }
    BackgroundFormatOptions backgrounds() const {
        BackgroundFormatOptions o;
        o.format = webp ? BackgroundFormat::WebpLossless : BackgroundFormat::Pak;
        o.ffmpegPath = ffmpeg;
        return o;
    }
};

}  // namespace re1
