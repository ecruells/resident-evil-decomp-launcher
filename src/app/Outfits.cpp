#include "Outfits.h"

#include "core/BackgroundWebp.h"
#include "core/Outfits.h"
#include "core/Util.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QQuickWindow>
#include <QUrl>

#include <algorithm>
#include <cmath>

namespace {

const char* const kNames[re1::kOutfitCharacters] = {"Chris", "Jill", "Rebecca"};

std::string utf8(const QString& s) { return s.toUtf8().toStdString(); }
QString qt(const std::string& s) { return QString::fromUtf8(s.c_str(), qsizetype(s.size())); }

// The bonus an outfit.json names (the game's Bonus.h): its bit in bonus.dat and
// how it is earned.
struct Unlock {
    const char* name;
    int bit;
    const char* how;
};
const Unlock kUnlocks[] = {
    {"alternate", 1, "Get the special key at the end of any game mode to unlock it."},
    {"pc", 2, "Get the special key at the end of the original game to unlock it."},
    {"dc", 3, "Finish the Director's Cut's ADVANCED game to unlock it."},
    {"saturn", 4, "Get the special key at the end of the Saturn mode to unlock it."},
};

}  // namespace

Outfits::Outfits(Game* game, QObject* parent) : QObject(parent), m_game(game) {
    connect(game, &Game::changed, this, &Outfits::reload);
    reload();
}

// The game's rule: config.ini, else the number an older version kept in bonus.dat.
QString Outfits::selected(int character) const {
    const QString id = m_game->setting("Outfits", kNames[character], {});
    if (!id.isEmpty()) return id;
    static const char* const kOld[] = {"default", "alternate", "pc", "dc", "saturn2"};
    const QByteArray b = m_game->bonusFile();
    const int n = b.size() > 8 + character ? uchar(b[8 + character]) : 0;
    return n < int(std::size(kOld)) ? kOld[n] : kOld[0];
}

void Outfits::reload() {
    m_characters.clear();
    const std::string root = utf8(m_game->installDir());
    if (m_game->hasBase()) {
        re1::installReleaseOutfits(root, re1::OutfitRelease::All, re1::Progress(), true);
        const QByteArray bonus = m_game->bonusFile();
        const int unlocked = bonus.size() > 5 ? uchar(bonus[5]) : 0;
        const bool hd = m_game->setting("Textures", "HdTextures", "1") != "0";
        for (int c = 0; c < re1::kOutfitCharacters; ++c) {
            struct Row {
                int order;
                QString name;
                QVariantMap map;
            };
            std::vector<Row> rows;
            QString stockModel, stockSkin;
            const QDir dir(qt(re1::outfitDir(root, c, {})));
            for (const QFileInfo& d : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
                const QDir folder(d.filePath());
                QFile f(folder.filePath("outfit.json"));
                const QJsonObject o = f.open(QIODevice::ReadOnly)
                                          ? QJsonDocument::fromJson(f.readAll()).object()
                                          : QJsonObject();
                const QString id = d.fileName();
                const QString file = folder.filePath(o["model"].toString("MODEL.EMD"));
                if (!QFile::exists(file)) continue;
                QString key = o["hd"].toString();
                if (key.isEmpty())
                    key = QString("BIO/Enemy/outfits/%1/%2/%3")
                              .arg(re1::outfitCharacter(c), id, QFileInfo(file).completeBaseName());
                const QString skin = m_game->installDir() + "/HD/" + key + ".webp";
                QString locked;
                for (const Unlock& u : kUnlocks) {
                    if (o["unlock"].toString() != u.name) continue;
                    if (!(unlocked & (1 << u.bit))) locked = u.how;
                }
                Row r{o["order"].toInt(1000), o["name"].toString(id), {}};
                r.map = {{"id", id},         {"name", r.name},
                         {"model", file},    {"skin", hd && QFile::exists(skin) ? skin : QString()},
                         {"locked", locked}, {"release", re1::isReleaseOutfit(c, utf8(id))}};
                if (id == "classic") {
                    stockModel = file;
                    stockSkin = r.map["skin"].toString();
                }
                rows.push_back(r);
            }
            std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
                return a.order != b.order ? a.order < b.order : a.name < b.name;
            });
            if (stockModel.isEmpty()) {     // "Classic" could not be written
                const char* const stock[] = {"CHAR10.EMD", "CHAR11.EMD", "CHAR13.EMD"};
                const QDir enemy(qt(re1::outfitsDir(root)) + "/..");
                const auto hit = enemy.entryInfoList({stock[c]}, QDir::Files);
                if (!hit.isEmpty()) stockModel = hit.first().filePath();
            }
            QVariantList outfits{QVariantMap{{"id", "default"}, {"name", "Default"},
                                             {"model", stockModel}, {"skin", stockSkin},
                                             {"locked", ""}, {"release", true}}};
            const QString want = selected(c);
            QString worn = "default";
            for (const Row& r : rows) {
                outfits << r.map;
                if (r.map["id"].toString().compare(want, Qt::CaseInsensitive) == 0 &&
                    r.map["locked"].toString().isEmpty())
                    worn = r.map["id"].toString();
            }
            m_characters << QVariantMap{{"name", kNames[c]}, {"selected", worn}, {"outfits", outfits}};
        }
    }
    emit changed();
}

void Outfits::wear(int character, const QString& id) {
    if (character < 0 || character >= re1::kOutfitCharacters) return;
    m_game->setSetting("Outfits", kNames[character], id);   // reloads
}

QVariantMap Outfits::open(int character, const QUrl& file) {
    if (character < 0 || character >= re1::kOutfitCharacters) return {{"error", "no character"}};
    const QString path = file.toLocalFile();
    std::string error;
    if (!re1::readOutfitModel(utf8(m_game->installDir()), character, utf8(path), &m_opened, &error))
        return {{"error", qt(error)}};
    // A model out of someone's outfit folder brings its name.
    const QFileInfo info(path);
    QFile f(info.dir().filePath("outfit.json"));
    QString name;
    if (f.open(QIODevice::ReadOnly))
        name = QJsonDocument::fromJson(f.readAll()).object()["name"].toString();
    if (name.isEmpty()) name = info.completeBaseName();
    return {{"error", ""}, {"name", name}};
}

QVariantMap Outfits::add(int character, const QString& name) {
    if (m_opened.empty() || character < 0 || character >= re1::kOutfitCharacters)
        return {{"error", "no model"}};
    std::string id, error;
    const QString called = name.trimmed().isEmpty() ? "Outfit" : name.trimmed();
    const bool ok = re1::addOutfit(utf8(m_game->installDir()), character, utf8(called), m_opened,
                                   &id, &error);
    m_opened.clear();
    reload();
    return {{"error", ok ? "" : qt(error)}, {"id", qt(id)}};
}

QString Outfits::remove(int character, const QString& id) {
    if (character < 0 || character >= re1::kOutfitCharacters) return "no character";
    const bool worn = selected(character).compare(id, Qt::CaseInsensitive) == 0;
    std::string error;
    if (!re1::removeOutfit(utf8(m_game->installDir()), character, utf8(id), &error))
        return qt(error);
    if (worn) wear(character, "default");
    else reload();
    return {};
}

ModelView::ModelView(QQuickItem* parent) : QQuickPaintedItem(parent) {
    m_timer.setInterval(33);    // the game's tick
    connect(&m_timer, &QTimer::timeout, this, [this] {
        if (!isVisible() || !window() || !window()->isExposed()) return;
        ++m_tick;
        if (!m_held) setYaw(m_yaw + 12.0 / 4096);    // the options page's turn
        update();
    });
}

void ModelView::setModel(const QString& file) {
    if (file == m_file) return;
    m_file = file;
    m_stale = true;
    emit modelChanged();
    update();
}

void ModelView::setSkin(const QString& file) {
    if (file == m_skin) return;
    m_skin = file;
    m_stale = true;
    emit modelChanged();
    update();
}

void ModelView::setYaw(double yaw) {
    m_yaw = yaw - std::floor(yaw);
    emit yawChanged();
    update();
}

void ModelView::setAlive(bool on) {
    m_alive = on;
    if (on) m_timer.start();
    else m_timer.stop();
    emit aliveChanged();
}

void ModelView::load() {
    m_stale = false;
    std::vector<uint8_t> d, rgba;
    int w = 0, h = 0;
    if (m_file.isEmpty() || !re1::readFile(utf8(m_file), &d)) d.clear();
    if (m_model.load(d, nullptr) && !m_skin.isEmpty() && re1::readFile(utf8(m_skin), &d) &&
        re1::decodeWebp(d, &rgba, &w, &h))
        m_model.setSkin(std::move(rgba), w, h);
}

void ModelView::paint(QPainter* painter) {
    if (m_stale) load();
    if (!m_model.loaded() || width() < 1 || height() < 1) return;
    // Every pixel is drawn on the processor: enough of them for a sharp figure
    // and no more.
    const double dpr = window() ? window()->effectiveDevicePixelRatio() : 1.0;
    const double scale = std::min(dpr, 900.0 / height());
    const int w = std::max(1, int(width() * scale)), h = std::max(1, int(height() * scale));
    re1::PlayerModel::View view;
    view.yaw = m_yaw;
    view.tick = m_tick;
    m_model.render(view, w, h, &m_pixels);
    const QImage image(reinterpret_cast<const uchar*>(m_pixels.data()), w, h, w * 4,
                       QImage::Format_ARGB32_Premultiplied);
    painter->setRenderHint(QPainter::SmoothPixmapTransform);
    painter->drawImage(boundingRect(), image);
}
