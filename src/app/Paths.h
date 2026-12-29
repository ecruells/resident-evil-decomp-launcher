#pragma once
// Where the launcher keeps its own files. A portable copy - one with a
// portable.txt beside the executable - keeps everything in its folder.

#include <QString>

namespace paths {

bool portable();
QString dataDir();              // settings, ffmpeg, downloads
QString defaultInstallDir();    // the game folder offered first
QString gameExe(const QString& installDir);
QString gameIcon(const QString& installDir);   // what the game loads for its window

}  // namespace paths
