#include "Controllers.h"
#include "Game.h"
#include "Outfits.h"
#include "Setup.h"
#include "Updater.h"

#include <QFont>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QHash>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTimer>

#include <clocale>
#include <cstdio>

int main(int argc, char** argv) {
    QCoreApplication::setOrganizationName("Resident Evil Decomp");
    QCoreApplication::setApplicationName("Resident Evil Decomp Launcher");
    QCoreApplication::setApplicationVersion(LAUNCHER_VERSION);
    QGuiApplication app(argc, argv);
    // On Unix, Qt has just adopted the system's locale for the C library too. The core
    // formats and parses numbers for ffmpeg with it, and those need a decimal point.
    std::setlocale(LC_NUMERIC, "C");
    const QStringList args = app.arguments();
    if (args.size() >= 4 && args[1] == "--apply-update")
        return Updater::applyUpdate(args[2], args[3].toLongLong());

    QGuiApplication::setWindowIcon(QIcon(":/art/icon.png"));
    QQuickStyle::setStyle("Basic");
    for (const char* f : {":/art/compacta.ttf", ":/art/ArchivoBlack-Regular.ttf"})
        QFontDatabase::addApplicationFont(f);
    QFont body;
    body.setFamilies({"Segoe UI", "Inter", "Noto Sans", "DejaVu Sans", "Yu Gothic UI",
                      "Noto Sans CJK JP"});
    QGuiApplication::setFont(body);

    Game game;
    Setup setup(&game);
    Outfits outfits(&game);
    Controllers controllers(&game);
    Updater updater(&game);
    qmlRegisterUncreatableType<Source>("Launcher", 1, 0, "Source", "from Setup");
    qmlRegisterSingletonInstance("Launcher", 1, 0, "Game", &game);
    qmlRegisterSingletonInstance("Launcher", 1, 0, "Setup", &setup);
    qmlRegisterSingletonInstance("Launcher", 1, 0, "Outfits", &outfits);
    qmlRegisterSingletonInstance("Launcher", 1, 0, "Controllers", &controllers);
    qmlRegisterType<ModelView>("Launcher", 1, 0, "ModelView");
    qmlRegisterSingletonInstance("Launcher", 1, 0, "Updater", &updater);

    QQmlApplicationEngine engine;
    // --page <play|setup|outfits|settings> [--step N] [--section N] --shot <file>: a
    // picture of one page, for checking the interface without anyone clicking.
    const auto arg = [&](const char* name, const QString& fallback) {
        const int i = args.indexOf(name);
        return i > 0 && i + 1 < args.size() ? args[i + 1] : fallback;
    };
    engine.rootContext()->setContextProperty("startPage", arg("--page", "play"));
    engine.rootContext()->setContextProperty("startStep", arg("--step", "0").toInt());
    engine.rootContext()->setContextProperty("startSection", arg("--section", "0").toInt());
    const QString shot = arg("--shot", {});
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app,
                     [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    engine.load(QUrl("qrc:/qml/Main.qml"));

    // --set <base|dc|ds|saturn|language|zip|build>=<path> ... --start: fill the setup
    // in and, with --start, run it, reporting on standard output. --icon N takes the
    // Nth icon found instead of the first.
    const auto pickIcon = [&] {
        const QVariantList icons = setup.icons();
        const int n = arg("--icon", "0").toInt();
        if (n >= 1 && n <= icons.size()) setup.setIcon(icons[n - 1].toMap()["id"].toString());
    };
    if (args.contains("--set")) {
        const QHash<QString, const char*> names = {
            {"base", "base"},   {"dc", "dc"},          {"ds", "ds"},           {"saturn", "saturn"},
            {"zip", "hdZip"},   {"language", "language"}, {"build", "localBuild"}};
        for (int i = 0; i + 1 < args.size(); ++i) {
            if (args[i] != "--set") continue;
            const QString key = args[i + 1].section('=', 0, 0);
            if (key == "ffmpeg") setup.setProperty("ffmpegDownload", true);
            else if (auto* s = setup.property(names.value(key, "")).value<Source*>())
                s->setPath(args[i + 1].section('=', 1));
        }
    }
    if (args.contains("--start")) {
        auto* poll = new QTimer(&app);
        poll->setInterval(300);
        QObject::connect(poll, &QTimer::timeout, &app, [&, poll, ticks = 0]() mutable {
            if (setup.canInstall()) {
                poll->stop();
                pickIcon();
                setup.start();
            } else if (++ticks > 60) {
                fprintf(stderr, "the setup is not complete\n");
                QCoreApplication::exit(2);
            }
        });
        QObject::connect(&setup, &Setup::progressChanged, &app, [&, last = QString()]() mutable {
            const QString now = setup.property("task").toString();
            if (now != last && !now.isEmpty())
                fprintf(stderr, "%3d %% %s\n", int(setup.property("progress").toDouble() * 100),
                        qPrintable(now));
            last = now;
            const QString result = setup.property("result").toString();
            if (result.isEmpty() || !shot.isEmpty()) return;
            fprintf(stderr, "%s %s\n", qPrintable(result),
                    qPrintable(setup.property("error").toString()));
            QCoreApplication::exit(result == "ok" ? 0 : 1);
        });
        poll->start();
    }

    if (shot.isEmpty()) {
        QTimer::singleShot(1500, &updater, [&] { updater.check(true); });
    } else {
        QTimer::singleShot(arg("--wait", "1500").toInt(), &app, [&] {
            auto* w = qobject_cast<QQuickWindow*>(engine.rootObjects().value(0));
            const bool ok = w && w->grabWindow().save(shot);
            QCoreApplication::exit(ok ? 0 : 1);
        });
    }
    return app.exec();
}
