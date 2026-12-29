#include "Paths.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QStandardPaths>

namespace paths {

static QString appDir() {
    // An AppImage runs from a read-only mount; its own folder is where the file is.
    const QByteArray image = qgetenv("APPIMAGE");
    if (!image.isEmpty()) return QFileInfo(QFile::decodeName(image)).absolutePath();
    return QCoreApplication::applicationDirPath();
}

bool portable() {
    static const bool yes = QFile::exists(appDir() + "/portable.txt");
    return yes;
}

QString dataDir() {
    static const QString dir = [] {
        const QString d = portable() ? appDir() + "/data"
                                     : QStandardPaths::writableLocation(
                                           QStandardPaths::AppLocalDataLocation);
        QDir().mkpath(d);
        return d;
    }();
    return dir;
}

QString defaultInstallDir() {
    return portable() ? appDir() + "/game"
                      : QStandardPaths::writableLocation(QStandardPaths::HomeLocation) +
                            "/Resident Evil Decomp";
}

QString gameExe(const QString& installDir) {
#ifdef Q_OS_WIN
    return installDir + "/residentevil.exe";
#else
    // The bundle's launcher script sets up its libraries.
    const QString script = installDir + "/residentevil.sh";
    return QFile::exists(script) ? script : installDir + "/residentevil";
#endif
}

QString gameIcon(const QString& installDir) { return installDir + "/icon.ico"; }

}  // namespace paths
