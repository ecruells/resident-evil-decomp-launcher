#include "Controllers.h"

#include "Game.h"

#include <QCoreApplication>
#include <QFile>
#include <QSaveFile>
#include <QStringList>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

Controllers::Controllers(Game* game, QObject* parent) : QObject(parent), m_game(game) {
    m_look.setInterval(1000);
    m_poll.setInterval(30);
    connect(&m_look, &QTimer::timeout, this, &Controllers::look);
    connect(&m_poll, &QTimer::timeout, this, &Controllers::poll);
    connect(game, &Game::changed, this, [this] { if (m_active) load(); });
    QCoreApplication::instance()->installNativeEventFilter(this);
}

Controllers::~Controllers() { QCoreApplication::instance()->removeNativeEventFilter(this); }

bool Controllers::nativeEventFilter(const QByteArray&, void* message, qintptr*) {
#ifdef Q_OS_WIN
    if (static_cast<MSG*>(message)->message == WM_DEVICECHANGE) m_deviceChange = true;
#else
    Q_UNUSED(message)
#endif
    return false;
}

QString Controllers::path() const { return m_game->installDir() + "/controller.ini"; }

QByteArray Controllers::text() const {
    QFile f(path());
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

// Change the file as it is now: the game writes it too. Creates it.
template <class F>
void Controllers::edit(F change) {
    const QByteArray before = text();
    m_config = padcfg::parse(before.toStdString());
    change(m_config);
    const QByteArray after = QByteArray::fromStdString(padcfg::update(before.toStdString(), m_config));
    if (after != before && m_game->hasBuild()) {
        QSaveFile f(path());
        if (f.open(QIODevice::WriteOnly) && f.write(after) == after.size()) f.commit();
    }
    emit changed();
}

void Controllers::load() { edit([](padcfg::Config&) {}); }

void Controllers::setActive(bool on) {
    if (on == m_active) return;
    m_active = on;
    if (on) {
        m_pads.clear();
        load();
        look();
        m_look.start();
    } else {
        m_look.stop();
        setListening(false);
    }
    emit changed();
}

void Controllers::setListening(bool on) {
    if (on == m_listening) return;
    m_listening = on;
    m_held = ~0u;   // what is down already does not count
    on ? m_poll.start() : m_poll.stop();
    emit changed();
}

void Controllers::look() {
    m_reader.scan(m_deviceChange);
    m_deviceChange = false;
    std::vector<re1::Pad> pads = m_reader.read();
    bool same = pads.size() == m_pads.size(), fresh = false;
    for (size_t i = 0; i < pads.size(); ++i) {
        pads[i].type = m_config.resolve(pads[i].vid, pads[i].pid, pads[i].type);
        same = same && pads[i].vid == m_pads[i].vid && pads[i].pid == m_pads[i].pid &&
               pads[i].type == m_pads[i].type;
        padcfg::Config c = m_config;
        fresh |= c.note(pads[i].vid, pads[i].pid, pads[i].type);
    }
    if (same) return;
    m_pads = pads;
    // The game plays with the first one: show its buttons.
    if (!m_pads.empty()) m_type = m_pads[0].type;
    if (fresh) edit([this](padcfg::Config& c) { for (const auto& p : m_pads) c.note(p.vid, p.pid, p.type); });
    emit changed();
}

void Controllers::poll() {
    unsigned now = 0;
    for (const re1::Pad& p : m_reader.read()) now |= p.buttons;
    const unsigned down = now & ~m_held;
    m_held = now;
    for (int b = padcfg::kFirstButton; b < padcfg::BUTTON_END; ++b)
        if (down & (1u << b)) {
            emit pressed(b);
            return;
        }
}

QString Controllers::connected() const {
    QStringList names;
    for (const auto& p : m_pads) names << padcfg::typeInfo(p.type).name;
    return names.join(", ");
}

QVariantList Controllers::types() const {
    QVariantList v;
    for (int t = 0; t < padcfg::TYPE_COUNT; ++t)
        v << QVariantMap{{"id", t}, {"name", padcfg::typeInfo(t).name}};
    return v;
}

void Controllers::setType(int type) {
    if (type < 0 || type >= padcfg::TYPE_COUNT || type == m_type) return;
    m_type = type;
    emit changed();
}

QVariantList Controllers::buttons() const {
    QVariantList v;
    for (int b = padcfg::kFirstButton; b < padcfg::BUTTON_END; ++b)
        v << QVariantMap{{"id", b}, {"name", padcfg::buttonLabel(m_type, b)}};
    v << QVariantMap{{"id", -1}, {"name", "None"}};
    return v;
}

QVariantList Controllers::bindings() const {
    static const char* const labels[padcfg::PAD_FUNCTION_COUNT] = {
        "Action / confirm", "Run", "Cancel", "Aim", "Inventory", "Options menu",
        "Turn right", "Turn left", "Zoom in", "Zoom out"};
    QVariantList v;
    for (int f = 0; f < padcfg::PAD_FUNCTION_COUNT; ++f) {
        QStringList names;
        for (int b = padcfg::kFirstButton; b < padcfg::BUTTON_END; ++b)
            if (m_config.buttons[m_type][f] & (1u << b)) names << padcfg::buttonLabel(m_type, b);
        v << QVariantMap{{"function", f}, {"label", labels[f]}, {"text", names.isEmpty() ? "None" : names.join(", ")},
                         {"examine", padcfg::isExamine(f)}};
    }
    return v;
}

void Controllers::bind(int function, int button) {
    if (function < 0 || function >= padcfg::PAD_FUNCTION_COUNT) return;
    edit([&](padcfg::Config& c) { c.bind(m_type, function, button); });
}

void Controllers::reset() {
    edit([&](padcfg::Config& c) { c.reset(m_type); });
}
