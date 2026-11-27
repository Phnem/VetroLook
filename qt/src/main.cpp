// SPDX-License-Identifier: GPL-3.0-or-later
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>

#include "demobackend.h"
#include "gallerymodel.h"
#include "smoke.h"
#include "viewersession.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QCoreApplication::setApplicationName(QStringLiteral("Vetro Look Qt shell"));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QCommandLineParser parser;
    parser.addHelpOption();
    const QCommandLineOption smoke(QStringLiteral("smoke"), QStringLiteral("Run the smoke test and exit."));
    const QCommandLineOption shots(QStringLiteral("screenshots"),
                                   QStringLiteral("With --smoke, save screenshots here."),
                                   QStringLiteral("directory"));
    const QCommandLineOption light(QStringLiteral("light"), QStringLiteral("Start with the light theme."));
    const QCommandLineOption assets(QStringLiteral("assets"), QStringLiteral("Number of synthetic photos."),
                                    QStringLiteral("count"),
                                    QString::number(vetro::DemoBackend::defaultCount));
    parser.addOptions({smoke, shots, light, assets});
    parser.process(app);

    vetro::DemoBackend backend(parser.value(assets).toInt());
    vetro::GalleryModel gallery(backend);
    vetro::ViewerSession session(backend, gallery);

    // Replace DemoBackend with the engine adapter here; nothing in QML changes.
    QQmlApplicationEngine engine;
    backend.install(engine);
    engine.setInitialProperties({{QStringLiteral("session"), QVariant::fromValue(&session)},
                                 {QStringLiteral("gallery"), QVariant::fromValue(&gallery)},
                                 {QStringLiteral("startLight"), parser.isSet(light)}});

    if (parser.isSet(smoke))
        return vetro::runSmoke(engine, backend, gallery, session, parser.value(shots));

    engine.loadFromModule("VetroLook.Shell", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    return app.exec();
}
