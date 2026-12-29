#include "Installer.h"

#include "IniFile.h"
#include "Net.h"
#include "Paths.h"
#include "core/Zip.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QStandardPaths>
#include <QStorageInfo>

#include <functional>
#include <vector>

namespace {

#ifdef Q_OS_WIN
const char* const kGameSuffix = "windows-x86.zip";
const char* const kFfmpegRepo = "GyanD/codexffmpeg";
const char* const kFfmpegSuffix = "-essentials_build.zip";
const char* const kExe = ".exe";
#else
const char* const kGameSuffix = "linux-x86.tar.gz";
const char* const kFfmpegRepo = "BtbN/FFmpeg-Builds";
const char* const kFfmpegSuffix = "-latest-linux64-gpl-7.1.tar.xz";
const char* const kExe = "";
#endif

const char* const kGameRepo = "ecruells/resident-evil-pc-decomp";

std::string utf8(const QString& s) { return s.toUtf8().toStdString(); }

// Unpacks a .zip, or a tarball without its top folder, into `dest`.
bool unpack(const QString& archive, const QString& dest, QString* error) {
    if (archive.endsWith(".zip")) {
        re1::Progress quiet;
        std::string err;
        if (re1::extractZip(utf8(archive), "", utf8(dest), quiet, &err)) return true;
        *error = QString::fromStdString(err);
        return false;
    }
    QDir().mkpath(dest);
    QProcess tar;
    tar.start("tar", {"-xf", archive, "-C", dest, "--strip-components=1"});
    if (tar.waitForFinished(-1) && tar.exitCode() == 0) return true;
    *error = "cannot unpack " + QFileInfo(archive).fileName() + ": " +
             QString::fromUtf8(tar.readAllStandardError()).trimmed();
    return false;
}

bool replaceFile(const QString& from, const QString& to) {
    // A running or locked file cannot be overwritten on Windows; say so instead
    // of leaving half an update.
    if (QFile::exists(to) && !QFile::remove(to)) return false;
    return QFile::copy(from, to);
}

bool downloadFfmpeg(const std::function<bool(double, const QString&)>& progress, QString* error) {
    const net::Asset a = net::latestAsset(kFfmpegRepo, kFfmpegSuffix, error);
    if (!a.valid()) return false;
    const QString file = paths::dataDir() + "/" + a.name;
    if (!net::download(a, file, [&](qint64 d, qint64 t) {
            return progress(t > 0 ? 0.9 * d / t : 0, "Downloading ffmpeg");
        }, error))
        return false;
    const QString tmp = paths::dataDir() + "/ffmpeg.new";
    QDir(tmp).removeRecursively();
    progress(0.9, "Unpacking ffmpeg");
    const bool ok = unpack(file, tmp, error);
    QFile::remove(file);
    if (!ok) return false;
    const QString bin = paths::dataDir() + "/ffmpeg";
    QDir().mkpath(bin);
    int found = 0;
    QDirIterator it(tmp, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QFileInfo f(it.next());
        if (f.fileName() != QString("ffmpeg") + kExe && f.fileName() != QString("ffprobe") + kExe)
            continue;
        if (!replaceFile(f.filePath(), bin + "/" + f.fileName())) {
            *error = "cannot write " + bin + "/" + f.fileName();
            return false;
        }
        QFile::setPermissions(bin + "/" + f.fileName(),
                              QFile::permissions(bin + "/" + f.fileName()) | QFile::ExeOwner |
                                  QFile::ExeUser);
        ++found;
    }
    QDir(tmp).removeRecursively();
    if (found >= 2) return true;
    *error = "the ffmpeg download has no ffmpeg in it";
    return false;
}

}  // namespace

QString findFfmpeg(const QString& configured, QString* why) {
    QStringList candidates;
    if (!configured.isEmpty()) candidates << configured;
    candidates << paths::dataDir() + "/ffmpeg/ffmpeg" + kExe;
    const QString onPath = QStandardPaths::findExecutable("ffmpeg");
    if (!onPath.isEmpty()) candidates << onPath;
    if (why) *why = "ffmpeg was not found";
    for (const QString& c : candidates) {
        if (!QFileInfo(c).isFile()) continue;
        QProcess p;
        p.start(c, {"-hide_banner", "-encoders"});
        if (!p.waitForFinished(15000)) continue;
        const QByteArray out = p.readAllStandardOutput();
        QStringList missing;
        for (const char* e : {"libx264", "libvorbis", "libwebp", " aac "})
            if (!out.contains(e)) missing << QString(e).trimmed();
        if (missing.isEmpty()) return QDir::cleanPath(c);
        if (why) *why = QDir::toNativeSeparators(c) + " lacks " + missing.join(", ");
    }
    return {};
}

bool installGameBuild(const QString& target, const QString& localBuild,
                      const std::function<bool(double, const QString&)>& progress,
                      QString* error) {
    if (!QDir().mkpath(target)) {
        *error = "cannot create " + target;
        return false;
    }
    const QString exe = paths::gameExe(target);
    QString version;
    if (!localBuild.isEmpty()) {
        progress(0.5, "Copying the local build");
        if (!replaceFile(localBuild, target + "/" + QFileInfo(localBuild).fileName())) {
            *error = "cannot replace " + exe + " (is the game running?)";
            return false;
        }
        version = "local";
    } else {
        const net::Asset a = net::latestAsset(kGameRepo, kGameSuffix, error);
        if (!a.valid()) return false;
        const QString file = paths::dataDir() + "/" + a.name;
        if (!net::download(a, file, [&](qint64 d, qint64 t) {
                return progress(t > 0 ? 0.9 * d / t : 0, "Downloading the game " + a.version);
            }, error))
            return false;
        progress(0.9, "Unpacking the game");
        const QString tmp = paths::dataDir() + "/game.new";
        QDir(tmp).removeRecursively();
        const bool ok = unpack(file, tmp, error);
        QFile::remove(file);
        if (!ok) return false;
        QDirIterator it(tmp, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            const QString from = it.next();
            const QString rel = QDir(tmp).relativeFilePath(from);
            const QString to = target + "/" + rel;
            if (rel == "config.ini" && QFile::exists(to)) continue;   // the player's
            QDir().mkpath(QFileInfo(to).absolutePath());
            if (!replaceFile(from, to)) {
                *error = "cannot replace " + to + " (is the game running?)";
                return false;
            }
        }
        QDir(tmp).removeRecursively();
        version = a.version;
    }
    QSaveFile info(target + "/launcher.json");
    if (info.open(QIODevice::WriteOnly)) {
        info.write(QJsonDocument(QJsonObject{{"gameVersion", version}}).toJson());
        info.commit();
    }
    return true;
}

Installer::Installer(QObject* parent) : QObject(parent) {}

Installer::~Installer() {
    m_cancel = true;
    if (m_thread) m_thread->wait();
}

void Installer::start(const InstallPlan& plan) {
    if (m_thread) return;
    m_cancel = false;
    m_thread = QThread::create([this, plan] { run(plan); });
    connect(m_thread, &QThread::finished, this, [this] {
        m_thread->deleteLater();
        m_thread = nullptr;
        emit finished(m_error, m_done);
    });
    m_thread->start();
}

void Installer::run(const InstallPlan& p) {
    struct Task {
        QString name;
        double weight;   // roughly how long it takes, relative to the others
        std::function<bool(const re1::Progress&, std::string*)> work;
    };
    std::vector<Task> tasks;
    re1::ImportTarget target;
    target.root = utf8(p.target);
    target.formats = p.formats;

    double base = 0, weight = 1, total = 0;
    QString task;
    double phaseStart = 0, phaseEnd = 0;
    std::string phase;

    // The imports report a phase at a time and never how many there will be:
    // each new one gets a third of what is left of the task's share.
    re1::Progress progress;
    progress.log = [this](const std::string& s) { emit logged(QString::fromUtf8(s.c_str())); };
    progress.cancelled = [this] { return m_cancel.load(); };
    progress.step = [&](int d, int t, const std::string& label) {
        if (label != phase && d <= 0) {
            phase = label;
            phaseStart = phaseEnd;
            phaseEnd = phaseStart + (1.0 - phaseStart) * 0.33;
        }
        const double in = t > 0 ? double(d) / t : 0;
        const double part = phaseStart + (phaseEnd - phaseStart) * std::min(1.0, in);
        emit progressed((base + weight * part) / total, task, QString::fromUtf8(label.c_str()));
    };
    auto fraction = [&](double f, const QString& label) {
        emit progressed((base + weight * f) / total, task, label);
        return !m_cancel.load();
    };
    auto qtWork = [&](std::function<bool(QString*)> f) {
        return [f](const re1::Progress&, std::string* err) {
            QString e;
            const bool ok = f(&e);
            *err = utf8(e);
            return ok;
        };
    };

    if (p.downloadFfmpeg)
        tasks.push_back({"ffmpeg", 20, qtWork([&](QString* e) {
                             if (!downloadFfmpeg(fraction, e)) return false;
                             target.formats.ffmpeg = utf8(findFfmpeg({}, e));
                             return !target.formats.ffmpeg.empty();
                         })});
    if (p.installGame)
        tasks.push_back({"Game", 5, qtWork([&](QString* e) {
                             return installGameBuild(p.target, p.localBuild, fraction, e);
                         })});
    if (!p.icon.isEmpty())
        tasks.push_back({"Icon", 1, qtWork([&](QString* e) {
                             QDir().mkpath(p.target);
                             QSaveFile f(paths::gameIcon(p.target));
                             if (f.open(QIODevice::WriteOnly) &&
                                 f.write(p.icon) == p.icon.size() && f.commit())
                                 return true;
                             *e = "cannot write " + f.fileName() + ": " + f.errorString();
                             return false;
                         })});
    if (!p.baseSource.isEmpty())
        tasks.push_back({"Base game", 60, [&](const re1::Progress& pr, std::string* e) {
                             return re1::importBase(utf8(p.baseSource), target, pr, e);
                         }});
    if (!p.dc.image.empty())
        tasks.push_back({"Director's Cut", p.dc.movies ? 160.0 : 90.0,
                         [&](const re1::Progress& pr, std::string* e) {
                             return re1::importDirectorsCut(p.dc, target, pr, e);
                         }});
    if (!p.dualShock.image.empty())
        tasks.push_back({"Dual Shock Ver.", p.dualShock.movies ? 100.0 : 30.0,
                         [&](const re1::Progress& pr, std::string* e) {
                             return re1::importDualShock(p.dualShock, target, pr, e);
                         }});
    if (!p.saturn.image.empty())
        tasks.push_back({"Sega Saturn", p.saturn.music ? 70.0 : 25.0,
                         [&](const re1::Progress& pr, std::string* e) {
                             return re1::importSaturn(p.saturn, target, pr, e);
                         }});
    for (const QString& l : p.languages)
        tasks.push_back({"Language", 15, [&, l](const re1::Progress& pr, std::string* e) {
                             return re1::importLanguage(utf8(l), target, pr, e);
                         }});
    if (p.hdSelected)
        tasks.push_back({"HD pack", 80, [&](const re1::Progress& pr, std::string* e) {
                             return re1::importHd(p.hd, target, pr, e);
                         }});

    for (const Task& t : tasks) total += t.weight;
    QStringList done;
    QString error;
    for (const Task& t : tasks) {
        task = t.name;
        weight = t.weight;
        phase.clear();
        phaseStart = phaseEnd = 0;
        emit logged("== " + task);
        emit progressed(base / total, task, "");
        std::string err;
        bool ok = false;
        try {
            ok = t.work(progress, &err);
        } catch (const std::exception& e) {
            err = e.what();
        }
        if (m_cancel) {
            error = "cancelled";
            break;
        }
        if (!ok) {
            error = task + ": " + QString::fromUtf8(err.c_str());
            emit logged("ERROR " + error);
            break;
        }
        base += t.weight;
        done << t.name;
    }
    if (error.isEmpty()) emit progressed(1.0, "", "");
    m_error = error;
    m_done = done;
}
