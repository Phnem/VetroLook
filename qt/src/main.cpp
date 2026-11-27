// SPDX-License-Identifier: GPL-3.0-or-later
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <memory>

#include "demobackend.h"
#include "gallerymodel.h"
#include "smoke.h"
#include "viewersession.h"

#ifdef VETRO_SHELL_WITH_ENGINE
#include "enginebackend.h"
#include "frameview.h"
#include <QFile>
#include <QQuickImageProvider>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTest>
#include <exception>

namespace {

std::filesystem::path nativePath(const QString &path)
{
#ifdef _WIN32
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(QFile::encodeName(path).toStdString());
#endif
}

int checkEngineFolder(QQmlApplicationEngine &engine, vetro::GalleryModel &gallery,
                      vetro::ViewerSession &session)
{
    if (gallery.count() < 2) {
        qCritical("Expected multiple real photos in the integration fixture.");
        return 1;
    }

    int target = 1;
    for (int row = 0; row < gallery.count(); ++row) {
        if (gallery.data(gallery.index(row), vetro::GalleryModel::NameRole) == QStringLiteral("testorig.jpg")) {
            target = row;
            break;
        }
    }
    const auto targetId = gallery.idAt(target);
    const auto otherId = gallery.idAt(target == 0 ? 1 : 0);
    // Open the first photo and immediately move on, while the worker may still
    // be decoding it. Only the frame requested for the second row can arrive.
    session.open(otherId);
    QSignalSpy results(&session, &vetro::ViewerSession::frameChanged);
    session.open(targetId);
    if (session.state() == vetro::ViewerSession::Loading)
        results.wait(20000);
    if (session.state() != vetro::ViewerSession::Ready || session.currentId() != targetId ||
        session.frame().isNull() || session.thumbnail().scheme() != QStringLiteral("image")) {
        qCritical() << "The real photo did not reach the shell:" << session.errorText();
        return 1;
    }
    auto *provider = dynamic_cast<QQuickImageProvider *>(engine.imageProvider(QStringLiteral("vetro-engine")));
    const QImage thumbnail = provider ? provider->requestImage(targetId, nullptr, QSize(256, 256)) : QImage{};
    if (thumbnail.width() <= 1 || thumbnail.height() <= 1) {
        qCritical("The real thumbnail could not be decoded.");
        return 1;
    }
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    auto *view = window ? window->findChild<vetro::FrameView *>(QStringLiteral("frameView")) : nullptr;
    if (!view || !view->isVisible() || view->image().cacheKey() != session.frame().cacheKey() ||
        !QTest::qWaitForWindowExposed(window) || window->grabWindow().isNull()) {
        qCritical("The real frame was not presented by the Qt Quick window.");
        return 1;
    }
    qInfo() << "Presented a real photo and thumbnail:" << session.title() << session.frameSize();
    return 0;
}

}  // namespace
#endif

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
#ifdef VETRO_SHELL_WITH_ENGINE
    const QCommandLineOption folder(QStringLiteral("folder"), QStringLiteral("Open a local photo folder."),
                                    QStringLiteral("path"));
    const QCommandLineOption engineSmoke(QStringLiteral("engine-smoke"),
                                         QStringLiteral("Verify a real photo folder and exit."));
    parser.addOptions({folder, engineSmoke});
#endif
    parser.process(app);

    std::unique_ptr<vetro::MediaBackend> backend;
    vetro::DemoBackend *demo = nullptr;
#ifdef VETRO_SHELL_WITH_ENGINE
    if ((parser.isSet(smoke) && parser.isSet(folder)) ||
        (parser.isSet(engineSmoke) && !parser.isSet(folder))) {
        qCritical("Use --smoke for the demo, or --engine-smoke with --folder.");
        return 2;
    }
    if (parser.isSet(folder)) {
        try {
            backend = std::make_unique<vetro::EngineBackend>(nativePath(parser.value(folder)));
        } catch (const std::exception &error) {
            qCritical("%s", error.what());
            return 1;
        }
    }
#endif
    if (!backend) {
        auto synthetic = std::make_unique<vetro::DemoBackend>(parser.value(assets).toInt());
        demo = synthetic.get();
        backend = std::move(synthetic);
    }
    vetro::GalleryModel gallery(*backend);
    vetro::ViewerSession session(*backend, gallery);

    QQmlApplicationEngine engine;
    backend->install(engine);
    engine.setInitialProperties({{QStringLiteral("session"), QVariant::fromValue(&session)},
                                 {QStringLiteral("gallery"), QVariant::fromValue(&gallery)},
                                 {QStringLiteral("startLight"), parser.isSet(light)}});

    if (parser.isSet(smoke))
        return vetro::runSmoke(engine, *demo, gallery, session, parser.value(shots));

    engine.loadFromModule("VetroLook.Shell", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
#ifdef VETRO_SHELL_WITH_ENGINE
    if (parser.isSet(engineSmoke))
        return checkEngineFolder(engine, gallery, session);
#endif
    return app.exec();
}
