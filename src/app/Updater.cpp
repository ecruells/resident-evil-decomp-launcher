#include "Updater.h"

#include "Installer.h"
#include "Paths.h"
#include "core/Zip.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QPointer>
#include <QProcess>
#include <QThreadPool>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

namespace {

const char* const kSelfRepo = "ecruells/resident-evil-decomp-launcher";
const char* const kGameRepo = "ecruells/resident-evil-pc-decomp";
#ifdef Q_OS_WIN
const char* const kGameSuffix = "windows-x86.zip";
#else
const char* const kGameSuffix = "linux-x86.tar.gz";
#endif

QString selfSuffix() {
#ifdef Q_OS_WIN
    return paths::portable() ? "windows-x64-portable.zip" : "windows-x64-setup.exe";
#else
    return "linux-x86_64.AppImage";
#endif
}

}  // namespace

Updater::Updater(Game* game, QObject* parent) : QObject(parent), m_game(game) {
    connect(game, &Game::changed, this, &Updater::changed);
    // What a finished portable update left behind.
    QDir(paths::dataDir() + "/update").removeRecursively();
}

QString Updater::version() const { return QCoreApplication::applicationVersion(); }
bool Updater::portable() const { return paths::portable(); }

bool Updater::available() const {
    return m_self.valid() && net::compareVersions(m_self.version, version()) > 0;
}

bool Updater::gameAvailable() const {
    const QString have = m_game->version();
    if (m_gameLatest.isEmpty() || !m_game->hasBuild() || have == "local") return false;
    return have == "unknown" || net::compareVersions(m_gameLatest, have) > 0;
}

void Updater::check(bool quiet) {
    if (m_busy) return;
    m_busy = true;
    m_message.clear();
    emit changed();
    QPointer<Updater> self(this);
    QThreadPool::globalInstance()->start([self, quiet] {
        QString e1, e2;
        const net::Asset own = net::latestAsset(kSelfRepo, selfSuffix(), &e1);
        const net::Asset game = net::latestAsset(kGameRepo, kGameSuffix, &e2);
        QMetaObject::invokeMethod(qApp, [=] {
            if (!self) return;
            self->m_busy = false;
            self->m_self = own;
            self->m_gameLatest = game.version;
            if (!quiet) {
                if (self->available()) self->m_message = "Version " + own.version + " is available.";
                else if (own.valid()) self->m_message = "The launcher is up to date.";
                else self->m_message = "Could not check for updates: " + e1;
            }
            emit self->changed();
        });
    });
}

void Updater::install() {
    if (m_busy || !available()) return;
    m_busy = true;
    m_progress = 0;
    emit changed();
    QPointer<Updater> self(this);
    const net::Asset a = m_self;
    QThreadPool::globalInstance()->start([self, a] {
        const QString dir = paths::dataDir() + "/update";
        QDir().mkpath(dir);
        const QString file = dir + "/" + a.name;
        QString error;
        bool ok = net::download(a, file, [self](qint64 d, qint64 t) {
            QMetaObject::invokeMethod(qApp, [self, d, t] {
                if (!self || t <= 0) return;
                self->m_progress = double(d) / t;
                emit self->changed();
            });
            return true;
        }, &error);
        const QString fresh = dir + "/new";
        if (ok && file.endsWith(".zip")) {
            re1::Progress quiet;
            std::string err;
            ok = re1::extractZip(file.toUtf8().toStdString(), "", fresh.toUtf8().toStdString(),
                                 quiet, &err);
            error = QString::fromUtf8(err.c_str());
        }
        QMetaObject::invokeMethod(qApp, [=]() mutable {
            if (!self) return;
            self->m_busy = false;
            if (ok) {
                const QString exeName = QFileInfo(QCoreApplication::applicationFilePath()).fileName();
                if (file.endsWith(".exe")) {
                    ok = QProcess::startDetached(file, {"/SILENT", "/NORESTART", "/RELAUNCH"});
                } else if (file.endsWith(".zip")) {
                    ok = QProcess::startDetached(
                        fresh + "/" + exeName,
                        {"--apply-update", QCoreApplication::applicationDirPath(),
                         QString::number(QCoreApplication::applicationPid())});
                } else {
                    // The running AppImage stays open by its inode; its name can go.
                    const QString image = QFile::decodeName(qgetenv("APPIMAGE"));
                    QFile::setPermissions(file, QFile::permissions(file) | QFile::ExeOwner |
                                                    QFile::ExeUser | QFile::ExeGroup |
                                                    QFile::ExeOther);
                    ok = !image.isEmpty() && QFile::remove(image) && QFile::rename(file, image) &&
                         QProcess::startDetached(image, {});
                }
                if (ok) {
                    QCoreApplication::quit();
                    return;
                }
                error = "the new version could not be started";
            }
            self->m_message = "The update failed: " + error;
            emit self->changed();
        });
    });
}

int Updater::applyUpdate(const QString& target, qint64 pid) {
#ifdef Q_OS_WIN
    if (HANDLE h = OpenProcess(SYNCHRONIZE, FALSE, DWORD(pid))) {
        WaitForSingleObject(h, 30000);
        CloseHandle(h);
    }
#else
    Q_UNUSED(pid);
#endif
    const QString from = QCoreApplication::applicationDirPath();
    if (QDir(target) == QDir(from) || !QFile::exists(target + "/portable.txt")) return 1;
    bool ok = true;
    QDirIterator it(from, QDir::Files, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        const QString file = it.next();
        const QString to = target + "/" + QDir(from).relativeFilePath(file);
        QDir().mkpath(QFileInfo(to).absolutePath());
        // The old file only goes when the new one can take its place.
        const QString old = to + ".old";
        QFile::remove(old);
        const bool had = QFile::exists(to);
        if (had && !QFile::rename(to, old)) {
            ok = false;
            continue;
        }
        if (QFile::copy(file, to)) {
            QFile::remove(old);
        } else {
            if (had) QFile::rename(old, to);
            ok = false;
        }
    }
    QProcess::startDetached(
        target + "/" + QFileInfo(QCoreApplication::applicationFilePath()).fileName(), {});
    return ok ? 0 : 1;
}
