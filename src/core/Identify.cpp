#include "core/Identify.h"

#include "core/SaturnLz77.h"
#include "core/Util.h"

#include <cstring>

namespace re1 {
namespace {

// "SLUS_005.51" -> "SLUS-00551"; "" when `name` is not a PS1 boot file.
std::string serialOf(const std::string& name) {
    const std::string n = toUpper(name);
    if (n.size() != 11 || n[4] != '_' || n[8] != '.' || n[0] != 'S') return std::string();
    return n.substr(0, 4) + "-" + n.substr(5, 3) + n.substr(9, 2);
}

struct SerialRow {
    const char* serial;
    Edition edition;
    const char* region;
};
// The official releases. Anything else is told apart by its files.
const SerialRow kSerials[] = {
    {"SLUS-00170", Edition::Original, "USA"},
    {"SLUS-00551", Edition::DirectorsCut, "USA"},
    {"SLUS-00747", Edition::DualShock, "USA"},
    {"SLES-00200", Edition::Original, "Europe"},
    {"SLES-00227", Edition::Original, "France"},
    {"SLES-00228", Edition::Original, "Germany"},
    {"SLES-00969", Edition::DirectorsCut, "Europe"},
    {"SLES-00970", Edition::DirectorsCut, "France"},
    {"SLES-00971", Edition::DirectorsCut, "Germany"},
    {"SLED-00355", Edition::Demo, "Germany"},
    {"SLPS-00222", Edition::Original, "Japan"},
    {"SLPS-00998", Edition::DirectorsCut, "Japan"},
    {"SLPS-01512", Edition::DualShock, "Japan"},
    {"SLPS-01513", Edition::BonusDisc, "Japan"},
};

// The language of the source's room text, from the first rooms of stage 1.
Lang roomLanguage(const AssetSource& src, bool saturn) {
    LanguageVote vote;
    for (const auto& f : src.list("STAGE1")) {
        const std::string low = toLower(f);
        if (low.rfind("room", 0) != 0 || extensionOf(low) != ".rdt") continue;
        std::vector<uint8_t> d;
        if (!src.read("STAGE1", f, &d)) continue;
        if (saturn) {
            std::vector<uint8_t> plain;
            if (!saturnLz77Decode(d.data(), d.size(), &plain, nullptr, nullptr)) continue;
            d.swap(plain);
        }
        const size_t n = d.size();
        if (n < 0x94) continue;
        const uint32_t base = readU32(d.data(), n, 0x74);
        if (base == 0 || (size_t)base + 2 > n) continue;
        const unsigned count = readU16(d.data(), n, base) / 2u;
        if (count == 0 || count > 64) continue;
        for (unsigned k = 0; k < count; ++k) {
            const size_t at = base + (size_t)readU16(d.data(), n, base + k * 2);
            if (at < n) vote.add(d.data() + at, std::min<size_t>(n - at, 400));
        }
        if (vote.glyphs() > 1500) break;
    }
    return vote.result();
}

}  // namespace

bool identifyRelease(const AssetSource& src, ReleaseInfo* info) {
    *info = ReleaseInfo();
    info->isImage = src.isImage();
    std::string serial;
    if (src.isImage()) {
        info->rawAudio = src.image().isRaw();
        for (const auto& e : src.image().entries()) {
            if (e.directory) continue;
            const std::string s = serialOf(baseName(e.path));
            if (!s.empty()) serial = s;
        }
    }

    // The PS1's Director's Cut has the same enemy and stage 8 names; only the
    // Saturn has its program modules.
    const bool saturn = serial.empty() && src.isImage() &&
                        src.image().find("GAME5.PRG") != nullptr &&
                        src.has("STAGE8", "ROOM8010.RDT");
    // The PC release alone keeps loose sound files and packed backgrounds.
    bool pcBackgrounds = false;
    for (const auto& f : src.list("STAGE1"))
        if (extensionOf(f) == ".pak" || extensionOf(f) == ".webp") {
            pcBackgrounds = true;
            break;
        }
    bool ps1Backgrounds = false;
    if (!saturn && !pcBackgrounds)
        for (const auto& f : src.list("STAGE1"))
            if (extensionOf(f) == ".bss") {
                ps1Backgrounds = true;
                break;
            }

    if (saturn) {
        info->platform = Platform::Saturn;
    } else if (pcBackgrounds) {
        info->platform = Platform::Pc;
    } else if (!serial.empty() || ps1Backgrounds) {
        info->platform = Platform::Ps1;
    } else {
        return true;
    }

    info->serial = serial;
    info->lang = roomLanguage(src, saturn);
    if (info->platform == Platform::Ps1) {
        bool listed = false;
        for (const auto& r : kSerials) {
            if (serial == r.serial) {
                info->edition = r.edition;
                info->region = r.region;
                listed = true;
            }
        }
        if (!listed) {
            if (src.has("DATA", "GWARNIN1.TIM")) info->edition = Edition::DualShock;
            else if (!src.list("STAGE8").empty()) info->edition = Edition::DirectorsCut;
            else if (!ps1Backgrounds) {
                // A PS1 disc that is not this game.
                info->platform = Platform::Unknown;
                return true;
            }
        }
        if (info->edition == Edition::BonusDisc) info->lang = Lang::Japanese;
        if (info->edition == Edition::Demo) info->lang = Lang::German;
        info->pal = serial.compare(0, 3, "SLE") == 0;
        info->hasSubtitles = src.has("DATA", "JIMAKU00.RGB");
    } else if (saturn) {
        // The USA and European discs differ by a copyright line, spelled out
        // only on the USA one (BIO_CPY.TXT: 89 bytes against 52).
        const DiscEntry* cpy = src.isImage() ? src.image().find("BIO_CPY.TXT") : nullptr;
        info->region = info->lang == Lang::Japanese ? "Japan"
                       : cpy != nullptr && cpy->size < 60 ? "Europe" : "USA";
    }
    if (info->platform == Platform::Pc && info->lang == Lang::English && src.isImage()) {
        // The Russian PC release localised its installer (InstallShield language
        // 0x0019) and nothing else: its text, font, documents and voices are
        // the English ones, byte for byte.
        std::vector<uint8_t> ini;
        const DiscEntry* e = src.image().find("SETUP.INI");
        if (e != nullptr && src.image().readFile(*e, &ini) &&
            std::string(ini.begin(), ini.end()).find("Default=0x0019") != std::string::npos) {
            info->region = "Russia";
            info->note = "Only this release's installer is in Russian: the game on the disc is the "
                         "English one, so there is no Russian text to add.";
        }
    }
    if (info->region.empty()) {
        info->region = info->lang == Lang::Japanese ? "Japan"
                       : info->lang == Lang::German ? "Germany"
                       : info->lang == Lang::French ? "France" : "";
    }

    std::string t = info->region == "Japan" ? "Biohazard" : "Resident Evil";
    switch (info->edition) {
    case Edition::DirectorsCut: t += ": Director's Cut"; break;
    case Edition::DualShock: t += ": Director's Cut - Dual Shock Ver."; break;
    case Edition::BonusDisc: t += ": Dual Shock Ver. Complete Disc"; break;
    case Edition::Demo: t += " (demo)"; break;
    default: break;
    }
    const char* machine = saturn ? "Saturn" : info->platform == Platform::Pc ? "PC" : "PlayStation";
    info->title = t + " - " + machine +
                  (info->region.empty() ? std::string() : " (" + info->region + ")");
    return true;
}

bool identifyRelease(const std::string& path, ReleaseInfo* info, std::string* error) {
    AssetSource src;
    // The Japanese bonus disc and foreign discs have no asset folders; an
    // image still opens, a folder does not.
    if (!src.open(path, error)) return false;
    return identifyRelease(src, info);
}

}  // namespace re1
