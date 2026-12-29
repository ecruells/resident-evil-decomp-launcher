#include "core/Convert.h"

#include "core/BackgroundWebp.h"
#include "core/Process.h"
#include "core/Util.h"

#include <atomic>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <thread>

namespace fs = std::filesystem;

namespace re1 {
namespace {

constexpr int kW = 320, kH = 240;
constexpr size_t kRaw = (size_t)kW * kH * 2;
// 16 bpp TIM, image block at VRAM (0,0), 320x240: the header every one has.
const uint8_t kTimHeader[20] = {0x10, 0, 0, 0, 0x02, 0, 0, 0, 0x0C, 0x58,
                                0x02, 0, 0, 0, 0,    0, 0x40, 0x01, 0xF0, 0};

bool isScreen(const std::vector<uint8_t>& f) {
    return f.size() == kRaw ||
           (f.size() == kRaw + sizeof(kTimHeader) &&
            std::memcmp(f.data(), kTimHeader, sizeof(kTimHeader)) == 0);
}

}  // namespace

bool encodeWebpRgba(const std::string& ffmpeg, int w, int h, const std::vector<uint8_t>& rgba,
                    std::vector<uint8_t>* webp, std::string* why) {
    const std::string out = uniqueTempPath("picture.webp");
    const std::vector<std::string> args = {
        "-hide_banner", "-loglevel", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgba",
        "-s", std::to_string(w) + "x" + std::to_string(h), "-i", "-", "-c:v", "libwebp",
        "-pix_fmt", "bgra", "-lossless", "1", "-compression_level", "4", "-frames:v", "1",
        "-f", "webp", out};
    ChildProcess p;
    std::string err;
    if (!p.start(ffmpeg, args, false, &err)) {
        *why = "cannot run ffmpeg (" + err + ")";
        return false;
    }
    p.writeStdin(rgba.data(), rgba.size());
    p.closeStdin();
    int code = -1;
    p.wait(&code);
    const bool ok = code == 0 && readFile(out, webp);
    std::error_code ec;
    fs::remove(out, ec);
    if (!ok) *why = "ffmpeg could not encode WebP (it needs libwebp): " + p.stderrText();
    return ok;
}

bool screenToWebp(const std::vector<uint8_t>& file, const std::string& ffmpeg,
                  std::vector<uint8_t>* webp, std::string* why) {
    if (!isScreen(file)) {
        *why = "not a 320x240 16-bit picture";
        return false;
    }
    const size_t head = file.size() - kRaw;
    std::vector<uint8_t> rgba((size_t)kW * kH * 4);
    for (size_t i = 0; i < (size_t)kW * kH; ++i) {
        const uint16_t c = readU16(file.data(), file.size(), head + i * 2);
        for (int k = 0; k < 3; ++k) rgba[i * 4 + k] = (uint8_t)(((c >> (5 * k)) & 31) * 255 / 31);
        rgba[i * 4 + 3] = (c & 0x8000) ? 254 : 255;
    }
    if (!encodeWebpRgba(ffmpeg, kW, kH, rgba, webp, why)) return false;
    std::vector<uint8_t> back;
    if (!screenFromWebp(*webp, head != 0, &back) || back != file) {
        *why = "the WebP does not give the original back";
        return false;
    }
    return true;
}

bool screenFromWebp(const std::vector<uint8_t>& webp, bool tim, std::vector<uint8_t>* out) {
    std::vector<uint8_t> rgba;
    int w = 0, h = 0;
    if (!decodeWebp(webp, &rgba, &w, &h) || w != kW || h != kH) return false;
    out->clear();
    if (tim) out->assign(kTimHeader, kTimHeader + sizeof(kTimHeader));
    for (size_t i = 0; i < (size_t)kW * kH; ++i) {
        const uint8_t* p = &rgba[i * 4];
        unsigned c = p[3] == 254 ? 0x8000u : 0u;
        for (int k = 0; k < 3; ++k) c |= ((p[k] * 31u + 127u) / 255u) << (5 * k);
        out->push_back((uint8_t)c);
        out->push_back((uint8_t)(c >> 8));
    }
    return true;
}

bool convertScreens(const std::string& tree, const std::string& ffmpeg,
                    const Progress& progress, std::string* error) {
    std::string dir;
    for (const auto& e : listDirectory(tree))
        if (toLower(e) == "data") dir = joinPath(tree, e);
    if (dir.empty()) return true;
    int done = 0;
    for (const auto& f : listDirectory(dir)) {
        const std::string ext = extensionOf(f);
        if (ext != ".tim" && ext != ".pix") continue;
        const std::string path = joinPath(dir, f);
        std::error_code ec;
        const auto size = fs::file_size(path, ec);
        if (size != kRaw && size != kRaw + sizeof(kTimHeader)) continue;
        if (progress.isCancelled()) {
            if (error) *error = "cancelled";
            return false;
        }
        std::vector<uint8_t> file, webp;
        std::string why;
        if (!readFile(path, &file) || !isScreen(file)) continue;
        if (!screenToWebp(file, ffmpeg, &webp, &why)) {
            if (why.find("ffmpeg") != std::string::npos) {
                if (error) *error = why;
                return false;
            }
            progress.info("  " + f + ": " + why + " - kept");
            continue;
        }
        const std::string out = path.substr(0, path.size() - ext.size()) + ".webp";
        if (!writeFile(out, webp)) {
            if (error) *error = "cannot write " + out;
            return false;
        }
        fs::remove(path, ec);
        ++done;
    }
    if (done) progress.info("full-screen pictures: " + std::to_string(done) + " -> WebP in " + dir);
    return true;
}

bool convertSounds(const std::string& tree, const ImportFormats& formats,
                   const Progress& progress, std::string* error) {
    if (!formats.ogg) return true;
    std::vector<std::string> wavs;
    for (const auto& e : listDirectory(tree)) {
        const std::string low = toLower(e);
        if (low != "sound" && low != "voice") continue;
        const std::string dir = joinPath(tree, e);
        for (const auto& f : listDirectory(dir))
            if (extensionOf(f) == ".wav") wavs.push_back(joinPath(dir, f));
    }
    if (wavs.empty()) return true;
    progress.info("sounds: " + std::to_string(wavs.size()) + " .wav -> Ogg Vorbis");

    std::atomic<size_t> next{0};
    std::atomic<bool> stop{false};
    std::mutex mutex;
    std::string failure;
    size_t finished = 0;
    auto work = [&]() {
        for (;;) {
            const size_t i = next++;
            if (i >= wavs.size() || stop) return;
            const std::string& in = wavs[i];
            const std::string out = in.substr(0, in.size() - 4) + ".ogg";
            const std::string part = out + ".part";
            int code = -1;
            std::string so, se, err;
            const bool ran = ChildProcess::run(
                formats.ffmpeg,
                {"-hide_banner", "-loglevel", "error", "-y", "-i", in, "-map", "0:a:0", "-c:a",
                 "libvorbis", "-q:a", std::to_string(formats.oggQuality), "-f", "ogg", part},
                false, &code, &so, &se, &err);
            std::error_code ec;
            const bool ok = ran && code == 0;
            if (ok) {
                fs::rename(part, out, ec);
                if (!ec) fs::remove(in, ec);
            } else {
                fs::remove(part, ec);
            }
            std::lock_guard<std::mutex> lock(mutex);
            if (!ok) {
                // An empty placeholder is no reason to stop; no encoder is.
                if (!ran || se.find("Unknown encoder") != std::string::npos) {
                    failure = ran ? "ffmpeg has no Vorbis encoder" : "cannot run ffmpeg: " + err;
                    stop = true;
                } else {
                    progress.info("  " + baseName(in) + ": kept as .wav (" + se + ")");
                }
            }
            if (++finished % 20 == 0)
                progress.phase((int)finished, (int)wavs.size(), "Converting sounds");
            if (progress.isCancelled()) stop = true;
        }
    };
    const unsigned hw = std::thread::hardware_concurrency();
    std::vector<std::thread> pool;
    for (unsigned k = 0; k < std::max(1u, std::min(hw ? hw : 4u, 8u)); ++k) pool.emplace_back(work);
    for (auto& t : pool) t.join();
    if (stop) {
        if (error) *error = failure.empty() ? "cancelled" : failure;
        return false;
    }
    return true;
}

}  // namespace re1
