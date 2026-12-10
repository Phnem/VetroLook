// SPDX-License-Identifier: GPL-3.0-or-later
#include <QCommandLineParser>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <memory>

#include "demobackend.h"
#include "gallerymodel.h"
#include "librarycontrol.h"
#include "mediaimage.h"
#include "resourcepolicy.h"
#include "smoke.h"
#include "viewersession.h"

#include <QQuickWindow>
#include <QStandardPaths>
#include <QStandardPaths>
#include <QTimer>

#ifdef VETRO_SHELL_WITH_ENGINE
#include "enginebackend.h"
#include "quicklook.h"
#include "frameview.h"
#include "videosurface.h"
#include <QFile>
#include <QFileInfo>
#include <QMovie>
#ifdef VETRO_QT_HAS_VIDEO
#include "video-preview.h"
#endif
#include <QQuickImageProvider>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QTest>
#include <QTimer>
#include <QWheelEvent>
#include <cstdio>
#include <exception>
#include <functional>
#ifdef _WIN32
#include <windows.h>
#else
#include <ctime>
#endif

namespace {

double processCpuMs()
{
#ifdef _WIN32
    FILETIME created, exited, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user))
        return 0;
    const auto ms = [](const FILETIME &t) { return (double(t.dwHighDateTime) * 4294967296.0 + t.dwLowDateTime) / 1e4; };
    return ms(kernel) + ms(user);
#else
    timespec t{};
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t);
    return t.tv_sec * 1e3 + t.tv_nsec / 1e6;
#endif
}

std::filesystem::path nativePath(const QString &path)
{
#ifdef _WIN32
    return std::filesystem::path(path.toStdWString());
#else
    return std::filesystem::path(QFile::encodeName(path).toStdString());
#endif
}

int checkFormats(const QStringList &files, bool develop)
{
    int failures = 0;
    for (const auto &input : files) {
        const QFileInfo file(input);
        const auto type = file.suffix().toLower();
        const auto path = file.absoluteFilePath();
        if (vetro::archiveSuffixes().contains(type)) {
            const auto members = vetro::archivePictures(path);
            int decoded = 0;
            for (const auto &member : members)
                decoded += !vetro::readArchivePicture(path, member.name, member.size, 384, {}).image.isNull();
            qInfo().noquote() << file.fileName() << "archive" << decoded << "/" << members.size();
            failures += decoded == 0 || decoded != members.size();
        } else if (vetro::imageSuffixes().contains(type)) {
            const auto still = vetro::readMediaPicture(path, develop ? 0 : 384);
            const auto metadata = vetro::readMediaMetadata(path);
            const auto motion = vetro::readMotionPicture(path);
            int frames = 0;
            if (type == "gif" || type == "webp") {
                QMovie movie(path);
                if (movie.jumpToFrame(0))
                    frames = movie.jumpToNextFrame() ? 2 : 1;
            }
            qInfo().noquote() << file.fileName() << "image" << still.originalSize << still.image.size()
                              << "animation frames decoded" << frames
                              << "metadata tags" << metadata.size() << "embedded bytes" << motion.embedded.size()
                              << "motion sidecar" << !motion.sidecar.isEmpty();
            failures += still.image.isNull();
        } else {
#ifdef VETRO_QT_HAS_VIDEO
            const auto directory = nativePath(QCoreApplication::applicationDirPath());
            const auto frame = vetro::VideoPreview::cover(directory, nativePath(path), 384, [] { return false; });
            qInfo().noquote() << file.fileName() << "video cover" << bool(frame);
            failures += !frame;
#else
            qWarning().noquote() << file.fileName() << "video unavailable";
            ++failures;
#endif
        }
    }
    return files.isEmpty() || failures ? 1 : 0;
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
    // Thumbnails come from an asynchronous provider: ask, wait, read the texture.
    QImage thumbnail;
    if (auto *provider = dynamic_cast<QQuickAsyncImageProvider *>(engine.imageProvider(QStringLiteral("vetro-engine")))) {
        std::unique_ptr<QQuickImageResponse> response(provider->requestImageResponse(targetId, QSize(256, 256)));
        QSignalSpy done(response.get(), &QQuickImageResponse::finished);
        if (done.isEmpty())
            done.wait(20000);
        if (auto *factory = response->textureFactory()) {
            thumbnail = factory->image();
            delete factory;
        }
    }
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

// Time from a navigation command to the first swapped frame that carries the
// new photo, the closest point to "on screen" the shell can observe itself.
int benchEngineFolder(QQmlApplicationEngine &engine, vetro::GalleryModel &gallery,
                      vetro::ViewerSession &session, int steps, int pauseMs, bool randomWalk)
{
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    if (!window || gallery.count() < 3 || !QTest::qWaitForWindowExposed(window))
        return 1;
    std::printf("kind,step,row,ms\n");
    quint32 seed = 1102026;
    auto measure = [&](const char *kind, int step, const std::function<void()> &command) {
        QElapsedTimer timer;
        QEventLoop loop;
        bool ready = false;
        // The session stores the frame first and reports Ready after it.
        auto onFrame = QObject::connect(&session, &vetro::ViewerSession::stateChanged, &loop, [&] {
            ready = session.state() == vetro::ViewerSession::Ready && !session.frame().isNull();
        });
        auto onSwap = QObject::connect(window, &QQuickWindow::frameSwapped, &loop, [&] {
            if (ready)
                loop.quit();
        }, Qt::QueuedConnection);
        QTimer::singleShot(20000, &loop, &QEventLoop::quit);
        timer.start();
        command();
        if (session.state() == vetro::ViewerSession::Ready)
            ready = true;
        window->update();
        loop.exec();
        QObject::disconnect(onFrame);
        QObject::disconnect(onSwap);
        std::printf("%s,%d,%d,%.3f\n", kind, step, session.currentRow(), timer.nsecsElapsed() / 1e6);
        std::fflush(stdout);
        return ready;
    };
    if (!measure("open", 0, [&] { session.openRow(randomWalk ? gallery.count() / 2 : 0); }))
        return 1;
    for (int step = 1; step <= steps; ++step) {
        QTest::qWait(pauseMs);
        int offset = 1;
        if (randomWalk) {
            // Left or Right at random, as the 1.1.0 harness pressed them.
            seed = seed * 1664525u + 1013904223u;
            offset = (seed >> 31) ? 1 : -1;
            const int row = session.currentRow() + offset;
            if (row < 0 || row >= gallery.count())
                offset = -offset;
        }
        if (!measure(randomWalk ? "random" : "sequential", step, [&] { session.step(offset); }))
            return 1;
    }
    return 0;
}

// Waits for Smart Gallery to sort the library, then prints how many images
// went to each class.
int reportSmart(vetro::EngineBackend &backend, int seconds)
{
    backend.waitForScan(120000);
    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < seconds * 1000) {
        QTest::qWait(250);
        int unknown = 0;
        for (int i = 0; i < backend.assetCount(); ++i)
            unknown += backend.smartClass(i) == vetro::SmartClass::Unknown;
        if (unknown == 0 || backend.smartStatus().contains(QLatin1String(" off")))
            break;
    }
    const char *names[] = {"photo", "screenshot", "document", "icon", "artwork", "other"};
    int counts[7] = {};
    for (int i = 0; i < backend.assetCount(); ++i) {
        const int smart = int(backend.smartClass(i));
        ++counts[smart < 0 ? 6 : smart];
        if (smart > 0)
            std::printf("  %s: %s\n", names[smart], qPrintable(backend.assetAt(i).name));
    }
    std::printf("%s after %.1f s\n", qPrintable(backend.smartStatus()), timer.elapsed() / 1000.0);
    for (int c = 0; c < 6; ++c)
        std::printf("%-10s %d\n", names[c], counts[c]);
    std::printf("%-10s %d\n", "unsorted", counts[6]);
    std::fflush(stdout);
    return 0;
}

// Every thumbnail of the library through the real provider at once: wall time
// against process CPU time shows how many cores the decoders actually use.
int benchThumbnails(QQmlApplicationEngine &engine, vetro::EngineBackend &backend, int edge)
{
    backend.waitForScan(120000);
    auto *provider = dynamic_cast<QQuickAsyncImageProvider *>(engine.imageProvider(QStringLiteral("vetro-engine")));
    if (!provider)
        return 1;
    const int total = backend.assetCount();
    std::vector<std::unique_ptr<QQuickImageResponse>> responses;
    int done = 0;
    QEventLoop loop;
    QElapsedTimer timer;
    const auto cpuBefore = processCpuMs();
    timer.start();
    for (int i = 0; i < total; ++i) {
        const auto thumbnail = backend.assetAt(i).thumbnail;
        responses.emplace_back(provider->requestImageResponse(thumbnail.path().mid(1), QSize(edge, edge)));
        QObject::connect(responses.back().get(), &QQuickImageResponse::finished, &loop, [&] {
            if (++done == total)
                loop.quit();
        }, Qt::QueuedConnection);
    }
    if (done < total)
        loop.exec();
    const double wall = timer.nsecsElapsed() / 1e6;
    const double cpu = processCpuMs() - cpuBefore;
    std::printf("thumbnails %d, edge %d, wall %.0f ms, cpu %.0f ms, %.2f cores busy, %.1f ms per asset\n", total, edge,
                wall, cpu, cpu / wall, wall / std::max(1, total));
    std::fflush(stdout);
    return 0;
}

}  // namespace
#endif

#ifdef VETRO_QT_HAS_VIDEO
namespace {

int checkVideo(QQuickWindow *window)
{
    const auto waitFor = [](auto condition) {
        QElapsedTimer timer;
        timer.start();
        while (!condition() && timer.elapsed() < 12000)
            QTest::qWait(40);
        return condition();
    };
    auto *surface = window ? window->findChild<vetro::VideoSurface *>(QStringLiteral("videoSurface")) : nullptr;
    if (!surface || !QTest::qWaitForWindowExposed(window) ||
        !waitFor([&] { return surface->position() > .25 || !surface->errorText().isEmpty(); }) ||
        !surface->errorText().isEmpty() || surface->duration() < 2) {
        qCritical() << "Video playback did not start:" << (surface ? surface->errorText() : QString());
        return 1;
    }
    if (!waitFor([&] {
            const QImage image = window->grabWindow();
            int darkest = 255, brightest = 0;
            for (int x = image.width() / 5; x < image.width() * 4 / 5; x += 8) {
                const int brightness = qGray(image.pixel(x, image.height() / 2));
                darkest = std::min(darkest, brightness);
                brightest = std::max(brightest, brightness);
            }
            return brightest - darkest >= 60;
        })) {
        qCritical() << "Video presentation did not contain the expected test pattern.";
        return 1;
    }
    auto *dock = window->findChild<QQuickItem *>(QStringLiteral("playbackDock"));
    auto *play = window->findChild<QQuickItem *>(QStringLiteral("videoPlay"));
    if (!dock || !play || !dock->isVisible()) {
        qCritical() << "The video transport is not visible.";
        return 1;
    }
    const auto click = [window](QQuickItem *item) {
        const QPointF p = item->mapToScene(QPointF(item->width() / 2, item->height() / 2));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, p.toPoint());
    };
    click(play);
    if (!waitFor([&] { return surface->paused(); })) {
        qCritical() << "The player did not pause.";
        return 1;
    }
    const double target = surface->duration() * .7;
    auto *timeline = window->findChild<QQuickItem *>(QStringLiteral("videoTimeline"));
    if (!timeline || !timeline->isVisible() || !timeline->isEnabled()) {
        qCritical() << "The seek bar is not available.";
        return 1;
    }
    click(timeline);
    if (!waitFor([&] { return qAbs(surface->position() - surface->duration() / 2) < .25; })) {
        qCritical() << "The video timeline did not seek.";
        return 1;
    }
    surface->seek(target);
    if (!waitFor([&] { return qAbs(surface->position() - target) < .15; })) {
        qCritical() << "The player did not seek to" << target;
        return 1;
    }
    surface->setVolume(38);
    surface->toggleMute();
    if (surface->property("volume").toDouble() != 38 || !surface->property("muted").toBool()) {
        qCritical() << "The player did not apply volume and mute.";
        return 1;
    }
    auto *speedButton = window->findChild<QQuickItem *>(QStringLiteral("videoSettings"));
    auto *speedOptions = window->findChild<QQuickItem *>(QStringLiteral("videoOptions"));
    auto *speedRuler = window->findChild<QQuickItem *>(QStringLiteral("videoSpeedRuler"));
    auto *speedValue = window->findChild<QQuickItem *>(QStringLiteral("videoSpeedValue"));
    if (!speedButton || !speedOptions || !speedRuler || !speedValue) {
        qCritical() << "The speed ruler is missing.";
        return 1;
    }
    click(speedButton);
    if (!waitFor([&] { return speedRuler->isVisible() && speedOptions->property("progress").toDouble() > .998; })) {
        qCritical() << "The speed ruler did not open.";
        return 1;
    }
    const auto speedIs = [&](double rate) {
        return qAbs(surface->property("speed").toDouble() - rate) < .001;
    };
    window->requestActivate();
    if (!QTest::qWaitForWindowActive(window, 3000)) {
        qCritical() << "The video window did not become active for the hover shortcut.";
        return 1;
    }
    const QPointF speedCentre = speedRuler->mapToScene(QPointF(speedRuler->width() / 2, speedRuler->height() / 2));
    QTest::mouseMove(window, speedCentre.toPoint(), 20);
    if (!waitFor([&] { return speedRuler->property("hovered").toBool(); })) {
        qCritical() << "The pointer did not enter the speed ruler.";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Right);
    if (speedRuler->hasActiveFocus() || !waitFor([&] { return speedIs(1.05); })) {
        qCritical() << "The hovered speed ruler did not respond without keyboard focus.";
        return 1;
    }
    QWheelEvent speedWheel(speedCentre, window->mapToGlobal(speedCentre.toPoint()), QPoint(), QPoint(0, -120),
                           Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
    QCoreApplication::sendEvent(window, &speedWheel);
    if (!waitFor([&] { return speedIs(1); })) {
        qCritical() << "The mouse wheel did not change playback speed by one tick.";
        return 1;
    }
    click(speedRuler);
    speedRuler->forceActiveFocus(Qt::TabFocusReason);
    QTest::keyClick(window, Qt::Key_Home);
    if (!waitFor([&] { return speedIs(.5); })) {
        qCritical() << "The speed ruler did not reach 0.5x:" << surface->property("speed")
                    << "ruler focus:" << speedRuler->hasActiveFocus();
        return 1;
    }
    QTest::keyClick(window, Qt::Key_Right);
    if (!waitFor([&] { return speedIs(.55); })) {
        qCritical() << "One ruler tick did not increase speed by 0.05x.";
        return 1;
    }
    QTest::keyClick(window, Qt::Key_End);
    if (!waitFor([&] { return speedIs(3.) && speedValue->property("text").toString() == QString::fromUtf8("3×"); })) {
        qCritical() << "The ruler and speed readout did not reach 3x.";
        return 1;
    }
    const auto findVisual = [](auto &&find, QQuickItem *parent, const QString &name) -> QQuickItem * {
        if (parent->objectName() == name)
            return parent;
        for (auto *child : parent->childItems()) {
            if (auto *found = find(find, child, name))
                return found;
        }
        return nullptr;
    };
    auto *preset = findVisual(findVisual, speedOptions, QStringLiteral("videoRate-125"));
    if (!preset || !preset->isVisible()) {
        qCritical() << "The 1.25x preset is missing.";
        return 1;
    }
    click(preset);
    if (!waitFor([&] { return speedIs(1.25) && speedRuler->property("value").toInt() == 125; })) {
        qCritical() << "The preset did not update playback speed and the ruler.";
        return 1;
    }
    click(speedButton);
    surface->adjustDelay(false, .1);
    surface->adjustDelay(true, -.1);
    if (surface->property("speed").toDouble() != 1.25
        || qAbs(surface->property("audioDelay").toDouble() - .1) > .01
        || qAbs(surface->property("subtitleDelay").toDouble() + .1) > .01) {
        qCritical() << "The player did not apply speed and track delays.";
        return 1;
    }
    surface->stepFrame(1);
    if (!waitFor([&] { return surface->position() > target + .01; })) {
        qCritical() << "The paused player did not step one frame.";
        return 1;
    }
    if (QFileInfo::exists(surface->source())) {
        surface->requestPreview(target / 2);
        if (!waitFor([&] { return !surface->previewFrame().isNull(); })) {
            qCritical() << "The local timeline preview was not decoded.";
            return 1;
        }
    }
    if (surface->source().endsWith(QStringLiteral("transport-fixture.mkv"))) {
        const auto audio = surface->tracks(false);
        const auto subtitles = surface->tracks(true);
        if (audio.size() != 2 || subtitles.size() != 1 || surface->property("chapterCount").toInt() != 2) {
            qCritical() << "The player did not expose the fixture tracks and chapters.";
            return 1;
        }
        const auto secondAudio = audio.last().toMap().value("id").toLongLong();
        surface->selectTrack(false, secondAudio);
        surface->selectTrack(true, subtitles.first().toMap().value("id").toLongLong());
        if (!waitFor([&] {
                return surface->tracks(false).last().toMap().value("selected").toBool()
                        && surface->property("subtitle").toString().contains("Tokyo Glass");
            })) {
            qCritical() << "Audio selection or the glass subtitle cue was not delivered.";
            return 1;
        }
        surface->jumpChapter(-1);
        if (!waitFor([&] { return surface->position() < 1; })) {
            qCritical() << "The player did not jump to the first chapter.";
            return 1;
        }
    }
    auto *pip = window->findChild<QQuickItem *>(QStringLiteral("videoPip"));
    if (!pip || !pip->isVisible()) {
        qCritical() << "The picture-in-picture control is not available.";
        return 1;
    }
    const auto normalSize = window->size();
    click(pip);
    if (!waitFor([&] { return window->property("videoPip").toBool() && window->width() < normalSize.width(); })) {
        qCritical() << "Picture in picture did not create the compact window.";
        return 1;
    }
    click(pip);
    if (!waitFor([&] { return !window->property("videoPip").toBool() && window->size() == normalSize; })) {
        qCritical() << "Picture in picture did not restore the viewer.";
        return 1;
    }
    qInfo() << "Verified video transport, seek, frame-step, volume, the speed ruler, delays and available tracks."
            << "D3D11 decode" << surface->hardwareDecoding()
            << "RTX VSR filter accepted" << surface->superResolutionRequested();
    return 0;
}

}
#endif

int main(int argc, char *argv[])
{
#ifdef _WIN32
    // Qt 6.12's DXGI vblank thread can stall the threaded render loop (and with
    // it every animation) on multi-monitor desktops, seen here with a second
    // display attached. The render loop then paces itself without that thread.
    if (!qEnvironmentVariableIsSet("QT_D3D_NO_VBLANK_THREAD"))
        qputenv("QT_D3D_NO_VBLANK_THREAD", "1");
#endif
    QGuiApplication app(argc, argv);
    // Caches and Smart Gallery decisions live in %LOCALAPPDATA%\VetroLook, as in 2.4.1.
    QCoreApplication::setOrganizationName(QString());
    QCoreApplication::setApplicationName(QStringLiteral("VetroLook"));
    QCoreApplication::setApplicationVersion(QStringLiteral("3.0.8"));
    QGuiApplication::setApplicationDisplayName(QStringLiteral("Vetro Look"));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    QCommandLineParser parser;
    parser.addHelpOption();
    parser.addVersionOption();
    const QCommandLineOption smoke(QStringLiteral("smoke"), QStringLiteral("Run the smoke test and exit."));
    const QCommandLineOption shots(QStringLiteral("screenshots"),
                                   QStringLiteral("With --smoke, save screenshots here."),
                                   QStringLiteral("directory"));
    const QCommandLineOption light(QStringLiteral("light"), QStringLiteral("Start with the light theme."));
    const QCommandLineOption assets(QStringLiteral("assets"), QStringLiteral("Number of synthetic photos."),
                                    QStringLiteral("count"),
                                    QString::number(vetro::DemoBackend::defaultCount));
    const QCommandLineOption demoOption(QStringLiteral("demo"), QStringLiteral("Show the synthetic gallery."));
    const QCommandLineOption capture(QStringLiteral("capture"),
                                     QStringLiteral("Save the window to this PNG once it settles, then quit."),
                                     QStringLiteral("file"));
    const QCommandLineOption captureScript(QStringLiteral("capture-action"),
                                           QStringLiteral("With --capture: sort, filter, search, folders or menu."),
                                           QStringLiteral("action"));
    const QCommandLineOption showSidebar(QStringLiteral("show-sidebar"), QStringLiteral("Open the library sidebar."));
    parser.addOptions({smoke, shots, light, assets, demoOption, capture, captureScript, showSidebar});
#ifdef VETRO_QT_HAS_VIDEO
    const QCommandLineOption videoSmoke(QStringLiteral("video-smoke"),
                                        QStringLiteral("Verify a local test-pattern video and exit."));
    parser.addOption(videoSmoke);
#endif
    parser.addPositionalArgument(QStringLiteral("path"), QStringLiteral("A photo, video, folder, or HTTP video address to open."));
#ifdef VETRO_SHELL_WITH_ENGINE
    const QCommandLineOption quickLook({QStringLiteral("quicklook"), QStringLiteral("preview")},
                                       QStringLiteral("Open a temporary media preview."), QStringLiteral("file"));
    parser.addOption(quickLook);
#ifdef Q_OS_WIN
    const QCommandLineOption quickLookListen(QStringLiteral("quicklook-listen"),
                                             QStringLiteral("Enable Space preview in Windows Explorer."));
    parser.addOption(quickLookListen);
#endif
    const QCommandLineOption folder(QStringLiteral("folder"), QStringLiteral("Open a local photo folder."),
                                    QStringLiteral("path"));
    const QCommandLineOption engineSmoke(QStringLiteral("engine-smoke"),
                                         QStringLiteral("Verify a real photo folder and exit."));
    const QCommandLineOption engineBench(QStringLiteral("engine-bench"),
                                         QStringLiteral("Time navigation through a real folder and exit."),
                                         QStringLiteral("steps"));
    const QCommandLineOption pause(QStringLiteral("pause-ms"),
                                   QStringLiteral("With --engine-bench, wait between steps."),
                                   QStringLiteral("ms"), QStringLiteral("250"));
    const QCommandLineOption randomWalk(QStringLiteral("random-walk"),
                                        QStringLiteral("With --engine-bench, step left or right at random."));
    const QCommandLineOption thumbBench(QStringLiteral("thumb-bench"),
                                        QStringLiteral("Decode every thumbnail of --folder at this edge and exit."),
                                        QStringLiteral("edge"));
    const QCommandLineOption smartReport(QStringLiteral("smart-report"),
                                         QStringLiteral("Wait up to this many seconds for Smart Gallery, print its classes, exit."),
                                         QStringLiteral("seconds"));
    const QCommandLineOption formatSmoke(QStringLiteral("format-smoke"),
                                         QStringLiteral("Probe the supplied image, archive and video files and exit."));
    const QCommandLineOption fullSize(QStringLiteral("full-size"),
                                      QStringLiteral("Probe full size image decodes instead of previews."));
    parser.addOptions({folder, engineSmoke, engineBench, pause, randomWalk, thumbBench, smartReport, formatSmoke, fullSize});
#endif
    parser.process(app);

#ifdef VETRO_SHELL_WITH_ENGINE
#ifdef Q_OS_WIN
    if (parser.isSet(quickLookListen))
        return vetro::runExplorerQuickLook();
#endif
    if (parser.isSet(quickLook)) {
        vetro::QuickLook preview(false);
        if (!preview.showFile(parser.value(quickLook), QGuiApplication::primaryScreen()))
            return 1;
        if (parser.isSet(capture))
            QTimer::singleShot(2400, preview.window(), [&] {
                app.exit(preview.window()->grabWindow().save(parser.value(capture)) ? 0 : 1);
            });
        return app.exec();
    }
    if (parser.isSet(formatSmoke))
        return checkFormats(parser.positionalArguments(), parser.isSet(fullSize));
#endif

    std::unique_ptr<vetro::MediaBackend> backend;
    vetro::DemoBackend *demo = nullptr;
#ifdef VETRO_SHELL_WITH_ENGINE
    if ((parser.isSet(smoke) && parser.isSet(folder)) ||
        (parser.isSet(engineSmoke) && !parser.isSet(folder))) {
        qCritical("Use --smoke for the demo, or --engine-smoke with --folder.");
        return 2;
    }
    // A path on the command line ("Open with"), --folder, or the Pictures folder.
    QString target = parser.isSet(folder) ? parser.value(folder) : QString();
    if (target.isEmpty() && !parser.positionalArguments().isEmpty())
        target = parser.positionalArguments().constFirst();
#ifdef VETRO_QT_HAS_VIDEO
    QString videoAddress;
    if (target.startsWith(QStringLiteral("https://"), Qt::CaseInsensitive)
        || target.startsWith(QStringLiteral("http://"), Qt::CaseInsensitive)) {
        videoAddress = target;
        target.clear();
    }
    const bool startWithAddress = !videoAddress.isEmpty();
#else
    const bool startWithAddress = false;
#endif
    if (target.isEmpty() && !startWithAddress && !parser.isSet(smoke) && !parser.isSet(demoOption)) {
        target = vetro::LibraryControl::savedRoot();
        if (target.isEmpty())
            target = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    }
    vetro::EngineBackend *engineBackend = nullptr;
    if (!target.isEmpty()) {
        try {
            auto real = std::make_unique<vetro::EngineBackend>(nativePath(target));
            engineBackend = real.get();
            backend = std::move(real);
        } catch (const std::exception &error) {
            qCritical("%s", error.what());
            if (parser.isSet(folder) || parser.isSet(engineSmoke) || parser.isSet(engineBench))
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
#ifdef VETRO_SHELL_WITH_ENGINE
    if (engineBackend && !parser.isSet(capture))
        gallery.setFavouritesFile(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation)
                                  + QStringLiteral("/vetrolook.ini"));
#endif
    vetro::FolderModel folders(gallery);
    vetro::ViewerSession session(*backend, gallery);

    vetro::LibraryControl libraryControl;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("libraryControl"), &libraryControl);
    backend->install(engine);
    engine.setInitialProperties({{QStringLiteral("session"), QVariant::fromValue(&session)},
                                 {QStringLiteral("gallery"), QVariant::fromValue(&gallery)},
                                 {QStringLiteral("folders"), QVariant::fromValue(&folders)},
#ifdef VETRO_SHELL_WITH_ENGINE
                                 {QStringLiteral("canOpenFiles"), !parser.isSet(smoke)},
#endif
#ifdef VETRO_QT_HAS_VIDEO
                                 {QStringLiteral("canPlayVideo"), true},
#endif
                                 {QStringLiteral("usePreferences"), !parser.isSet(smoke) && !parser.isSet(capture)},
                                 {QStringLiteral("startLight"), parser.isSet(light)},
                                 {QStringLiteral("startSideOpen"), parser.isSet(showSidebar)}});

    if (parser.isSet(smoke))
        return vetro::runSmoke(engine, *demo, gallery, session, parser.value(shots));

    engine.loadFromModule("VetroLook.Shell", "Main");
    if (engine.rootObjects().isEmpty())
        return 1;
    auto *window = qobject_cast<QQuickWindow *>(engine.rootObjects().constFirst());
    std::unique_ptr<vetro::ResourcePolicy> resources;
    if (window)
        resources = std::make_unique<vetro::ResourcePolicy>(*window, *backend);
    if (window && parser.isSet(capture)) {
        // A visual check without desktop automation: optionally put the library
        // into a state, wait for springs and thumbnails, save one frame.
        const QString action = parser.value(captureScript);
        if (qEnvironmentVariableIsSet("VETRO_CAPTURE_TRACE")) {
            auto *trace = new QTimer(window);
            auto swaps = std::make_shared<int>(0);
            QObject::connect(window, &QQuickWindow::frameSwapped, window, [swaps] { ++*swaps; });
            QObject::connect(trace, &QTimer::timeout, window, [window, swaps] {
                if (auto *menu = window->findChild<QObject *>(QStringLiteral("sortMenu")))
                    qInfo() << "t" << menu->property("progress").toDouble() << "swaps" << *swaps;
            });
            trace->start(250);
            if (qEnvironmentVariableIsSet("VETRO_CAPTURE_PRIMARY")) window->setPosition(120, 120);
            window->raise();
            window->requestActivate();
        }
        QTimer::singleShot(1500, window, [window, action] {
            auto *library = window->findChild<QObject *>(QStringLiteral("library"));
            if (!library)
                return;
            if (action == QLatin1String("sort") || action == QLatin1String("filter"))
                library->setProperty("openMenu", action);
            else if (action == QLatin1String("menu"))
                library->setProperty("sideOpen", true);
            else if (action == QLatin1String("folders"))
                QMetaObject::invokeMethod(library, "setViewMode", Q_ARG(QVariant, 1));
            else if (action == QLatin1String("viewer"))
                QMetaObject::invokeMethod(library, "restoreFocus"),
                    QMetaObject::invokeMethod(window->findChild<QObject *>(QStringLiteral("galleryGrid")), "openCurrent");
            else if (action == QLatin1String("search")) {
                if (auto *input = window->findChild<QObject *>(QStringLiteral("searchInput"))) {
                    QMetaObject::invokeMethod(input, "forceActiveFocus");
                    input->setProperty("text", QStringLiteral("land"));
                    if (auto *gallery = window->property("gallery").value<QObject *>())
                        gallery->setProperty("filter", QStringLiteral("land"));
                }
            }
        });
        QTimer::singleShot(4000, window, [window, file = parser.value(capture)] {
            window->grabWindow().save(file);
            QCoreApplication::quit();
        });
    }
#ifdef VETRO_SHELL_WITH_ENGINE
    if (engineBackend && !engineBackend->initialId().isEmpty())
        session.open(engineBackend->initialId());
#ifdef VETRO_QT_HAS_VIDEO
    if (!videoAddress.isEmpty() && !session.openVideoAddress(videoAddress)) {
        qCritical("The video address is invalid.");
        return 2;
    }
    if (parser.isSet(videoSmoke)) {
        QTimer::singleShot(450, &app, [window] {
            QCoreApplication::exit(checkVideo(window));
        });
        return app.exec();
    }
#endif
    if (parser.isSet(smartReport) && engineBackend)
        return reportSmart(*engineBackend, parser.value(smartReport).toInt());
    if (parser.isSet(thumbBench) && engineBackend)
        return benchThumbnails(engine, *engineBackend, parser.value(thumbBench).toInt());
    if (parser.isSet(engineSmoke)) {
        if (engineBackend)
            engineBackend->waitForScan(20000);
        return checkEngineFolder(engine, gallery, session);
    }
    if (parser.isSet(engineBench))
        return benchEngineFolder(engine, gallery, session, parser.value(engineBench).toInt(),
                                 parser.value(pause).toInt(), parser.isSet(randomWalk));
#endif
    return app.exec();
}
