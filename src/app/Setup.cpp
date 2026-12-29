#include "Setup.h"

#include "Paths.h"
#include "core/AssetSource.h"
#include "core/Util.h"
#include "core/Zip.h"

#include <QBuffer>
#include <QClipboard>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImage>
#include <QPointer>
#include <QSettings>
#include <QStorageInfo>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>

#include <algorithm>

namespace {

std::string utf8(const QString& s) { return s.toUtf8().toStdString(); }
QString qs(const std::string& s) { return QString::fromUtf8(s.c_str()); }

// A dropped or picked file arrives as a URL, a typed one as a path.
QString localPath(const QString& s) {
    const QString p = s.startsWith("file:") ? QUrl(s).toLocalFile() : s.trimmed();
    return p.isEmpty() ? p : QDir::cleanPath(p);
}

QSettings settings() {
    return QSettings(paths::dataDir() + "/launcher.ini", QSettings::IniFormat);
}

const char* const kInstalledIcon = "installed";

// Two icons are the same when their largest pictures are.
QString iconId(const re1::IconImage& i) {
    return QCryptographicHash::hash(QByteArrayView(i.rgba.data(), qsizetype(i.rgba.size())),
                                    QCryptographicHash::Sha1).toHex();
}

QString pictureUrl(const re1::IconImage& i) {
    const QImage img(i.rgba.data(), i.width, i.height, i.width * 4, QImage::Format_RGBA8888);
    QByteArray png;
    QBuffer b(&png);
    b.open(QIODevice::WriteOnly);
    img.save(&b, "PNG");
    return "data:image/png;base64," + png.toBase64();
}

bool hasAnyOf(const QString& dir, const QStringList& names) {
    for (const QString& e : QDir(dir).entryList(QDir::Dirs | QDir::NoDotAndDotDot))
        if (names.contains(e.toLower())) return true;
    return false;
}

}  // namespace

// ---------------------------------------------------------------------------
Source::Result Source::check(Kind kind, const QString& path) {
    Result r;
    r.state = "error";
    const QStringList hires = {"bgd", "mask", "misc", "skin", "skin2"};
    switch (kind) {
    case LocalBuild:
        if (QFileInfo(path).isFile()) {
            r.state = "ok";
            r.title = QFileInfo(path).fileName();
        } else {
            r.message = "This file does not exist.";
        }
        return r;
    case HdZip: {
        re1::HdZipLayout z;
        std::string err;
        if (!re1::inspectHdZip(utf8(path), &z, &err)) {
            r.message = qs(err);
            return r;
        }
        QStringList found;
        if (!z.hires.empty()) found << "pictures (hires)";
        if (!z.movie.empty()) found << "movies (movie)";
        if (!z.bio1dc.empty()) found << "Director's Cut (bio1dc)";
        r.state = "ok";
        r.title = "HD pack: " + found.join(", ");
        return r;
    }
    case HdHires:
    case HdDc: {
        const bool nested = kind == HdDc && QDir(path + "/hires").exists();
        if (hasAnyOf(nested ? path + "/hires" : path, hires)) {
            r.state = "ok";
            r.title = kind == HdDc ? "Director's Cut pictures" : "HD pictures";
        } else {
            r.message = "This folder has none of a pack's bgd, mask, misc and skin folders.";
        }
        return r;
    }
    case HdMovie: {
        const int n = QDir(path).entryList({"*.mp4"}, QDir::Files).size();
        if (n > 0) {
            r.state = "ok";
            r.title = QString("%1 HD movies").arg(n);
        } else {
            r.message = "There are no .mp4 files in this folder.";
        }
        return r;
    }
    default: break;
    }

    std::string err;
    if (!re1::identifyRelease(utf8(path), &r.info, &err)) {
        r.message = qs(err);
        return r;
    }
    if (!r.info.known()) {
        r.message = "This is not a Resident Evil / Biohazard release.";
        return r;
    }
    const auto& i = r.info;
    r.title = qs(i.title);
    const bool dcDisc = i.edition == re1::Edition::DirectorsCut ||
                        i.edition == re1::Edition::DualShock;
    switch (kind) {
    case Base:
        if (i.platform != re1::Platform::Pc)
            r.message = "The base game has to be a PC release: the GOG or Steam folder, or the "
                        "original disc.";
        break;
    case DirectorsCut:
        if (i.platform != re1::Platform::Ps1 || !dcDisc)
            r.message = "This step needs a PlayStation Director's Cut disc.";
        else if (!i.isImage)
            r.message = "The Director's Cut has to be a disc image, not a folder.";
        break;
    case DualShockVer:
        if (i.edition != re1::Edition::DualShock || !i.isImage)
            r.message = "This step needs an image of the Director's Cut - Dual Shock Ver.";
        break;
    case Saturn:
        if (i.platform != re1::Platform::Saturn)
            r.message = "This step needs a Sega Saturn disc image.";
        break;
    case Language:
        if (i.edition == re1::Edition::BonusDisc || i.edition == re1::Edition::Demo)
            r.message = "There is no game text on this disc.";
        break;
    default: break;
    }
    if (!r.message.isEmpty()) return r;
    r.state = "ok";
    r.icons = re1::findGameIcons(utf8(path));
    if (kind == Language) r.message = qs(i.note);
    if (kind != Base && kind != Language && i.platform == re1::Platform::Ps1 && !i.rawAudio)
        r.message = "This image has no CD audio data (2048-byte sectors): voices are skipped and "
                    "movies lose their sound. A .bin/.cue or .chd has it.";
    return r;
}

void Source::setPath(const QString& pathOrUrl) {
    const QString p = localPath(pathOrUrl);
    if (p == m_path) return;
    m_path = p;
    m_title.clear();
    m_message.clear();
    m_info = {};
    m_icons.clear();
    m_state = p.isEmpty() ? "" : "checking";
    const int serial = ++m_serial;
    emit changed();
    if (p.isEmpty()) return;
    // Off the GUI thread: the disc may be on a sleeping drive.
    QPointer<Source> self(this);
    QThreadPool::globalInstance()->start([self, kind = m_kind, p, serial] {
        Result r;
        try {
            r = check(kind, p);
        } catch (const std::exception& e) {
            r.state = "error";
            r.message = QString::fromUtf8(e.what());
        }
        QMetaObject::invokeMethod(qApp, [self, r, serial] {
            if (!self || self->m_serial != serial) return;
            self->m_state = r.state;
            self->m_title = r.title;
            self->m_message = r.message;
            self->m_info = r.info;
            self->m_icons = r.icons;
            emit self->changed();
        });
    });
}

// ---------------------------------------------------------------------------
Setup::Setup(Game* game, QObject* parent)
    : QObject(parent), m_game(game), m_installer(this), m_log(new QStringListModel(this)) {
    m_localBuild = new Source(Source::LocalBuild, this);
    m_base = new Source(Source::Base, this);
    m_dc = new Source(Source::DirectorsCut, this);
    m_ds = new Source(Source::DualShockVer, this);
    m_saturn = new Source(Source::Saturn, this);
    m_hdZip = new Source(Source::HdZip, this);
    m_hdHires = new Source(Source::HdHires, this);
    m_hdMovie = new Source(Source::HdMovie, this);
    m_hdDc = new Source(Source::HdDc, this);
    m_language = new Source(Source::Language, this);
    for (Source* s : {m_localBuild, m_base, m_dc, m_ds, m_saturn, m_hdZip, m_hdHires, m_hdMovie,
                      m_hdDc, m_language})
        connect(s, &Source::changed, this, &Setup::changed);
    connect(m_game, &Game::changed, this, &Setup::changed);
    for (Source* s : {m_base, m_dc, m_ds, m_saturn, m_language})
        connect(s, &Source::changed, this, &Setup::findIcons);
    connect(m_game, &Game::changed, this, &Setup::findIcons);
    findIcons();

    const auto s = settings();
    m_ffmpegPath = s.value("ffmpegPath").toString();
    m_webp = s.value("webp", true).toBool();
    m_ogg = s.value("ogg", true).toBool();
    m_updateGame = !m_game->hasBuild() || !m_game->buildCompatible();
    lookForFfmpeg();

    connect(&m_installer, &Installer::progressed, this,
            [this](double v, const QString& task, const QString& detail) {
                m_progress = std::max(m_progress, v);
                if (!task.isEmpty()) m_task = task;
                m_detail = detail;
                emit progressChanged();
            });
    // The log comes in bursts of thousands of lines; the list gets them in batches.
    auto* flush = new QTimer(this);
    flush->setInterval(200);
    connect(flush, &QTimer::timeout, this, [this] {
        if (m_pendingLog.isEmpty()) return;
        const int at = m_log->rowCount();
        m_log->insertRows(at, m_pendingLog.size());
        for (int i = 0; i < m_pendingLog.size(); ++i)
            m_log->setData(m_log->index(at + i), m_pendingLog[i]);
        m_pendingLog.clear();
    });
    flush->start();
    connect(&m_installer, &Installer::logged, this,
            [this](const QString& line) { m_pendingLog << line; });
    connect(&m_installer, &Installer::finished, this,
            [this](const QString& error, const QStringList& done) {
                m_result = error.isEmpty() ? "ok" : error == "cancelled" ? "cancelled" : "error";
                m_error = error;
                if (m_firstInstall && done.contains("Base game") && m_base->ok()) {
                    // Start in the language of the release that was installed.
                    m_game->refresh();
                    m_game->setLanguage(re1::langInfo(m_base->info().lang).id);
                }
                if (m_result == "ok") {
                    m_icon.clear();
                    for (Source* s : {m_base, m_dc, m_ds, m_saturn, m_hdZip, m_hdHires, m_hdMovie,
                                      m_hdDc, m_language})
                        s->clear();
                }
                m_ffmpegDownload = false;
                lookForFfmpeg();
                m_game->refresh();
                m_updateGame = !m_game->hasBuild();
                emit progressChanged();
            });
}

void Setup::lookForFfmpeg() {
    m_ffmpegFound = findFfmpeg(m_ffmpegPath, &m_ffmpegProblem);
    if (m_ffmpegFound.isEmpty()) m_ffmpegDownload = true;
    else m_ffmpegProblem.clear();
    emit changed();
}

void Setup::findIcons() {
    QList<IconChoice> found;
    auto add = [&](const std::vector<re1::GameIcon>& icons, const QString& release) {
        for (const re1::GameIcon& i : icons) {
            IconChoice c;
            c.id = iconId(i.largest());
            for (const IconChoice& o : found)
                if (o.id == c.id) c.id.clear();
            if (c.id.isEmpty()) continue;
            c.kind = i.kind;
            c.title = i.kind == re1::GameIcon::IcoFile      ? "Icon file"
                      : i.kind == re1::GameIcon::Executable ? "PC game"
                                                            : "Memory card";
            if (qs(i.from).startsWith("goggame-", Qt::CaseInsensitive)) c.title = "GOG";
            c.note = release;
            c.picture = pictureUrl(i.largest());
            const auto ico = re1::encodeIco(i.images);
            c.ico = QByteArray(reinterpret_cast<const char*>(ico.data()), qsizetype(ico.size()));
            found << c;
        }
    };
    for (const Source* s : {m_base, m_dc, m_ds, m_language, m_saturn})
        if (s->ok()) add(s->icons(), s->title());
    std::stable_sort(found.begin(), found.end(),
                     [](const IconChoice& a, const IconChoice& b) { return a.kind < b.kind; });

    std::vector<uint8_t> file;
    re1::GameIcon now;
    if (re1::readFile(utf8(paths::gameIcon(installDir())), &file)) now.images = re1::decodeIco(file);
    if (!now.images.empty()) {
        // An icon written from a small picture also holds enlarged copies.
        QStringList same;
        for (const re1::IconImage& i : now.images) same << iconId(i);
        found.removeIf([&](const IconChoice& c) { return same.contains(c.id); });
        IconChoice c;
        c.id = kInstalledIcon;
        c.title = "Installed";
        c.note = "Keep the one the game has now";
        c.picture = pictureUrl(now.largest());
        found.prepend(c);
    }
    m_icons = found;
    emit iconsChanged();
}

QVariantList Setup::icons() const {
    QVariantList v;
    for (const IconChoice& c : m_icons)
        v << QVariantMap{{"id", c.id}, {"title", c.title}, {"note", c.note}, {"picture", c.picture}};
    return v;
}

QString Setup::icon() const {
    for (const IconChoice& c : m_icons)
        if (c.id == m_icon) return m_icon;
    return m_icons.isEmpty() ? QString() : m_icons.first().id;
}

void Setup::setIcon(const QString& id) {
    m_icon = id;
    emit iconsChanged();
}

void Setup::setInstallDir(const QString& dir) {
    m_game->setInstallDir(localPath(dir));
    m_updateGame = !m_game->hasBuild() || !m_game->buildCompatible();
    emit changed();
}

QString Setup::installDirProblem() const {
    const QString dir = installDir();
    if (dir.isEmpty() || QDir::isRelativePath(dir)) return "Choose a folder.";
    QString parent = dir;
    while (!QFileInfo::exists(parent) && QFileInfo(parent).path() != parent)
        parent = QFileInfo(parent).path();
    if (!QFileInfo(parent).isDir()) return "This drive or folder does not exist.";
    // The game opens its files through 260-character buffers.
    if (dir.size() > 150) return "This path is too long for the game.";
#ifdef Q_OS_WIN
    // It is a 32-bit ANSI program: a path outside the system's code page
    // cannot be opened.
    if (QString::fromLocal8Bit(dir.toLocal8Bit()) != dir)
        return "The game cannot open a path with these characters.";
    if (dir.contains("/Program Files", Qt::CaseInsensitive))
        return "The game keeps its saves in this folder, and Windows protects Program Files.";
#endif
    if (!QFileInfo(parent).isWritable()) return "You cannot write to this folder.";
    const qint64 free = QStorageInfo(parent).bytesAvailable();
    if (free >= 0 && free < 2LL << 30) return "Less than 2 GB are free on this drive.";
    return {};
}

void Setup::setFfmpegPath(const QString& path) {
    m_ffmpegPath = localPath(path);
    settings().setValue("ffmpegPath", m_ffmpegPath);
    m_ffmpegDownload = false;
    lookForFfmpeg();
}

void Setup::setWebp(bool on) {
    m_webp = on;
    settings().setValue("webp", on);
    emit changed();
}

void Setup::setOgg(bool on) {
    m_ogg = on;
    settings().setValue("ogg", on);
    emit changed();
}

bool Setup::generalReady() const {
    return installDirProblem().isEmpty() && (!m_ffmpegFound.isEmpty() || m_ffmpegDownload) &&
           (m_localBuild->path().isEmpty() || m_localBuild->ok());
}

bool Setup::baseReady() const {
    return m_base->ok() || (m_base->path().isEmpty() && m_game->hasBase());
}

InstallPlan Setup::common() const {
    InstallPlan p;
    p.target = installDir();
    p.formats.webp = m_webp;
    p.formats.ogg = m_ogg;
    p.formats.ffmpeg = utf8(m_ffmpegFound);
    p.downloadFfmpeg = m_ffmpegDownload;
    return p;
}

QVariantList Setup::summary() const {
    QVariantList v;
    auto add = [&](const QString& title, const QStringList& lines, bool on = true) {
        if (on) v << QVariantMap{{"title", title}, {"lines", lines}};
    };
    add("General", {QDir::toNativeSeparators(installDir()),
                    QString("Pictures as %1, sounds as %2")
                        .arg(m_webp ? "WebP" : "the originals", m_ogg ? "Ogg Vorbis" : "WAV")});
    add("ffmpeg", {"Will be downloaded"}, m_ffmpegDownload);
    add("Game", {m_localBuild->ok() ? "Local build " + m_localBuild->path()
                                    : "Latest build from GitHub"},
        m_updateGame || m_localBuild->ok());
    add("Base game", {m_base->title()}, m_base->ok());
    if (m_dc->ok()) {
        QStringList l{m_dc->title()};
        if (m_dcAudio) l << (m_dc->dualShock() ? "Sounds and voices" : "Sounds, voices and music");
        if (m_dcMovies) l << "Movies";
        add("Director's Cut", l);
    }
    if (m_ds->ok() || (m_dc->dualShock() && m_dsEnabled)) {
        QStringList l{m_ds->ok() ? m_ds->title() : m_dc->title()};
        if (m_dsMusic) l << "Soundtrack";
        if (m_dsVibration) l << "Room vibration";
        if (m_dsMovies) l << "Movies";
        if (m_dsWarning) l << "Content warning screen";
        add("Dual Shock Ver.", l);
    }
    if (m_saturn->ok())
        add("Sega Saturn", m_saturnMusic ? QStringList{m_saturn->title(), "Soundtrack"}
                                         : QStringList{m_saturn->title()});
    if (m_language->ok()) add("Language", {m_language->title()});
    QStringList hd;
    for (Source* s : {m_hdZip, m_hdHires, m_hdMovie, m_hdDc})
        if (s->ok()) hd << s->title();
    add("HD pack", hd, !hd.isEmpty());
    return v;
}

bool Setup::canInstall() const {
    if (!generalReady() || !baseReady() || running() || m_game->running()) return false;
    for (Source* s : {m_dc, m_ds, m_saturn, m_hdZip, m_hdHires, m_hdMovie, m_hdDc, m_language})
        if (!s->path().isEmpty() && !s->ok()) return false;
    return summary().size() > 1;
}

void Setup::start() {
    if (!canInstall()) return;
    InstallPlan p = common();
    p.installGame = m_updateGame || m_localBuild->ok();
    p.localBuild = m_localBuild->path();
    for (const IconChoice& c : m_icons)
        if (c.id == icon()) p.icon = c.ico;
    if (m_base->ok()) p.baseSource = m_base->path();
    if (m_dc->ok()) p.dc = {utf8(m_dc->path()), m_dcAudio, m_dcMovies};
    const bool sameDisc = m_dc->dualShock() && m_dsEnabled;
    if ((m_ds->ok() || sameDisc) && (m_dsMusic || m_dsVibration || m_dsMovies || m_dsWarning))
        p.dualShock = {utf8(m_ds->ok() ? m_ds->path() : m_dc->path()), m_dsMusic, m_dsVibration,
                       m_dsMovies, m_dsWarning};
    if (m_saturn->ok()) p.saturn = {utf8(m_saturn->path()), m_saturnMusic};
    if (m_language->ok()) p.languages << m_language->path();
    p.hd.zip = m_hdZip->ok() ? utf8(m_hdZip->path()) : "";
    p.hd.hires = m_hdHires->ok() ? utf8(m_hdHires->path()) : "";
    p.hd.movie = m_hdMovie->ok() ? utf8(m_hdMovie->path()) : "";
    p.hd.bio1dc = m_hdDc->ok() ? utf8(m_hdDc->path()) : "";
    p.hd.capcom = re1::HdCapcomIntro(m_hdCapcom);
    p.hd.dm7 = re1::HdDm7Clip(m_hdDm7);
    p.hdSelected = m_hdZip->ok() || m_hdHires->ok() || m_hdMovie->ok() || m_hdDc->ok();
    m_firstInstall = !m_game->hasBase();
    launch(p);
}

void Setup::addLanguage() {
    if (!m_language->ok() || running()) return;
    InstallPlan p = common();
    p.languages << m_language->path();
    launch(p);
}

void Setup::updateBuild() {
    if (running() || m_game->running()) return;
    InstallPlan p;
    p.target = installDir();
    p.installGame = true;
    launch(p);
}

void Setup::launch(InstallPlan plan) {
    m_log->setStringList({});
    m_pendingLog.clear();
    m_progress = 0;
    m_task.clear();
    m_detail.clear();
    m_result.clear();
    m_error.clear();
    m_installer.start(plan);
    emit progressChanged();
    emit changed();
}

void Setup::acknowledge() {
    m_result.clear();
    m_error.clear();
    emit progressChanged();
    emit changed();
}

void Setup::copyLog() const {
    QGuiApplication::clipboard()->setText(m_log->stringList().join('\n'));
}
