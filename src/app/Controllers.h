#pragma once
// The settings page's controller half: the pads connected, and each kind's
// buttons in the game's controller.ini (shared/system/ControllerDefs.h).

#include "core/PadReader.h"

#include <QAbstractNativeEventFilter>
#include <QObject>
#include <QTimer>
#include <QVariantList>

class Game;

class Controllers : public QObject, QAbstractNativeEventFilter {
    Q_OBJECT
    // The page is being shown: look for pads.
    Q_PROPERTY(bool active READ active WRITE setActive NOTIFY changed)
    // A button list is open: `pressed` tells what the pad does.
    Q_PROPERTY(bool listening READ listening WRITE setListening NOTIFY changed)
    Q_PROPERTY(QString connected READ connected NOTIFY changed)      // names, "" without one
    Q_PROPERTY(QVariantList types READ types CONSTANT)               // {id, name}
    Q_PROPERTY(int type READ type WRITE setType NOTIFY changed)      // the kind being edited
    Q_PROPERTY(QVariantList buttons READ buttons NOTIFY changed)     // {id, name}, of that kind
    Q_PROPERTY(QVariantList bindings READ bindings NOTIFY changed)   // {label, text, examine}
public:
    explicit Controllers(Game* game, QObject* parent = nullptr);
    ~Controllers() override;

    bool active() const { return m_active; }
    void setActive(bool on);
    bool listening() const { return m_listening; }
    void setListening(bool on);
    QString connected() const;
    QVariantList types() const;
    int type() const { return m_type; }
    void setType(int type);
    QVariantList buttons() const;
    QVariantList bindings() const;

    Q_INVOKABLE void bind(int function, int button);   // button -1 = none
    Q_INVOKABLE void reset();

signals:
    void changed();
    void pressed(int button);

private:
    bool nativeEventFilter(const QByteArray& type, void* message, qintptr* result) override;
    QString path() const;
    QByteArray text() const;
    void load();
    template <class F> void edit(F change);
    void look();
    void poll();

    Game* m_game;
    re1::PadReader m_reader;
    std::vector<re1::Pad> m_pads;     // `type` as controller.ini has it
    padcfg::Config m_config;
    QTimer m_look, m_poll;
    bool m_active = false, m_listening = false, m_deviceChange = false;
    unsigned m_held = 0;
    int m_type = padcfg::XBOX;
};
