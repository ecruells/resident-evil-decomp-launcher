#pragma once
// Runs an installation on its own thread: a list of tasks, one after another,
// with one progress value over all of them. A task that fails stops the run;
// what was finished before it stays and is reported.

#include "core/Import.h"

#include <QByteArray>
#include <QList>
#include <QObject>
#include <QStringList>
#include <QThread>

#include <atomic>
#include <functional>

struct InstallPlan {
    QString target;
    re1::ImportFormats formats;
    bool downloadFfmpeg = false;
    bool installGame = false;
    QString localBuild;          // a residentevil executable instead of the download
    QByteArray icon;             // icon.ico for the game's window, empty = leave it

    QString baseSource;
    re1::DcImportOptions dc;          // .image empty = skip, likewise below
    re1::DualShockImportOptions dualShock;
    re1::SaturnImportOptions saturn;
    re1::HdImportOptions hd;
    bool hdSelected = false;
    QStringList languages;
};

class Installer : public QObject {
    Q_OBJECT
public:
    explicit Installer(QObject* parent = nullptr);
    ~Installer() override;

    bool running() const { return m_thread != nullptr; }
    void start(const InstallPlan& plan);
    void cancel() { m_cancel = true; }

signals:
    // The first two come from the worker thread, queued to the receiver's.
    void progressed(double overall, const QString& task, const QString& detail);
    void logged(const QString& line);
    // `error` empty = everything done; `done` = the finished tasks' names.
    void finished(const QString& error, const QStringList& done);

private:
    void run(const InstallPlan& plan);

    QThread* m_thread = nullptr;
    std::atomic<bool> m_cancel{false};
    // Written by the worker, read once it has ended.
    QString m_error;
    QStringList m_done;
};

// Where ffmpeg is: the configured path, the launcher's own copy, or PATH. ""
// when there is none that can do the conversions; `why` says what is wrong.
QString findFfmpeg(const QString& configured, QString* why = nullptr);

// Downloads and unpacks the latest game build into `target` (or copies
// `localBuild`), keeping an existing config.ini.
bool installGameBuild(const QString& target, const QString& localBuild,
                      const std::function<bool(double, const QString&)>& progress, QString* error);
