#pragma once
// Updates: of the launcher itself, and whether there is a newer game build.
//
// An installed copy runs the new setup silently. A portable one unpacks the new
// version beside itself and starts it with --apply-update; that waits for this
// process to end, copies itself over the old files and starts them.

#include "Game.h"
#include "Net.h"

#include <QObject>

class Updater : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(bool portable READ portable CONSTANT)
    Q_PROPERTY(QString latest READ latest NOTIFY changed)
    Q_PROPERTY(bool available READ available NOTIFY changed)
    Q_PROPERTY(QString gameLatest READ gameLatest NOTIFY changed)
    Q_PROPERTY(bool gameAvailable READ gameAvailable NOTIFY changed)
    Q_PROPERTY(bool busy MEMBER m_busy NOTIFY changed)
    Q_PROPERTY(double progress MEMBER m_progress NOTIFY changed)
    Q_PROPERTY(QString message MEMBER m_message NOTIFY changed)
public:
    Updater(Game* game, QObject* parent = nullptr);

    QString version() const;
    bool portable() const;
    QString latest() const { return m_self.version; }
    bool available() const;
    QString gameLatest() const { return m_gameLatest; }
    bool gameAvailable() const;

    Q_INVOKABLE void check(bool quiet);
    Q_INVOKABLE void install();

    // The --apply-update side; returns the process's exit code.
    static int applyUpdate(const QString& target, qint64 pid);

signals:
    void changed();

private:
    Game* m_game;
    net::Asset m_self;
    QString m_gameLatest, m_message;
    bool m_busy = false;
    double m_progress = 0;
};
