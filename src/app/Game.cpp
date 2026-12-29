#include "Game.h"

#include "Paths.h"
#include "core/SoundFile.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHash>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QSaveFile>
#include <QScreen>
#include <QSet>
#include <QSettings>
#include <QStandardPaths>
#include <QUrl>

#include <functional>

#ifdef Q_OS_WIN
#include <windows.h>
#include <mmsystem.h>
#endif

namespace {

struct Function {
    const char* label;
    int keys[3];      // KeyDef slots; the first is the one a rebind writes
};
// g_JoyRemapTbl[0] in the game: which of the 32 key keys does what.
const Function kFunctions[] = {
    {"Up", {0, -1, -1}},     {"Down", {1, -1, -1}},       {"Left", {2, -1, -1}},
    {"Right", {3, -1, -1}},  {"Action", {11, 29, 30}},    {"Run / cancel", {5, 28, 31}},
    {"Aim", {10, -1, -1}},   {"Inventory", {13, -1, -1}}, {"Options", {27, -1, -1}},
    // While examining an item; slots the original does not use.
    {"Turn right", {14, -1, -1}}, {"Turn left", {15, -1, -1}},
    {"Zoom in", {16, -1, -1}},    {"Zoom out", {17, -1, -1}},
};
const uchar kDefaultKeys[32] = {0x26, 0x28, 0x25, 0x27, 0, 'V', 0,   0, 0,    0,    'X',
                                'C',  0,    'Z',  'E',  'Q', 'W', 'S', 0, 0,  0,    0,
                                0,    0,    0,    0,    0, 'A', 0x11, 0x0D, 0x20, 0x1B};

bool itemSlot(int slot) { return slot >= 14 && slot <= 17; }

bool bindable(int vk) {
    static const QSet<int> extra = {0x0D, 0x20, 0x11, 0x10, 0x25, 0x26, 0x27, 0x28, 0x6E,
                                    0xBA, 0xBB, 0xBC, 0xBD, 0xBE, 0xBF, 0xC0, 0xDB, 0xDC,
                                    0xDD, 0xDE, 0xE2};
    return (vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z') || (vk >= 0x60 && vk <= 0x69) ||
           extra.contains(vk);
}

QString keyName(int vk) {
    static const QHash<int, QString> names = {
        {0x0D, "Enter"}, {0x20, "Space"}, {0x11, "Ctrl"}, {0x10, "Shift"}, {0x25, "←"},
        {0x26, "↑"},     {0x27, "→"},     {0x28, "↓"},    {0x1B, "Esc"},   {0x6E, "Num ."},
        {0xBA, ";"},     {0xBB, "="},     {0xBC, ","},    {0xBD, "-"},     {0xBE, "."},
        {0xBF, "/"},     {0xC0, "`"},     {0xDB, "["},    {0xDC, "\\"},    {0xDD, "]"},
        {0xDE, "'"},     {0xE2, "<"}};
    if (names.contains(vk)) return names[vk];
    if (vk >= 0x60 && vk <= 0x69) return QString("Num %1").arg(vk - 0x60);
    return vk ? QString(QChar(vk)) : QString();
}

const char* const kWeapons[] = {"Rocket Launcher", "Colt Python", "Ingram", "Minimi"};
const int kBonusSize = 32;

}  // namespace

Game::Game(QObject* parent) : QObject(parent) {
    QSettings s(paths::dataDir() + "/launcher.ini", QSettings::IniFormat);
    m_dir = s.value("installDir", paths::defaultInstallDir()).toString();
    m_ini.setPath(m_dir + "/config.ini");
}

Game::~Game() {
#ifdef Q_OS_WIN
    PlaySoundW(nullptr, nullptr, 0);   // before m_sound goes
#endif
}

void Game::setInstallDir(const QString& dir) {
    const QString d = QDir::cleanPath(dir);
    if (d == m_dir || dir.isEmpty()) return;
    m_dir = d;
    QSettings(paths::dataDir() + "/launcher.ini", QSettings::IniFormat).setValue("installDir", d);
    refresh();
}

void Game::refresh() {
    m_ini.setPath(m_dir + "/config.ini");
    emit changed();
}

// `rel` under the installation, each part matched without regard to case (the
// releases do not agree on it, and Linux cares).
bool Game::has(const QString& rel) const {
    if (QFileInfo::exists(m_dir + "/" + rel)) return true;
#ifdef Q_OS_WIN
    return false;
#else
    QDir d(m_dir);
    const QStringList parts = rel.split('/', Qt::SkipEmptyParts);
    for (int i = 0; i < parts.size(); ++i) {
        const QStringList hit = d.entryList({parts[i]}, QDir::AllEntries | QDir::NoDotAndDotDot);
        if (hit.isEmpty()) return false;
        if (i + 1 < parts.size() && !d.cd(hit.first())) return false;
    }
    return true;
#endif
}

bool Game::hasBuild() const { return QFile::exists(paths::gameExe(m_dir)); }
bool Game::hasBase() const { return has("BIO/Stage1") && has("BIO/Data"); }

bool Game::buildCompatible() const {
#ifdef Q_OS_WIN
    const QString exe = paths::gameExe(m_dir);
#else
    const QString exe = m_dir + "/residentevil";
#endif
    const qint64 stamp = QFileInfo(exe).lastModified().toMSecsSinceEpoch();
    if (exe != m_checkedExe || stamp != m_checkedStamp) {
        // The build says itself what it can read: these are path templates of
        // the asset layout this launcher writes.
        QFile f(exe);
        const QByteArray b = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
        m_compatible = b.contains("Sound/alt/") && b.contains("VIBRATION.TXT") &&
                       b.contains("Data/BATTLEBG.webp") && b.contains("Enemy/outfits") &&
                       b.contains("FONT02.PIX");   // the Japanese laboratory's kanji
        m_readsControllers = b.contains("controller.ini");
        m_checkedExe = exe;
        m_checkedStamp = stamp;
    }
    return m_compatible;
}

QString Game::version() const {
    QFile f(m_dir + "/launcher.json");
    if (!f.open(QIODevice::ReadOnly)) return hasBuild() ? "unknown" : QString();
    return QJsonDocument::fromJson(f.readAll()).object()["gameVersion"].toString();
}

QVariantList Game::modes() const {
    QVariantList v;
    if (hasBase()) v << QVariantMap{{"id", "OG"}, {"line", ""}};
    if (has("DC/Stage8")) v << QVariantMap{{"id", "DC"}, {"line", "DIRECTOR'S CUT"}};
    if (has("SATURN/Stage8")) v << QVariantMap{{"id", "SATURN"}, {"line", "SATURN VERSION"}};
    return v;
}

QVariantList Game::languages() const {
    QVariantList v;
    QFile f(bio("locales/locales.json"));
    if (!f.open(QIODevice::ReadOnly)) return v;
    const bool western = has("BIO/Data/FONTUS.TIM"), eastern = has("BIO/Data/FONT.TIM");
    for (const auto& e : QJsonDocument::fromJson(f.readAll()).object()["locales"].toArray()) {
        const QJsonObject o = e.toObject();
        const QString id = o["id"].toString();
        const bool jp = o["layout"].toString() == "japanese";
        // The game's own test: the layout's font sheet has to be there.
        if (!(jp ? eastern : western)) continue;
        static const QHash<QString, QString> own = {{"en_us", "English"},
                                                    {"ja_jp", "日本語"},
                                                    {"fr_fr", "Français"},
                                                    {"de_de", "Deutsch"}};
        v << QVariantMap{{"id", id}, {"name", own.value(id, o["name"].toString())}, {"japanese", jp}};
    }
    return v;
}

QString Game::language() const {
    const QVariantList all = languages();
    const QString set = m_ini.value("Assets", "Locale");
    for (const auto& l : all)
        if (l.toMap()["id"].toString() == set) return set;
    for (const char* id : {"en_us", "ja_jp"})
        for (const auto& l : all)
            if (l.toMap()["id"].toString() == id) return id;
    return all.isEmpty() ? "en_us" : all.first().toMap()["id"].toString();
}

void Game::setLanguage(const QString& id) { setSetting("Assets", "Locale", id); }

bool Game::japanese() const {
    const QString id = language();
    for (const auto& l : languages())
        if (l.toMap()["id"].toString() == id) return l.toMap()["japanese"].toBool();
    return false;
}

void Game::setSetting(const QString& section, const QString& key, const QString& value) {
    m_ini.load();   // the game may have written it since
    if (m_ini.value(section, key, QString()) == value && m_ini.exists()) return;
    m_ini.setValue(section, key, value);
    if (QDir(m_dir).exists()) m_ini.save();
    emit changed();
}

QVariantList Game::features() const {
    struct Row {
        const char* id;
        const char* title;
        bool there;
        const char* needs;
        int step;   // the wizard step that installs it
    };
    const bool ds = QFile::exists(bio("VIBRATION.TXT")) || has("DC/DUALSHOCK.TXT");
    const Row rows[] = {
        {"base", "Original game", hasBase(), "Import the PC release", 1},
        {"dc", "Director's Cut", has("DC/Stage8"), "Import a Director's Cut disc", 2},
        {"ps1audio", "44.1 kHz stereo sounds and voices", has("BIO/Sound/AUDIO.TXT"),
         "Import a Director's Cut disc with its sounds", 2},
        {"credits", "PlayStation staff roll", has("BIO/Data/STAFF.STF") && has("BIO/Movie/STFC.mp4"),
         "Import a Director's Cut disc (not the Dual Shock Ver.) with its movies", 2},
        {"vibration", "Vibration in room events", ds,
         "Import the Dual Shock Ver. disc; without it only the player's own actions vibrate", 3},
        {"dsmusic", "Dual Shock soundtrack", has("BIO/Sound/alt/DUALSHOCK/AUDIO.TXT"),
         "Import the Dual Shock Ver. disc with its music", 3},
        {"dsmovies", "Dual Shock movies", has("BIO/Movie/DUALSHOCK/CAPCOM.mp4"),
         "Import the Dual Shock Ver. disc with its movies", 3},
        {"warning", "Content warning screen",
         has("BIO/Data/GWARNIN1.webp") || has("BIO/Data/GWARNIN1.TIM"),
         "Import the Dual Shock Ver. disc with its warning screen", 3},
        {"saturn", "Saturn mode and Battle Game", has("SATURN/Stage8/ROOM8010.RDT"),
         "Import a Saturn disc", 4},
        {"satmusic", "Saturn soundtrack", has("BIO/Sound/alt/SATURN/AUDIO.TXT"),
         "Import a Saturn disc with its music", 4},
        {"subtitles", "Prologue subtitles",
         has("BIO/locales/" + language() + "/data/jimaku00.webp"),
         "Only the Japanese, French and German PlayStation discs have them", 7},
        {"hd", "HD pictures", QDir(m_dir + "/HD/BIO").exists(), "Import an HD pack", 6},
        {"hdmovies", "HD movies", QDir(m_dir + "/HD/BIO/Movie").exists(),
         "Import an HD pack's movie folder", 6},
    };
    QVariantList v;
    for (const Row& r : rows)
        v << QVariantMap{{"id", r.id},       {"title", r.title}, {"installed", r.there},
                         {"needs", r.needs}, {"step", r.step}};
    return v;
}

bool Game::feature(const QString& id) const {
    for (const auto& f : features())
        if (f.toMap()["id"].toString() == id) return f.toMap()["installed"].toBool();
    return false;
}

QVariantList Game::soundtracks() const {
    QVariantList v{QVariantMap{{"id", "ORIGINAL"}, {"name", "Original"}}};
    if (feature("dsmusic")) v << QVariantMap{{"id", "DUALSHOCK"}, {"name", "Dual Shock"}};
    if (feature("satmusic")) v << QVariantMap{{"id", "SATURN"}, {"name", "Saturn"}};
    return v;
}

QVariantList Game::resolutions() const {
    // The same sizes as the game's own menu (kResolutions, GameOptions.cpp), up to
    // the display's. The picture stays 4:3 in the wide ones.
    const QScreen* s = QGuiApplication::primaryScreen();
    const QSize native = s ? s->size() * s->devicePixelRatio() : QSize(1920, 1080);
    QList<QSize> sizes = {
        {640, 480}, {800, 600}, {960, 720}, {1024, 768}, {1152, 864},
        {1280, 720}, {1280, 800}, {1280, 960}, {1366, 768}, {1400, 1050},
        {1440, 1080}, {1600, 900}, {1600, 1200}, {1680, 1050}, {1920, 1080},
        {1920, 1200}, {1920, 1440}, {2048, 1536}, {2560, 1080}, {2560, 1440},
        {2560, 1600}, {2560, 1920}, {2880, 2160}, {3200, 1800}, {3440, 1440},
        {3840, 1600}, {3840, 2160},
    };
    if (!sizes.contains(native)) sizes << native;
    QVariantList v;
    for (const QSize& z : sizes)
        if (z.width() <= native.width() && z.height() <= native.height())
            v << QVariantMap{{"w", z.width()}, {"h", z.height()},
                             {"name", QString("%1 × %2").arg(z.width()).arg(z.height())}};
    return v;
}

QString Game::play(const QString& id) {
    if (!installed()) return "The game is not installed yet.";
    if (!buildCompatible())
        return "This build of the game is older than the installed assets. Update the game first.";
    if (m_running) return "The game is already running.";
    setMode(id);
    auto* p = new QProcess(this);
    p->setWorkingDirectory(m_dir);
    connect(p, &QProcess::finished, this, [this, p] {
        p->deleteLater();
        m_running = false;
        emit runningChanged();
        refresh();
    });
    p->start(paths::gameExe(m_dir), {});
    if (!p->waitForStarted(5000)) {
        const QString why = p->errorString();
        p->deleteLater();
        return "The game could not be started: " + why;
    }
    m_running = true;
    emit runningChanged();
    return {};
}

void Game::playSelectSound() {
    std::vector<uint8_t> wav;
    if (!hasBase() || !re1::loadSoundEffect(bio().toUtf8().toStdString(), "select06", &wav)) return;
#ifdef Q_OS_WIN
    PlaySoundW(nullptr, nullptr, 0);   // it may still be reading m_sound
    m_sound = std::move(wav);
    PlaySoundW(reinterpret_cast<LPCWSTR>(m_sound.data()), nullptr,
               SND_MEMORY | SND_ASYNC | SND_NODEFAULT);
#else
    // Whichever player the desktop's sound server brings.
    static const QString player = [] {
        for (const char* name : {"pw-play", "paplay", "aplay"}) {
            const QString p = QStandardPaths::findExecutable(name);
            if (!p.isEmpty()) return p;
        }
        return QString();
    }();
    if (player.isEmpty()) return;
    const QString path = paths::dataDir() + "/select.wav";
    if (wav != m_sound || !QFile::exists(path)) {
        QSaveFile f(path);
        const auto size = qint64(wav.size());
        if (!f.open(QIODevice::WriteOnly) ||
            f.write(reinterpret_cast<const char*>(wav.data()), size) != size || !f.commit())
            return;
        m_sound = std::move(wav);
    }
    QProcess p;
    p.setProgram(player);
    p.setArguments({path});
    p.setStandardOutputFile(QProcess::nullDevice());
    p.setStandardErrorFile(QProcess::nullDevice());
    p.startDetached();
#endif
}

bool Game::canRebindKeys() const {
#ifdef Q_OS_WIN
    return true;    // KeyDef holds virtual-key codes, which Qt reports
#else
    return false;   // SDL scancodes there: the game's own options page binds them
#endif
}

QByteArray Game::keyTable() const {
    QByteArray t = QByteArray::fromHex(m_ini.value("Input", "KeyDef").toLatin1());
    if (t.size() == 32) {
        // A game from before the item keys left zeros; the next one fills them so.
        for (int i = 0; i < 32; ++i)
            if (itemSlot(i) && !t[i]) t[i] = char(kDefaultKeys[i]);
        return t;
    }
    return QByteArray(reinterpret_cast<const char*>(kDefaultKeys), 32);
}

void Game::writeKeys(const QByteArray& t) { setSetting("Input", "KeyDef", t.toHex().toUpper()); }

QVariantList Game::keyBindings() const {
    const QByteArray t = keyTable();
    QVariantList v;
    for (const Function& f : kFunctions) {
        QStringList names;
        for (int s : f.keys)
            if (s >= 0 && !keyName(uchar(t[s])).isEmpty()) names << keyName(uchar(t[s]));
        v << QVariantMap{{"label", f.label}, {"keys", names.join(", ")}, {"examine", itemSlot(f.keys[0])}};
    }
    return v;
}

bool Game::bindKey(int function, int vk) {
    if (function < 0 || function >= int(std::size(kFunctions)) || !bindable(vk)) return false;
    QByteArray t = keyTable();
    const int slot = kFunctions[function].keys[0];
    // As the game does it: a slot that had the key takes this one's old key.
    for (int i = 0; i < 32; ++i) {
        if (i == slot || uchar(t[i]) != vk || itemSlot(i) != itemSlot(slot)) continue;
        if (i == kFunctions[function].keys[1] || i == kFunctions[function].keys[2])
            return true;   // already does this
        t[i] = t[slot];
    }
    t[slot] = char(vk);
    writeKeys(t);
    return true;
}

void Game::resetKeys() {
    writeKeys(QByteArray(reinterpret_cast<const char*>(kDefaultKeys), 32));
}

QString Game::saveDir() const {
    const QString set = m_ini.value("Save", "Path");
    if (!set.isEmpty()) return QDir(m_dir).absoluteFilePath(set);
    return QDir(m_dir).absoluteFilePath(m_ini.value("Assets", "Path")) + "/SAVE";
}

// bonus.dat (the game's Bonus.cpp): "RE1B", version, outfit unlocks, weapon
// unlocks, weapon switches, and the outfits an older version had selected.
QByteArray Game::bonusFile() const {
    QFile f(saveDir() + "/bonus.dat");
    const QByteArray b = f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
    return b.size() >= 11 && b.startsWith("RE1B") && b[4] == 1 ? b : QByteArray();
}

QVariantMap Game::bonus() const {
    QByteArray b = bonusFile();
    const bool ok = !b.isEmpty();
    if (!ok) b = QByteArray(kBonusSize, 0);
    QVariantList weapons;
    for (int w = 0; w < 4; ++w)
        weapons << QVariantMap{{"name", kWeapons[w]}, {"unlocked", (uchar(b[6]) & (1 << w)) != 0},
                               {"on", (uchar(b[7]) & (1 << w)) != 0}};
    return {{"exists", ok}, {"weapons", weapons}};
}

static bool editBonus(const QString& path, const std::function<void(QByteArray&)>& edit) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return false;   // nothing earned yet
    QByteArray b = f.readAll();
    f.close();
    if (b.size() < 11 || !b.startsWith("RE1B")) return false;
    edit(b);
    QSaveFile out(path);
    return out.open(QIODevice::WriteOnly) && out.write(b) == b.size() && out.commit();
}

void Game::setBonusWeapon(int weapon, bool on) {
    editBonus(saveDir() + "/bonus.dat", [&](QByteArray& b) {
        const uchar bit = uchar(1 << weapon);
        if (!(uchar(b[6]) & bit)) return;
        b[7] = char(on ? uchar(b[7]) | bit : uchar(b[7]) & ~bit);
    });
    emit changed();
}

void Game::openFolder() const { QDesktopServices::openUrl(QUrl::fromLocalFile(m_dir)); }
