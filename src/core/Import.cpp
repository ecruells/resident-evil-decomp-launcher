#include "core/Import.h"

#include "core/Assets.h"
#include "core/Convert.h"
#include "core/DcOverlay.h"
#include "core/Font8U.h"
#include "core/HdFonts.h"
#include "core/LayoutFiles.h"
#include "core/LocaleExport.h"
#include "core/Outfits.h"
#include "core/Ps1Audio.h"
#include "core/Tim.h"
#include "core/TitleFont.h"
#include "core/Util.h"
#include "core/Vibration.h"
#include "core/Video.h"
#include "core/WeaponTextures.h"
#include "core/Zip.h"

#include <filesystem>
#include <system_error>

namespace fs = std::filesystem;

namespace re1 {

std::string ImportTarget::bio() const { return joinPath(root, "BIO"); }
std::string ImportTarget::dc() const { return joinPath(root, "DC"); }
std::string ImportTarget::saturn() const { return joinPath(root, "SATURN"); }

std::string childDir(const std::string& dir, const std::string& name) {
    for (const auto& e : listDirectory(dir))
        if (toLower(e) == toLower(name) && isDirectory(joinPath(dir, e))) return joinPath(dir, e);
    return joinPath(dir, name);
}

namespace {

bool fail(std::string* error, const std::string& what) {
    if (error) *error = what;
    return false;
}

bool cancelled(const Progress& p, std::string* error) {
    if (!p.isCancelled()) return false;
    if (error) *error = "cancelled";
    return true;
}

// A folder that is deleted when the import ends, however it ends.
class Scratch {
public:
    explicit Scratch(const char* name) : m_dir(uniqueTempPath(name)) { makeDirs(m_dir); }
    ~Scratch() {
        std::error_code ec;
        fs::remove_all(m_dir, ec);
    }
    const std::string& path() const { return m_dir; }

private:
    std::string m_dir;
};

bool openRelease(const std::string& path, AssetSource* src, ReleaseInfo* info,
                 const Progress& progress, std::string* error) {
    if (path.empty()) return fail(error, "no source selected");
    if (!src->open(path, error)) return false;
    identifyRelease(*src, info);
    if (!info->known())
        return fail(error, baseName(path) + " is not a Resident Evil / Biohazard release");
    progress.info("source: " + path);
    progress.info("  " + info->title + ", " + langInfo(info->lang).id);
    return true;
}

bool haveBase(const ImportTarget& t, std::string* error) {
    if (isDirectory(childDir(t.bio(), "Data"))) return true;
    return fail(error, "the base game assets have to be imported first");
}

// The existing file in `dir` named `stem` + one of `exts`; "" when none.
std::string findFile(const std::string& dir, const std::string& stem,
                     const std::vector<std::string>& exts) {
    for (const auto& e : listDirectory(dir))
        for (const auto& ext : exts)
            if (toLower(e) == toLower(stem) + ext) return e;
    return std::string();
}

// `rel` ('/'-separated) under `dir`, each part matched without regard to case;
// parts that do not exist keep their spelling.
std::string resolveCI(const std::string& dir, const std::string& rel, bool* found) {
    std::string cur = dir;
    bool all = true;
    for (const auto& part : fs::path(rel)) {
        std::string match;
        if (all)
            for (const auto& e : listDirectory(cur))
                if (toLower(e) == toLower(part.string())) match = e;
        if (match.empty()) all = false;
        cur = joinPath(cur, match.empty() ? part.string() : match);
    }
    *found = all;
    return cur;
}

// Copies every asset folder of `src` into `dest` under the canonical names.
// With `onlyMissing`, a file the tree has - in any format the game takes in its
// place - is left alone: this is how a second release joins the tree.
bool copyAssets(const AssetSource& src, const std::string& dest, bool onlyMissing,
                const Progress& progress, std::string* error) {
    struct Job {
        std::string folder, file;
    };
    std::vector<Job> jobs;
    for (const auto& folder : src.folders())
        if (isAssetFolderName(folder))
            for (const auto& f : src.list(folder)) jobs.push_back({folder, f});
    size_t copied = 0;
    for (size_t i = 0; i < jobs.size(); ++i) {
        if (i % 25 == 0) {
            if (cancelled(progress, error)) return false;
            progress.phase((int)i, (int)jobs.size(), "Copying game files");
        }
        const std::string rel = canonicalAssetFolder(jobs[i].folder) + "/" + jobs[i].file;
        bool there = false;
        const std::string out = resolveCI(dest, rel, &there);
        if (onlyMissing && !there) {
            static const char* const kTwins[][2] = {{".pak", ".webp"}, {".wav", ".ogg"},
                                                    {".pix", ".webp"}, {".tim", ".webp"},
                                                    {".avi", ".mp4"}};
            const std::string ext = extensionOf(rel);
            for (const auto& t : kTwins)
                if (!there && ext == t[0])
                    resolveCI(dest, rel.substr(0, rel.size() - ext.size()) + t[1], &there);
        }
        if (onlyMissing && there) continue;
        std::vector<uint8_t> data;
        if (!src.read(jobs[i].folder, jobs[i].file, &data))
            return fail(error, "cannot read " + rel + " from the source");
        if (!writeFile(out, data)) return fail(error, "cannot write " + out);
        // A converted copy from an earlier import would win over this file.
        if (!onlyMissing) {
            const std::string ext = extensionOf(out);
            const std::string stem = out.substr(0, out.size() - ext.size());
            std::error_code ec;
            if (ext == ".pak" || ext == ".tim" || ext == ".pix") fs::remove(stem + ".webp", ec);
            if (ext == ".wav") fs::remove(stem + ".ogg", ec);
        }
        ++copied;
    }
    progress.info("  " + std::to_string(copied) + " file(s) copied");
    return true;
}

// The fonts this tool carries: the title menu's typeface and the 8x8 Unicode
// font the options menu uses for translated text.
bool writeFonts(const std::string& bio, const Progress& progress, std::string* error) {
    const std::string dir = childDir(bio, "Data");
    if (!writeFile(joinPath(dir, "TITLEFNT.BIN"), buildTitleFont()) ||
        !writeFile(joinPath(dir, "FONT8U.WEBP"), buildFont8UWebp()) ||
        !writeFile(joinPath(dir, "FONT8U.JSON"), buildFont8UJson()))
        return fail(error, "cannot write the menu fonts into " + dir);
    progress.info("menu fonts written");
    return true;
}

// PS1 movie name -> the PC movie it is. The Japanese table uses the PS1 names.
std::string pcMovieStem(const std::string& ps1Stem, bool japanese) {
    const std::string key = toUpper(ps1Stem);
    if (!japanese) {
        if (key == "OJ") return "OU";
        if (key == "PJ") return "PU";
        if (key == "ED4") return "EU4";
        if (key == "ED5") return "EU5";
    }
    return key;
}

// Every .STR of the disc as `outDir`/<PC name>.mp4. `into` limits it to movies
// that folder has or lacks: nullptr = all.
bool convertMovies(const DiscImage& img, const std::string& outDir, bool japanese,
                   const std::string& ffmpeg, const Progress& progress, std::string* error) {
    if (!img.isRaw())
        progress.info("warning: this image has 2048-byte sectors, so the movies' audio is "
                      "incomplete; a .bin/.cue or .chd keeps it");
    std::vector<const DiscEntry*> movies;
    for (const auto& e : img.entries())
        if (!e.directory && extensionOf(e.path) == ".str" &&
            toUpper(e.path).find("MOVIE") != std::string::npos && e.size > 0 &&
            e.size % 2048 == 0 && toUpper(baseName(e.path)) != "STFR.STR")
            movies.push_back(&e);   // STFR: the Dual Shock's staff roll, no PC slot
    if (movies.empty()) return fail(error, "there are no movies on this disc");
    makeDirs(outDir);
    for (size_t i = 0; i < movies.size(); ++i) {
        if (cancelled(progress, error)) return false;
        progress.phase((int)i, (int)movies.size(), "Converting movies");
        std::string stem = pcMovieStem(fs::path(movies[i]->path).stem().string(), japanese);
        const std::string have = findFile(outDir, stem, {".mp4"});
        if (!have.empty()) stem = fs::path(have).stem().string();
        if (!convertStrMovie(img, *movies[i], outDir, ffmpeg, progress, error, stem)) return false;
        const std::string avi = findFile(outDir, stem, {".avi"});
        std::error_code ec;
        if (!avi.empty()) fs::remove(joinPath(outDir, avi), ec);
    }
    progress.info("  " + std::to_string(movies.size()) + " movie(s) converted");
    return true;
}

std::vector<uint8_t> bytes(const std::string& s) { return {s.begin(), s.end()}; }

// The vibration of the Dual Shock's rooms: grafted into the base tree's, and
// the overlay's rooms replaced by the disc's own.
bool importVibration(const AssetSource& ds, const ImportTarget& t, const Progress& progress,
                     std::string* error) {
    const std::string bio = t.bio();
    AssetSource dc;
    dc.openTree(t.dc());

    VibrationGraft total;
    std::string list;
    int patched = 0;
    progress.info("room vibration -> the base tree's scripts");
    for (char s = '1'; s <= '7'; ++s) {
        const std::string stage = std::string("Stage") + s;
        for (const auto& f : ds.list(stage)) {
            if (extensionOf(f) != ".rdt") continue;
            if (cancelled(progress, error)) return false;
            std::vector<uint8_t> dsRoom, pcRoom;
            bool found = false;
            const std::string path = resolveCI(bio, stage + "/" + f, &found);
            if (!found || !ds.read(stage, f, &dsRoom) || !readFile(path, &pcRoom)) continue;
            // The wardrobes use the PC's own 0x4F / 0x50 (its costumes).
            const std::string low = toLower(f);
            if (low.compare(0, 7, "room11c") == 0 || low.compare(0, 7, "room61c") == 0) continue;
            VibrationGraft one;
            std::string why;
            if (graftVibration(dsRoom, &pcRoom, &one, &why)) {
                if (!writeFile(path, pcRoom)) return fail(error, "cannot write " + path);
                list += toUpper(fs::path(f).stem().string()) + "\n";
                ++patched;
            } else if (!why.empty()) {
                progress.info("  " + f + ": " + why);
            }
            total.applied += one.applied;
            total.dropped += one.dropped;
        }
    }
    progress.info("  " + std::to_string(patched) + " room(s), " + std::to_string(total.applied) +
                  " script edit(s) taken over, " + std::to_string(total.dropped) + " left out");
    if (patched > 0) {
        // Added to an earlier list: rooms patched before have nothing left to do.
        const std::string path = joinPath(bio, vibrationListName());
        std::vector<uint8_t> old;
        std::string text = "; Rooms whose scripts carry the Dual Shock Ver.'s vibration commands\n"
                           "; (0x4F-0x52), written by the launcher.\n";
        if (readFile(path, &old)) text.assign(old.begin(), old.end());
        if (!writeFile(path, bytes(text + list))) return fail(error, "cannot write " + path);
    }

    // An overlay built from the plain Director's Cut gets the Dual Shock's rooms.
    if (isDirectory(t.dc()) && !isRegularFile(joinPath(t.dc(), "DUALSHOCK.TXT"))) {
        int rooms = 0;
        for (const auto& stage : dc.folders()) {
            if (toLower(stage).rfind("stage", 0) != 0) continue;
            for (const auto& f : dc.list(stage)) {
                std::vector<uint8_t> room;
                if (extensionOf(f) != ".rdt" || !ds.read(stage, f, &room)) continue;
                for (const auto& blk : iterTimBlocks(room)) foldTimTransparency(&room, blk);
                if (!writeFile(joinPath(joinPath(t.dc(), stage), f), room))
                    return fail(error, "cannot write DC/" + stage + "/" + f);
                ++rooms;
            }
        }
        writeFile(joinPath(t.dc(), "DUALSHOCK.TXT"),
                  bytes("; The rooms of this overlay are the Dual Shock Ver.'s: their scripts\n"
                        "; use commands 0x4F-0x52 for vibration.\n"));
        progress.info("  Director's Cut: " + std::to_string(rooms) + " room(s) replaced");
    }
    return true;
}

}  // namespace

bool importBase(const std::string& source, const ImportTarget& t, const Progress& progress,
                std::string* error) {
    AssetSource src;
    ReleaseInfo info;
    if (!openRelease(source, &src, &info, progress, error)) return false;
    if (info.platform != Platform::Pc)
        return fail(error, info.title + " cannot be the base: it has to be a PC release "
                                        "(GOG, Steam or the original disc)");
    const std::string bio = t.bio();
    if (!makeDirs(bio)) return fail(error, "cannot create " + bio);

    // The English release is the one the game code was reconstructed from, so
    // it always supplies the shared files; any other only does in an empty
    // folder.
    const bool add = info.lang != Lang::English && isDirectory(childDir(bio, "Stage1"));
    if (!add) removePs1Audio(bio, progress);
    progress.info(add ? "adding what the installed game lacks" : "copying the game files");
    if (!copyAssets(src, bio, add, progress, error)) return false;

    // MediaKite's and the others' movies are Cinepak or Indeo AVI.
    progress.info("movies: AVI -> MP4");
    if (!convertPcMovies(childDir(bio, "Movie"), t.formats.ffmpeg, false, progress, error))
        return false;
    if (!convertSounds(bio, t.formats, progress, error)) return false;
    if (!writeFonts(bio, progress, error)) return false;
    installReleaseOutfits(t.root, OutfitRelease::Pc, progress);
    writeWeaponTextures(bio, progress);
    if (isDirectory(joinPath(t.root, "HD")) &&
        !writeHdFonts(t.root, AssetVersion::BIO, progress, error))
        return false;

    if (!exportReleaseLocale(src, info, bio, t.formats.ffmpeg, progress, error)) return false;

    if (cancelled(progress, error)) return false;
    if (!applyBackgroundFormat(bio, t.formats.backgrounds(), progress, error)) return false;
    return !t.formats.webp || convertScreens(bio, t.formats.ffmpeg, progress, error);
}

bool importDirectorsCut(const DcImportOptions& o, const ImportTarget& t,
                        const Progress& progress, std::string* error) {
    if (!haveBase(t, error)) return false;
    AssetSource src;
    ReleaseInfo info;
    if (!openRelease(o.image, &src, &info, progress, error)) return false;
    if (info.platform != Platform::Ps1 ||
        (info.edition != Edition::DirectorsCut && info.edition != Edition::DualShock))
        return fail(error, info.title + " is not a Director's Cut disc");
    if (!src.isImage())
        return fail(error, "the Director's Cut has to come from a disc image");
    const bool dualShock = info.edition == Edition::DualShock;
    const std::string bio = t.bio();
    const std::string dc = t.dc();
    std::error_code ec;

    {
        Scratch tmp("dc");
        std::vector<std::string> folders = {"DATA", "ENEMY", "ITEM_M1", "ITEM_M2", "PLAYERS"};
        for (char c : std::string("123456789ABCDE")) folders.push_back(std::string("STAGE") + c);
        progress.info("reading the disc");
        if (!extractFoldersFromImage(src.image(), folders, tmp.path(), progress, error))
            return false;
        DcOverlayOptions ov;
        ov.sourceDir = tmp.path();
        ov.overlayDir = dc;
        ov.baseTreeDir = bio;
        ov.baseName = "BIO";
        if (!buildDcOverlay(ov, progress, error)) return false;
        if (!verifyDcOverlay(ov, progress, error)) return false;
    }
    if (cancelled(progress, error)) return false;
    if (dualShock)
        writeFile(joinPath(dc, "DUALSHOCK.TXT"),
                  bytes("; The rooms of this overlay are the Dual Shock Ver.'s: their scripts\n"
                        "; use commands 0x4F-0x52 for vibration.\n"));
    else
        fs::remove(joinPath(dc, "DUALSHOCK.TXT"), ec);

    installReleaseOutfits(t.root, OutfitRelease::DirectorsCut, progress);
    writeWeaponTextures(dc, progress);
    writeWeaponTextures(bio, progress);

    // The PS1 staff roll for the original game's endings too.
    for (const char* name : {"STAFF.STF", "STAFF2.STF"}) {
        std::vector<uint8_t> d;
        if (src.read("DATA", name, &d)) writeFile(joinPath(childDir(bio, "Data"), name), d);
    }

    if (!exportReleaseLocale(src, info, bio, t.formats.ffmpeg, progress, error)) return false;
    coverModeForOtherLocales(bio, "dc", info.lang, progress);

    if (o.audio) {
        Ps1AudioOptions ao;
        ao.bgm = !dualShock;
        ao.format = t.formats.audio();
        ao.oggQuality = t.formats.oggQuality;
        ao.ffmpegPath = t.formats.ffmpeg;
        progress.info(dualShock ? "sound effects and voices (this disc has no original music)"
                                : "sound effects, voices and music");
        if (!migratePs1Audio(src.image(), bio, ao, progress, error)) return false;
    }
    if (o.movies) {
        progress.info("movies -> the base tree");
        if (!convertMovies(src.image(), childDir(bio, "Movie"), langInfo(info.lang).japanese,
                           t.formats.ffmpeg, progress, error))
            return false;
    }
    if (cancelled(progress, error)) return false;
    if (!applyBackgroundFormat(dc, t.formats.backgrounds(), progress, error)) return false;
    return !t.formats.webp || convertScreens(dc, t.formats.ffmpeg, progress, error);
}

bool importDualShock(const DualShockImportOptions& o, const ImportTarget& t,
                     const Progress& progress, std::string* error) {
    if (!haveBase(t, error)) return false;
    AssetSource src;
    ReleaseInfo info;
    if (!openRelease(o.image, &src, &info, progress, error)) return false;
    if (info.edition != Edition::DualShock || !src.isImage())
        return fail(error, info.title + " is not a Dual Shock Ver. disc image");
    const std::string bio = t.bio();

    if (o.warning) {
        std::vector<uint8_t> tim, webp;
        std::string why;
        if (!src.read("DATA", "GWARNIN1.TIM", &tim))
            return fail(error, "the disc has no content warning screen");
        const std::string dir = childDir(bio, "Data");
        std::error_code ec;
        const bool asWebp = t.formats.webp && screenToWebp(tim, t.formats.ffmpeg, &webp, &why);
        if (!writeFile(joinPath(dir, asWebp ? "GWARNIN1.webp" : "GWARNIN1.TIM"),
                       asWebp ? webp : tim))
            return fail(error, "cannot write the content warning screen");
        fs::remove(joinPath(dir, asWebp ? "GWARNIN1.TIM" : "GWARNIN1.webp"), ec);
        progress.info("content warning screen -> BIO/Data");
    }
    if (o.vibration && !importVibration(src, t, progress, error)) return false;
    if (o.music) {
        const std::string dir = joinPath(childDir(bio, "Sound"), "alt/DUALSHOCK");
        progress.info("Dual Shock soundtrack -> BIO/Sound/alt/DUALSHOCK");
        if (!migrateDualShockBgm(src.image(), dir, t.formats.audio(), t.formats.oggQuality,
                                 t.formats.ffmpeg, progress, error))
            return false;
    }
    if (o.movies) {
        progress.info("Dual Shock movies -> BIO/Movie/DUALSHOCK");
        if (!convertMovies(src.image(), joinPath(childDir(bio, "Movie"), "DUALSHOCK"),
                           false, t.formats.ffmpeg, progress, error))
            return false;
    }
    return true;
}

bool importHd(const HdImportOptions& o, const ImportTarget& t, const Progress& progress,
              std::string* error) {
    if (!haveBase(t, error)) return false;
    Scratch tmp("hd");
    HdImportOptions f = o;
    if (!o.zip.empty()) {
        HdZipLayout z;
        if (!inspectHdZip(o.zip, &z, error)) return false;
        progress.info("unpacking " + baseName(o.zip));
        if (!extractHdZip(o.zip, z, tmp.path(), progress, error)) return false;
        f.hires = z.hires.empty() ? "" : joinPath(tmp.path(), "hires");
        f.movie = z.movie.empty() ? "" : joinPath(tmp.path(), "movie");
        f.bio1dc = z.bio1dc.empty() ? "" : joinPath(tmp.path(), "bio1dc");
    }
    if (f.hires.empty() && f.movie.empty() && f.bio1dc.empty())
        return fail(error, "no HD pack folder selected");

    auto pictures = [&](const std::string& dir, HdPackGame game) {
        HdPackOptions h;
        h.packDir = dir;
        h.game = game;
        h.targetRoot = t.root;
        h.ffmpegPath = t.formats.ffmpeg;
        return importHdPack(h, progress, error);
    };
    if (!f.hires.empty() && !pictures(f.hires, HdPackGame::Original)) return false;
    if (cancelled(progress, error)) return false;
    if (!f.bio1dc.empty()) {
        if (!isDirectory(t.dc())) {
            progress.info("bio1dc skipped: the Director's Cut is not installed");
        } else {
            const std::string inner = childDir(f.bio1dc, "hires");
            if (!pictures(isDirectory(inner) ? inner : f.bio1dc, HdPackGame::DirectorsCut))
                return false;
        }
    }
    if (!f.movie.empty()) {
        HdMovieOptions m;
        m.movieDir = f.movie;
        m.targetRoot = t.root;
        m.capcom = f.capcom;
        m.dm7 = f.dm7;
        if (!importHdMovies(m, progress, error)) return false;
    }
    return true;
}

bool importLanguage(const std::string& source, const ImportTarget& t, const Progress& progress,
                    std::string* error) {
    if (!haveBase(t, error)) return false;
    AssetSource src;
    ReleaseInfo info;
    if (!openRelease(source, &src, &info, progress, error)) return false;
    if (info.edition == Edition::BonusDisc || info.edition == Edition::Demo)
        return fail(error, info.title + " has no game text on it");
    const std::string bio = t.bio();
    const bool japanese = langInfo(info.lang).japanese;
    if (!addLayoutFiles(src, info, bio, progress, error)) return false;
    if (!hasLayoutFiles(bio, japanese))
        return fail(error, std::string("this disc has no font and documents the game can use for ") +
                               (japanese ? "Japanese" : "western") +
                               " text; add a PC or PlayStation release of that kind first");
    return exportReleaseLocale(src, info, bio, t.formats.ffmpeg, progress, error);
}

}  // namespace re1
