#pragma once
// Blocking downloads for the installer's worker thread, and what is published
// on GitHub.

#include <QByteArray>
#include <QString>

#include <functional>

namespace net {

using Progress = std::function<bool(qint64 done, qint64 total)>;   // false = stop

// The body of a GET; empty with `error` set on failure.
QByteArray get(const QString& url, QString* error);

struct Asset {
    QString version;   // the release's tag without its prefix: "1.5.0"
    QString name;
    QString url;
    QByteArray sha256;   // hex; empty when GitHub has none for it
    qint64 size = 0;
    bool valid() const { return !url.isEmpty(); }
};

// The file of a repository's latest release whose name ends in `suffix`.
Asset latestAsset(const QString& repository, const QString& suffix, QString* error);

// Downloads and checks an asset. The file only appears when it is complete.
bool download(const Asset& asset, const QString& path, const Progress& progress, QString* error);

// -1, 0, 1 for dotted versions.
int compareVersions(const QString& a, const QString& b);

}  // namespace net
