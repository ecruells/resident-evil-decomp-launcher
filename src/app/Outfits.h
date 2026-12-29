#pragma once
// The outfit manager: what is in the installation's outfit folders
// (core/Outfits.h), which one each character wears, adding and removing. And
// ModelView, the item that draws a model the way the game does.

#include "Game.h"
#include "core/PlayerModel.h"

#include <QImage>
#include <QObject>
#include <QQuickPaintedItem>
#include <QTimer>
#include <QVariantList>

class Outfits : public QObject {
    Q_OBJECT
    // {name, selected, outfits: [{id, name, model, skin, locked, release}]}; the
    // first outfit is "default", drawn as the stock model. `locked` says what
    // unlocks it, "" when it can be worn; only one that is not a `release`'s
    // can be removed.
    Q_PROPERTY(QVariantList characters READ characters NOTIFY changed)
public:
    explicit Outfits(Game* game, QObject* parent = nullptr);

    QVariantList characters() const { return m_characters; }

    // Reads the folders again, putting back any release's outfit that is missing.
    Q_INVOKABLE void reload();
    Q_INVOKABLE void wear(int character, const QString& id);
    // Reads a model to add: {error, name, model}. add() then adds it, under the
    // name the player gave, and returns {error, id}.
    Q_INVOKABLE QVariantMap open(int character, const QUrl& file);
    Q_INVOKABLE QVariantMap add(int character, const QString& name);
    Q_INVOKABLE QString remove(int character, const QString& id);   // "" or the error

signals:
    void changed();

private:
    QString selected(int character) const;

    Game* m_game;
    QVariantList m_characters;
    std::vector<uint8_t> m_opened;
};

class ModelView : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(QString model MEMBER m_file WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(QString skin MEMBER m_skin WRITE setSkin NOTIFY modelChanged)   // .webp or ""
    // Turns, 0 = from the front.
    Q_PROPERTY(double yaw MEMBER m_yaw WRITE setYaw NOTIFY yawChanged)
    // Breathes and turns; otherwise a still picture.
    Q_PROPERTY(bool alive MEMBER m_alive WRITE setAlive NOTIFY aliveChanged)
    Q_PROPERTY(bool held MEMBER m_held NOTIFY aliveChanged)    // being turned by hand
public:
    explicit ModelView(QQuickItem* parent = nullptr);
    void paint(QPainter* painter) override;
    void setModel(const QString& file);
    void setSkin(const QString& file);
    void setYaw(double yaw);
    void setAlive(bool on);

signals:
    void modelChanged();
    void yawChanged();
    void aliveChanged();

private:
    void load();

    QString m_file, m_skin;
    double m_yaw = 0;
    bool m_alive = false, m_held = false, m_stale = true;
    int m_tick = 0;
    QTimer m_timer;
    re1::PlayerModel m_model;
    std::vector<uint32_t> m_pixels;
};
