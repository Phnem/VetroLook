// SPDX-License-Identifier: GPL-3.0-or-later
#include "quicklook.h"
#include "enginebackend.h"
#include "gallerymodel.h"
#include "viewersession.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QProcess>
#include <QQuickWindow>
#include <QScreen>
#include <exception>

namespace vetro {
namespace {

std::filesystem::path nativePath(const QString &path)
{
#ifdef Q_OS_WIN
    return path.toStdWString();
#else
    return QFile::encodeName(path).toStdString();
#endif
}

} // namespace

struct QuickLook::Media {
    explicit Media(const QString &path)
        : backend(nativePath(path), EngineBackend::Scope::Preview),
          gallery(backend), session(backend, gallery) {}

    EngineBackend backend;
    GalleryModel gallery;
    ViewerSession session;
};

QuickLook::QuickLook(bool fromExplorer) : fromExplorer_(fromExplorer) {}

QuickLook::~QuickLook() = default;

bool QuickLook::canPreview(const QString &file)
{
    return EngineBackend::canPreview(nativePath(file));
}

bool QuickLook::loadWindow()
{
    engine_ = std::make_unique<QQmlApplicationEngine>();
    engine_->rootContext()->setContextProperty(QStringLiteral("quickLookControl"), this);
    engine_->setInitialProperties({{QStringLiteral("fromExplorer"), fromExplorer_}});
    engine_->loadFromModule("VetroLook.Shell", "QuickLook");
    if (engine_->rootObjects().isEmpty())
        return false;
    window_ = qobject_cast<QQuickWindow *>(engine_->rootObjects().constFirst());
    return window_ != nullptr;
}

bool QuickLook::showFile(const QString &file, QScreen *screen)
{
    const QString path = QFileInfo(file).absoluteFilePath();
    if (visible() && path == file_)
        return true;
    if (!canPreview(path))
        return false;

    std::unique_ptr<Media> next;
    try {
        next = std::make_unique<Media>(path);
    } catch (const std::exception &error) {
        qWarning("%s", error.what());
        return false;
    }
    if (!window_ && !loadWindow())
        return false;

    file_ = path;
    window_->setProperty("fileName", QFileInfo(path).fileName());
    window_->setProperty("emptyArchive", false);
    window_->setProperty("entryCount", 0);
    window_->setProperty("session", QVariant::fromValue(&next->session));
    if (media_)
        media_->session.close();
    media_ = std::move(next);

    if (media_->backend.scanning()) {
        connect(&media_->backend, &MediaBackend::scanningChanged, this, &QuickLook::openFirstPage);
    } else {
        openFirstPage();
    }

    if (!visible()) {
        if (!screen)
            screen = QGuiApplication::primaryScreen();
        if (screen) {
            const QRect available = screen->availableGeometry();
            const QSize size(qMin(940, available.width() * 4 / 5),
                             qMin(660, available.height() * 4 / 5));
            window_->setScreen(screen);
            window_->setGeometry(QRect(available.center() - QPoint(size.width() / 2, size.height() / 2), size));
        }
        window_->show();
        if (!fromExplorer_)
            window_->requestActivate();
    }
    return true;
}

bool QuickLook::visible() const
{
    return window_ && window_->isVisible();
}

void QuickLook::openFirstPage()
{
    window_->setProperty("entryCount", media_->backend.assetCount());
    if (media_->backend.initialId().isEmpty())
        window_->setProperty("emptyArchive", true);
    else
        media_->session.open(media_->backend.initialId());
}

void QuickLook::dismiss()
{
    if (!fromExplorer_) {
        QCoreApplication::quit();
        return;
    }
    if (window_) {
        window_->hide();
        window_->setProperty("session", QVariant::fromValue<ViewerSession *>(nullptr));
    }
    if (media_)
        media_->session.close();
    media_.reset();
    file_.clear();
}

void QuickLook::openInViewer()
{
    if (!file_.isEmpty() && QProcess::startDetached(QCoreApplication::applicationFilePath(),
                                                    {QDir::toNativeSeparators(file_)}))
        dismiss();
}

} // namespace vetro
