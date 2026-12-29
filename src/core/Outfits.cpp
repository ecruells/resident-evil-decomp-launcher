#include "core/Outfits.h"

#include "core/Import.h"
#include "core/PlayerModel.h"
#include "core/SaturnEmd.h"
#include "core/Tim.h"
#include "core/Util.h"

#include <cstdio>
#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace re1 {
namespace {

const char* const kCharacters[kOutfitCharacters] = {"chris", "jill", "rebecca"};

// Where a release's models are once it is installed. `unlock` is the bonus the
// game asks for first (its Bonus.h); `hd` the name their HD skin already has.
// `old` is the copy earlier launchers put in the base tree, moved from there.
struct ReleaseOutfit {
    OutfitRelease release;
    int character;
    const char* id;
    const char* name;
    const char* shortName;
    int order;
    const char* unlock;
    const char* tree;
    const char* file;
    const char* old;
};
const ReleaseOutfit kReleaseOutfits[] = {
    {OutfitRelease::Pc, 0, "classic", "Classic", "", 10, "", "BIO", "CHAR10", ""},
    {OutfitRelease::Pc, 1, "classic", "Classic", "", 10, "", "BIO", "CHAR11", ""},
    {OutfitRelease::Pc, 2, "classic", "Classic", "", 10, "", "BIO", "CHAR13", ""},
    {OutfitRelease::Pc, 0, "alternate", "Alternate", "", 20, "alternate", "BIO", "EM1030", ""},
    {OutfitRelease::Pc, 1, "alternate", "Alternate", "", 20, "alternate", "BIO", "EM1031", ""},
    {OutfitRelease::Pc, 0, "pc", "PC", "", 30, "pc", "BIO", "EM1032", ""},
    {OutfitRelease::Pc, 1, "pc", "PC", "", 30, "pc", "BIO", "EM1033", ""},
    {OutfitRelease::DirectorsCut, 0, "dc", "Director's Cut", "DIR. CUT", 40, "dc", "DC", "EM1032", "EM1052"},
    {OutfitRelease::DirectorsCut, 1, "dc", "Director's Cut", "DIR. CUT", 40, "dc", "DC", "EM1033", "EM1053"},
    {OutfitRelease::DirectorsCut, 2, "dc", "Director's Cut", "DIR. CUT", 40, "dc", "DC", "EM1035", "EM1055"},
    {OutfitRelease::Saturn, 0, "saturn1", "Saturn 1", "", 50, "saturn", "SATURN", "EM1060", ""},
    {OutfitRelease::Saturn, 1, "saturn1", "Saturn 1", "", 50, "saturn", "SATURN", "EM1160", ""},
    {OutfitRelease::Saturn, 0, "saturn2", "Saturn 2", "", 60, "saturn", "SATURN", "EM1061", "EM1061"},
    {OutfitRelease::Saturn, 1, "saturn2", "Saturn 2", "", 60, "saturn", "SATURN", "EM1161", "EM1161"},
};

std::string findFile(const std::string& dir, const std::string& name) {
    for (const auto& e : listDirectory(dir))
        if (toLower(e) == toLower(name)) return joinPath(dir, e);
    return std::string();
}

std::string quoted(const std::string& s) {
    std::string o = "\"";
    for (char c : s) {
        if (c == '"' || c == '\\') o += '\\';
        if ((unsigned char)c < 0x20) c = ' ';
        o += c;
    }
    return o + "\"";
}

bool writeText(const std::string& path, const std::string& s) {
    return writeFile(path, reinterpret_cast<const uint8_t*>(s.data()), s.size());
}

// A folder name every filesystem takes, from any name.
std::string slug(const std::string& name) {
    std::string o;
    for (char c : toLower(name)) {
        const bool plain = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
        if (plain) o += c;
        else if (!o.empty() && o.back() != '-') o += '-';
    }
    if (o.size() > 32) o.resize(32);
    while (!o.empty() && o.back() == '-') o.pop_back();
    // "default" is the game's word for no outfit; the others are Windows devices.
    for (const char* taken : {"", "default", "con", "prn", "aux", "nul"})
        if (o == taken) return o.empty() ? "outfit" : o + "-outfit";
    return o;
}

}  // namespace

const char* outfitCharacter(int character) { return kCharacters[character]; }

std::string outfitsDir(const std::string& root) {
    return childDir(childDir(childDir(root, "BIO"), "Enemy"), "outfits");
}

std::string outfitDir(const std::string& root, int character, const std::string& id) {
    return joinPath(childDir(outfitsDir(root), kCharacters[character]), id);
}

int installReleaseOutfits(const std::string& root, OutfitRelease release,
                          const Progress& progress, bool onlyMissing) {
    if (!isDirectory(outfitsDir(root))) release = OutfitRelease::All;
    const std::string base = childDir(childDir(root, "BIO"), "Enemy");
    int written = 0;
    progress.info("outfits -> BIO/Enemy/outfits");
    for (const ReleaseOutfit& r : kReleaseOutfits) {
        if (release != OutfitRelease::All && release != r.release) continue;
        const std::string dir = outfitDir(root, r.character, r.id);
        if (onlyMissing && isRegularFile(joinPath(dir, "MODEL.EMD"))) continue;
        const std::string old = *r.old ? findFile(base, std::string(r.old) + ".EMD") : std::string();
        std::string source =
            findFile(childDir(childDir(root, r.tree), "Enemy"), std::string(r.file) + ".EMD");
        if (source.empty()) source = old;
        std::vector<uint8_t> emd;
        if (source.empty() || !readFile(source, &emd)) continue;
        const std::string what = std::string(kCharacters[r.character]) + "/" + r.id;
        std::string why;
        if (!checkPlayerModel(emd, &why)) {
            progress.info("  " + what + ": " + source + " " + why);
            continue;
        }
        std::string json = "{\n  \"name\": " + quoted(r.name);
        if (*r.shortName) json += ",\n  \"short\": " + quoted(r.shortName);
        json += ",\n  \"order\": " + std::to_string(r.order);
        if (*r.unlock) json += ",\n  \"unlock\": " + quoted(r.unlock);
        json += ",\n  \"hd\": " + quoted(std::string(r.tree) + "/Enemy/" + r.file) + "\n}\n";
        if (!writeFile(joinPath(dir, "MODEL.EMD"), emd) ||
            (!isRegularFile(joinPath(dir, "outfit.json")) &&
             !writeText(joinPath(dir, "outfit.json"), json))) {
            progress.info("  cannot write " + dir);
            continue;
        }
        std::error_code ec;
        if (!old.empty()) fs::remove(fs::u8path(old), ec);
        progress.info("  " + what);
        ++written;
    }
    return written;
}

bool isReleaseOutfit(int character, const std::string& id) {
    for (const ReleaseOutfit& r : kReleaseOutfits)
        if (r.character == character && toLower(id) == r.id) return true;
    return false;
}

bool readOutfitModel(const std::string& root, int character, const std::string& path,
                     std::vector<uint8_t>* emd, std::string* error) {
    auto fail = [&](const std::string& why) {
        if (error) *error = baseName(path) + " " + why;
        return false;
    };
    std::vector<uint8_t> d;
    if (!readFile(path, &d)) return fail("cannot be read");
    if (isSaturnEmd(d)) {
        std::string why;
        SaturnEmdOptions o;
        o.weaponPage = true;
        std::vector<uint8_t> pc;
        if (!convertSaturnEmd(d, &pc, nullptr, &why, o)) return fail("could not be converted: " + why);
        d = std::move(pc);
    } else {
        // PlayStation art marks holes by colour, the PC engine by palette entry 0.
        for (const auto& blk : iterTimBlocks(d)) foldTimTransparency(&d, blk);
    }
    static const char* const kStock[] = {"CHAR10.EMD", "CHAR11.EMD", "CHAR13.EMD"};
    std::vector<uint8_t> stock;
    if (readFile(findFile(childDir(childDir(root, "BIO"), "Enemy"), kStock[character]), &stock))
        completePlayerModel(&d, stock);
    std::string why;
    if (!checkPlayerModel(d, &why)) return fail(why);
    *emd = std::move(d);
    return true;
}

bool addOutfit(const std::string& root, int character, const std::string& name,
               const std::vector<uint8_t>& emd, std::string* id, std::string* error) {
    // Without the releases' own the new one would be the only outfit there.
    if (!isDirectory(outfitsDir(root))) installReleaseOutfits(root, OutfitRelease::All, Progress());
    const std::string stem = slug(name);
    std::string folder = stem;
    for (int n = 2; isReleaseOutfit(character, folder) ||
                    fs::exists(fs::u8path(outfitDir(root, character, folder))); ++n)
        folder = stem + "-" + std::to_string(n);
    const std::string dir = outfitDir(root, character, folder);
    if (!writeFile(joinPath(dir, "MODEL.EMD"), emd) ||
        !writeText(joinPath(dir, "outfit.json"), "{\n  \"name\": " + quoted(name) + "\n}\n")) {
        if (error) *error = "cannot write " + dir;
        return false;
    }
    if (id) *id = folder;
    return true;
}

bool removeOutfit(const std::string& root, int character, const std::string& id,
                  std::string* error) {
    const std::string dir = outfitDir(root, character, id);
    if (id.empty() || id.find_first_of("/\\:") != std::string::npos || id[0] == '.' ||
        !isDirectory(dir)) {
        if (error) *error = "there is no such outfit";
        return false;
    }
    if (isReleaseOutfit(character, id)) {
        if (error) *error = "the outfits of the game's own releases cannot be removed";
        return false;
    }
    std::error_code ec;
    fs::remove_all(fs::u8path(dir), ec);
    if (ec) {
        if (error) *error = "cannot delete " + dir + ": " + ec.message();
        return false;
    }
    const std::string skin = std::string("HD/BIO/Enemy/outfits/") + kCharacters[character] + "/" + id;
    fs::remove_all(fs::u8path(joinPath(root, skin)), ec);
    return true;
}

}  // namespace re1
