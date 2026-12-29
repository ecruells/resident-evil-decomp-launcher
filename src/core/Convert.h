#pragma once
// Format passes over a finished tree, for the general setup's choices.

#include "core/Formats.h"
#include "core/Types.h"

#include <cstdint>
#include <string>
#include <vector>

namespace re1 {

// The full-screen pictures of `tree`/Data - 320x240 in 16-bit colour: the title,
// the menus' and the ending's backdrops - as lossless WebP. The original's bit 15
// goes into the alpha channel (255 / 254), so the game gets back the file it
// would have read; each one is decoded and compared before the original is
// removed. Pictures with a palette stay as they are: the game recolours them by
// switching palettes, which a plain picture cannot express.
bool convertScreens(const std::string& tree, const std::string& ffmpeg,
                    const Progress& progress, std::string* error);

// The bytes convertScreens' WebP stands for (`tim` = with the TIM header).
bool screenFromWebp(const std::vector<uint8_t>& webp, bool tim, std::vector<uint8_t>* out);

// The same for one picture still in memory.
bool screenToWebp(const std::vector<uint8_t>& file, const std::string& ffmpeg,
                  std::vector<uint8_t>* webp, std::string* why);

// RGBA -> lossless WebP (the colour of fully transparent pixels may change).
bool encodeWebpRgba(const std::string& ffmpeg, int w, int h, const std::vector<uint8_t>& rgba,
                    std::vector<uint8_t>* webp, std::string* why);

// Every .wav in `tree`/Sound and Voice as Ogg Vorbis; the .wav goes once its
// .ogg is written.
bool convertSounds(const std::string& tree, const ImportFormats& formats,
                   const Progress& progress, std::string* error);

}  // namespace re1
