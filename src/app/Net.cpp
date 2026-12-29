#include "Net.h"

#include <QCryptographicHash>
#include <QEventLoop>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QRegularExpression>
#include <QTimer>
#include <QVersionNumber>

#include <memory>

namespace net {
namespace {

QNetworkRequest request(const QString& url) {
    QNetworkRequest r{QUrl(url)};
    r.setHeader(QNetworkRequest::UserAgentHeader, "resident-evil-decomp-launcher");
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
                   QNetworkRequest::NoLessSafeRedirectPolicy);
    r.setTransferTimeout(30000);
    return r;
}

QString describe(QNetworkReply* r) {
    const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (code == 404) return "not published yet";
    if (code == 403 || code == 429) return "GitHub is limiting requests; try again in an hour";
    return r->errorString();
}

}  // namespace

QByteArray get(const QString& url, QString* error) {
    QNetworkAccessManager nam;
    std::unique_ptr<QNetworkReply> r(nam.get(request(url)));
    QEventLoop loop;
    QObject::connect(r.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    if (r->error() != QNetworkReply::NoError) {
        if (error) *error = describe(r.get());
        return {};
    }
    return r->readAll();
}

Asset latestAsset(const QString& repository, const QString& suffix, QString* error) {
    Asset a;
    QString why;
    const QByteArray body =
        get("https://api.github.com/repos/" + repository + "/releases/latest", &why);
    if (body.isEmpty()) {
        if (error) *error = repository + ": " + why;
        return a;
    }
    const QJsonObject release = QJsonDocument::fromJson(body).object();
    static const QRegularExpression kVersion("(\\d+(?:\\.\\d+)+)$");
    const auto m = kVersion.match(release["tag_name"].toString());
    a.version = m.hasMatch() ? m.captured(1) : release["tag_name"].toString();
    for (const auto& v : release["assets"].toArray()) {
        const QJsonObject o = v.toObject();
        if (!o["name"].toString().endsWith(suffix)) continue;
        a.name = o["name"].toString();
        a.url = o["browser_download_url"].toString();
        a.size = o["size"].toInteger();
        const QString digest = o["digest"].toString();
        if (digest.startsWith("sha256:")) a.sha256 = digest.mid(7).toLatin1().toLower();
        break;
    }
    if (!a.valid() && error)
        *error = repository + " " + a.version + " has no file for this system";
    return a;
}

bool download(const Asset& asset, const QString& path, const Progress& progress, QString* error) {
    QFile out(path + ".part");
    if (!out.open(QIODevice::WriteOnly)) {
        if (error) *error = "cannot write " + path;
        return false;
    }
    QNetworkAccessManager nam;
    QCryptographicHash hash(QCryptographicHash::Sha256);
    std::unique_ptr<QNetworkReply> r(nam.get(request(asset.url)));
    QEventLoop loop;
    bool stopped = false, diskFull = false;
    QObject::connect(r.get(), &QNetworkReply::readyRead, [&] {
        const QByteArray chunk = r->readAll();
        hash.addData(chunk);
        if (out.write(chunk) != chunk.size()) {
            diskFull = true;
            r->abort();
        }
    });
    QObject::connect(r.get(), &QNetworkReply::downloadProgress, [&](qint64 done, qint64 total) {
        if (progress && !progress(done, total > 0 ? total : asset.size)) {
            stopped = true;
            r->abort();
        }
    });
    QObject::connect(r.get(), &QNetworkReply::finished, &loop, &QEventLoop::quit);
    loop.exec();
    out.close();
    QString why;
    if (stopped) why = "cancelled";
    else if (diskFull) why = "cannot write " + path + " (is the disk full?)";
    else if (r->error() != QNetworkReply::NoError) why = asset.name + ": " + describe(r.get());
    else if (!asset.sha256.isEmpty() && hash.result().toHex() != asset.sha256)
        why = asset.name + " was damaged on the way; try again";
    if (!why.isEmpty()) {
        out.remove();
        if (error) *error = why;
        return false;
    }
    QFile::remove(path);
    return out.rename(path);
}

int compareVersions(const QString& a, const QString& b) {
    return QVersionNumber::compare(QVersionNumber::fromString(a), QVersionNumber::fromString(b));
}

}  // namespace net
