#pragma once
// The setup wizard: what the player picked in each step, checked as they pick
// it, and the installation it adds up to. Nothing is written before start().

#include "Game.h"
#include "Installer.h"
#include "core/GameIcon.h"
#include "core/Identify.h"

#include <QObject>
#include <QStringListModel>
#include <QtQml/qqmlregistration.h>

// One file or folder the player can pick, and what it turned out to be.
class Source : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY changed)
    Q_PROPERTY(QString state READ state NOTIFY changed)       // "", checking, ok, error
    Q_PROPERTY(QString title READ title NOTIFY changed)       // what it is
    Q_PROPERTY(QString message READ message NOTIFY changed)   // error, or a warning when ok
    Q_PROPERTY(bool dualShock READ dualShock NOTIFY changed)
    Q_PROPERTY(bool ok READ ok NOTIFY changed)
public:
    enum Kind { Base, DirectorsCut, DualShockVer, Saturn, Language, HdZip, HdHires, HdMovie, HdDc,
                LocalBuild };
    Source(Kind kind, QObject* parent) : QObject(parent), m_kind(kind) {}

    QString path() const { return m_path; }
    void setPath(const QString& pathOrUrl);
    QString state() const { return m_state; }
    QString title() const { return m_title; }
    QString message() const { return m_message; }
    bool ok() const { return m_state == "ok"; }
    bool dualShock() const { return ok() && m_info.edition == re1::Edition::DualShock; }
    const re1::ReleaseInfo& info() const { return m_info; }
    const std::vector<re1::GameIcon>& icons() const { return m_icons; }
    Q_INVOKABLE void clear() { setPath({}); }

signals:
    void changed();

private:
    struct Result {
        QString state, title, message;
        re1::ReleaseInfo info;
        std::vector<re1::GameIcon> icons;
    };
    static Result check(Kind kind, const QString& path);

    Kind m_kind;
    QString m_path, m_state, m_title, m_message;
    re1::ReleaseInfo m_info;
    std::vector<re1::GameIcon> m_icons;
    int m_serial = 0;   // drops the answer for a path that was replaced meanwhile
};

class Setup : public QObject {
    Q_OBJECT
    // Step 1
    Q_PROPERTY(QString installDir READ installDir WRITE setInstallDir NOTIFY changed)
    Q_PROPERTY(QString installDirProblem READ installDirProblem NOTIFY changed)
    Q_PROPERTY(QString ffmpegPath READ ffmpegPath WRITE setFfmpegPath NOTIFY changed)
    Q_PROPERTY(QString ffmpegFound READ ffmpegFound NOTIFY changed)     // "" = none usable
    Q_PROPERTY(QString ffmpegProblem READ ffmpegProblem NOTIFY changed)
    Q_PROPERTY(bool ffmpegDownload MEMBER m_ffmpegDownload NOTIFY changed)
    Q_PROPERTY(bool webp READ webp WRITE setWebp NOTIFY changed)
    Q_PROPERTY(bool ogg READ ogg WRITE setOgg NOTIFY changed)
    Q_PROPERTY(bool updateGame MEMBER m_updateGame NOTIFY changed)
    Q_PROPERTY(Source* localBuild MEMBER m_localBuild CONSTANT)
    // Step 2
    Q_PROPERTY(Source* base MEMBER m_base CONSTANT)
    // Step 3
    Q_PROPERTY(Source* dc MEMBER m_dc CONSTANT)
    Q_PROPERTY(bool dcAudio MEMBER m_dcAudio NOTIFY changed)
    Q_PROPERTY(bool dcMovies MEMBER m_dcMovies NOTIFY changed)
    // Step 4
    Q_PROPERTY(Source* ds MEMBER m_ds CONSTANT)
    Q_PROPERTY(bool dsEnabled MEMBER m_dsEnabled NOTIFY changed)   // with the disc of step 3
    Q_PROPERTY(bool dsMusic MEMBER m_dsMusic NOTIFY changed)
    Q_PROPERTY(bool dsVibration MEMBER m_dsVibration NOTIFY changed)
    Q_PROPERTY(bool dsMovies MEMBER m_dsMovies NOTIFY changed)
    Q_PROPERTY(bool dsWarning MEMBER m_dsWarning NOTIFY changed)
    // Step 5
    Q_PROPERTY(Source* saturn MEMBER m_saturn CONSTANT)
    Q_PROPERTY(bool saturnMusic MEMBER m_saturnMusic NOTIFY changed)
    // Step 7
    Q_PROPERTY(Source* hdZip MEMBER m_hdZip CONSTANT)
    Q_PROPERTY(Source* hdHires MEMBER m_hdHires CONSTANT)
    Q_PROPERTY(Source* hdMovie MEMBER m_hdMovie CONSTANT)
    Q_PROPERTY(Source* hdDc MEMBER m_hdDc CONSTANT)
    Q_PROPERTY(int hdCapcom MEMBER m_hdCapcom NOTIFY changed)
    Q_PROPERTY(int hdDm7 MEMBER m_hdDm7 NOTIFY changed)
    // Languages, any time
    Q_PROPERTY(Source* language MEMBER m_language CONSTANT)

    // The last step: the icons found in the sources, {id, title, note, picture};
    // the installed one comes first and stays unless another is chosen.
    Q_PROPERTY(QVariantList icons READ icons NOTIFY iconsChanged)
    Q_PROPERTY(QString icon READ icon WRITE setIcon NOTIFY iconsChanged)

    Q_PROPERTY(bool generalReady READ generalReady NOTIFY changed)
    Q_PROPERTY(bool baseReady READ baseReady NOTIFY changed)
    Q_PROPERTY(QVariantList summary READ summary NOTIFY changed)   // {title, lines}
    Q_PROPERTY(bool canInstall READ canInstall NOTIFY changed)

    Q_PROPERTY(bool running READ running NOTIFY progressChanged)
    Q_PROPERTY(double progress MEMBER m_progress NOTIFY progressChanged)
    Q_PROPERTY(QString task MEMBER m_task NOTIFY progressChanged)
    Q_PROPERTY(QString detail MEMBER m_detail NOTIFY progressChanged)
    Q_PROPERTY(QString result MEMBER m_result NOTIFY progressChanged)   // "", ok, error, cancelled
    Q_PROPERTY(QString error MEMBER m_error NOTIFY progressChanged)
    Q_PROPERTY(QStringListModel* log MEMBER m_log CONSTANT)
public:
    Setup(Game* game, QObject* parent = nullptr);

    QString installDir() const { return m_game->installDir(); }
    void setInstallDir(const QString& dir);
    QString installDirProblem() const;
    QString ffmpegPath() const { return m_ffmpegPath; }
    void setFfmpegPath(const QString& path);
    QString ffmpegFound() const { return m_ffmpegFound; }
    QString ffmpegProblem() const { return m_ffmpegProblem; }
    bool webp() const { return m_webp; }
    void setWebp(bool on);
    bool ogg() const { return m_ogg; }
    void setOgg(bool on);
    QVariantList icons() const;
    QString icon() const;
    void setIcon(const QString& id);
    bool generalReady() const;
    bool baseReady() const;
    QVariantList summary() const;
    bool canInstall() const;
    bool running() const { return m_installer.running(); }

    Q_INVOKABLE void start();
    Q_INVOKABLE void addLanguage();   // only the language source
    Q_INVOKABLE void updateBuild();   // only the game build
    Q_INVOKABLE void cancel() { m_installer.cancel(); }
    Q_INVOKABLE void acknowledge();   // the result was seen
    Q_INVOKABLE void copyLog() const;

signals:
    void changed();
    void iconsChanged();
    void progressChanged();

private:
    void launch(InstallPlan plan);
    InstallPlan common() const;
    void lookForFfmpeg();
    void findIcons();

    Game* m_game;
    Installer m_installer;
    QStringListModel* m_log;

    QString m_ffmpegPath, m_ffmpegFound, m_ffmpegProblem;
    bool m_ffmpegDownload = false, m_webp = true, m_ogg = true, m_updateGame = true;
    Source *m_localBuild, *m_base, *m_dc, *m_ds, *m_saturn, *m_hdZip, *m_hdHires, *m_hdMovie,
        *m_hdDc, *m_language;
    bool m_dcAudio = true, m_dcMovies = false;
    bool m_dsEnabled = true, m_dsMusic = true, m_dsVibration = true, m_dsMovies = false,
         m_dsWarning = false;
    bool m_saturnMusic = true;
    int m_hdCapcom = 0, m_hdDm7 = 0;

    struct IconChoice {
        QString id, title, note, picture;   // picture: a data: URL
        QByteArray ico;                     // empty for the installed one
        int kind = 0;
    };
    QList<IconChoice> m_icons;
    QString m_icon;   // the player's choice, "" = the first

    double m_progress = 0;
    QString m_task, m_detail, m_result, m_error;
    QStringList m_pendingLog;
    bool m_firstInstall = false;
};
