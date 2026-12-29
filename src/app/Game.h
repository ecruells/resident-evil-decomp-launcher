#pragma once
// The installed game: what is there, its settings, and starting it.

#include "IniFile.h"

#include <QObject>
#include <QVariantList>
#include <QtQml/qqmlregistration.h>

#include <cstdint>
#include <vector>

class Game : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString installDir READ installDir WRITE setInstallDir NOTIFY changed)
    Q_PROPERTY(bool installed READ installed NOTIFY changed)      // build + base assets
    Q_PROPERTY(bool hasBuild READ hasBuild NOTIFY changed)
    Q_PROPERTY(bool hasBase READ hasBase NOTIFY changed)
    // False when the installed build is older than the asset layout.
    Q_PROPERTY(bool buildCompatible READ buildCompatible NOTIFY changed)
    // False when it predates controller.ini and keeps its own gamepad layout.
    Q_PROPERTY(bool readsControllers READ readsControllers NOTIFY changed)
    Q_PROPERTY(QString version READ version NOTIFY changed)
    Q_PROPERTY(QVariantList modes READ modes NOTIFY changed)      // {id, line, japanese}
    Q_PROPERTY(QString mode READ mode WRITE setMode NOTIFY changed)
    Q_PROPERTY(QVariantList languages READ languages NOTIFY changed)   // {id, name, japanese}
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
    Q_PROPERTY(bool japanese READ japanese NOTIFY changed)
    Q_PROPERTY(QVariantList features READ features NOTIFY changed)
    Q_PROPERTY(QVariantList soundtracks READ soundtracks NOTIFY changed)
    Q_PROPERTY(QVariantList resolutions READ resolutions CONSTANT)
    Q_PROPERTY(QVariantMap bonus READ bonus NOTIFY changed)
    Q_PROPERTY(bool canRebindKeys READ canRebindKeys CONSTANT)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
public:
    explicit Game(QObject* parent = nullptr);
    ~Game() override;

    QString installDir() const { return m_dir; }
    void setInstallDir(const QString& dir);
    bool installed() const { return hasBuild() && hasBase(); }
    bool hasBuild() const;
    bool hasBase() const;
    bool buildCompatible() const;
    bool readsControllers() const { return buildCompatible(), m_readsControllers; }
    QString version() const;
    QVariantList modes() const;
    QString mode() const { return m_ini.value("Game", "Mode", "OG").toUpper(); }
    void setMode(const QString& id) { setSetting("Game", "Mode", id); }
    QVariantList languages() const;
    QString language() const;
    void setLanguage(const QString& id);
    bool japanese() const;
    QVariantList features() const;
    QVariantList soundtracks() const;
    QVariantList resolutions() const;
    QVariantMap bonus() const;
    QByteArray bonusFile() const;   // bonus.dat, empty when nothing was earned
    bool canRebindKeys() const;
    bool running() const { return m_running; }

    // Read everything again: the game edits its files too.
    Q_INVOKABLE void refresh();
    // "" on success, else what went wrong.
    Q_INVOKABLE QString play(const QString& mode);
    // The game's own menu sound, once its sounds are installed; else silence.
    Q_INVOKABLE void playSelectSound();
    Q_INVOKABLE QString setting(const QString& section, const QString& key,
                                const QString& fallback) const {
        return m_ini.value(section, key, fallback);
    }
    Q_INVOKABLE void setSetting(const QString& section, const QString& key, const QString& value);
    Q_INVOKABLE bool feature(const QString& id) const;   // installed?

    // The functions of the game's keyboard page: {label, keys, examine}.
    Q_INVOKABLE QVariantList keyBindings() const;
    // `nativeKey` is the key's Windows virtual-key code; false when the game
    // cannot use it.
    Q_INVOKABLE bool bindKey(int function, int nativeKey);
    Q_INVOKABLE void resetKeys();
    Q_INVOKABLE void setBonusWeapon(int weapon, bool on);
    Q_INVOKABLE void openFolder() const;

signals:
    void changed();
    void runningChanged();

private:
    QString bio(const QString& rel = {}) const { return m_dir + "/BIO/" + rel; }
    bool has(const QString& rel) const;
    QString saveDir() const;
    QByteArray keyTable() const;
    void writeKeys(const QByteArray& table);

    QString m_dir;
    IniFile m_ini;
    bool m_running = false;
    std::vector<uint8_t> m_sound;   // the WAV being played: Windows reads it from here
    mutable QString m_checkedExe;
    mutable qint64 m_checkedStamp = 0;
    mutable bool m_compatible = false, m_readsControllers = false;
};
