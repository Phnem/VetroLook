// SPDX-License-Identifier: GPL-3.0-or-later
#include "viewersession.h"
#include "mediaimage.h"

#include <QDateTime>
#include <QDir>
#include <QImageIOHandler>
#include <QImageReader>
#include <algorithm>

namespace vetro {

ViewerSession::ViewerSession(MediaBackend &backend, GalleryModel &gallery, QObject *parent)
    : QObject(parent), backend_(backend), gallery_(gallery)
{
    detailWorkers_.setMaxThreadCount(2);
    detailWorkers_.setExpiryTimeout(3000);
    connect(&backend_, &MediaBackend::frameReady, this, &ViewerSession::acceptFrame);
    connect(&backend_, &MediaBackend::frameFailed, this, &ViewerSession::acceptFailure);
    // The gallery connected to the backend first, so it is already rebuilt here.
    connect(&backend_, &MediaBackend::assetsChanged, this, &ViewerSession::revalidate);
    connect(&gallery_, &GalleryModel::modelReset, this, &ViewerSession::selectionChanged);
    connect(&gallery_, &GalleryModel::favouritesChanged, this, &ViewerSession::favouriteChanged);
    connect(this, &ViewerSession::selectionChanged, this, &ViewerSession::favouriteChanged);
}

QVariantMap ViewerSession::details() const
{
    QSize size(frame_.text("VetroSourceWidth").toInt(), frame_.text("VetroSourceHeight").toInt());
    if (size.isEmpty())
        size = frame_.size();
    if (frame_.text("VetroSourceWidth").isEmpty() && !asset_.filePath.isEmpty() && asset_.videoPath.isEmpty()) {
        QImageReader reader(asset_.filePath);
        const QSize original = reader.size();
        if (original.isValid()) {
            size = original;
            if (reader.transformation() & QImageIOHandler::TransformationRotate90)
                size.transpose();
        }
    }
    return {
        {QStringLiteral("size"), size},
        {QStringLiteral("name"), asset_.name},
        {QStringLiteral("type"), asset_.extension.toUpper()},
        {QStringLiteral("bytes"), asset_.size},
        {QStringLiteral("modified"), QDateTime::fromMSecsSinceEpoch(asset_.modified)},
        {QStringLiteral("path"), asset_.filePath},
        {QStringLiteral("metadata"), metadata_},
    };
}

void ViewerSession::resetMediaDetails()
{
    detailsCancelled_->store(true);
    detailsCancelled_ = std::make_shared<std::atomic<bool>>(false);
    metadataRequested_ = false;
    metadata_.clear();
    if (!motionPath_.isEmpty()) {
        motionPath_.clear();
        emit motionChanged();
    }
    motionFile_.reset();
}

void ViewerSession::loadMetadata()
{
    if (metadataRequested_ || asset_.filePath.isEmpty() || !asset_.videoPath.isEmpty())
        return;
    metadataRequested_ = true;
    detailWorkers_.start([this, path = asset_.filePath, cancelled = detailsCancelled_] {
        auto metadata = readMediaMetadata(path, [cancelled] { return cancelled->load(); });
        QMetaObject::invokeMethod(this, [this, cancelled, metadata = std::move(metadata)]() mutable {
            if (cancelled->load())
                return;
            metadata_ = std::move(metadata);
            emit metadataChanged();
        }, Qt::QueuedConnection);
    });
}

void ViewerSession::findMotion()
{
    if (asset_.filePath.isEmpty() || !asset_.videoPath.isEmpty())
        return;
    detailWorkers_.start([this, path = asset_.filePath, cancelled = detailsCancelled_] {
        auto motion = readMotionPicture(path, [cancelled] { return cancelled->load(); });
        if (motion.sidecar.isEmpty() && motion.embedded.isEmpty())
            return;
        // mpv needs a seekable byte stream. Keep a private temporary MP4 for this selection only.
        std::unique_ptr<QTemporaryFile> clip;
        if (!motion.embedded.isEmpty() && !cancelled->load()) {
            clip = std::make_unique<QTemporaryFile>(QDir::tempPath() + "/vetro-motion-XXXXXX.mp4");
            if (!clip->open() || clip->write(motion.embedded) != motion.embedded.size())
                return;
            clip->close();
            motion.sidecar = clip->fileName();
            clip->moveToThread(thread());
        }
        QMetaObject::invokeMethod(this, [this, cancelled, path = std::move(motion.sidecar),
                                         clip = std::move(clip)]() mutable {
            if (cancelled->load())
                return;
            motionPath_ = std::move(path);
            motionFile_ = std::move(clip);
            emit motionChanged();
        }, Qt::QueuedConnection);
    });
}

ViewerSession::~ViewerSession()
{
    cancelPending();
    detailsCancelled_->store(true);
    detailWorkers_.clear();
    detailWorkers_.waitForDone();
}

void ViewerSession::open(const QString &id)
{
    if (id.isEmpty()) {
        close();
        return;
    }
    if (id == currentId_ && state_ != Failed)
        return;

    cancelPending();
    resetMediaDetails();
    networkVideo_ = false;
    const int source = backend_.indexOf(id);
    currentId_ = id;
    asset_ = source < 0 ? AssetInfo{id, {}, {}} : backend_.assetAt(source);
    setFrame({});
    emit selectionChanged();
    if (source < 0) {
        setState(Failed, tr("This photo is unavailable."));
        return;
    }
    request();
}

bool ViewerSession::openVideoAddress(const QString &address)
{
    const QUrl url(address.trimmed(), QUrl::StrictMode);
    if (!url.isValid() || url.host().isEmpty()
        || (url.scheme() != QStringLiteral("https") && url.scheme() != QStringLiteral("http")))
        return false;
    cancelPending();
    resetMediaDetails();
    networkVideo_ = true;
    currentId_ = QStringLiteral("video-address-") + QString::number(++lastRequest_);
    asset_ = {};
    asset_.id = currentId_;
    asset_.videoPath = url.toString(QUrl::FullyEncoded);
    asset_.name = url.fileName().isEmpty() ? url.host() : url.fileName();
    setFrame({});
    emit selectionChanged();
    setState(Ready);
    return true;
}

void ViewerSession::openRow(int row)
{
    const QString id = gallery_.idAt(row);
    if (!id.isEmpty())
        open(id);
}

void ViewerSession::step(int offset)
{
    const int row = currentRow();
    if (row >= 0)
        openRow(std::clamp(row + offset, 0, gallery_.count() - 1));
}

void ViewerSession::retry()
{
    if (state_ == Failed && backend_.indexOf(currentId_) >= 0)
        request();
}

void ViewerSession::close()
{
    if (state_ == Closed)
        return;
    cancelPending();
    resetMediaDetails();
    currentId_.clear();
    networkVideo_ = false;
    asset_ = {};
    setFrame({});
    emit selectionChanged();
    setState(Closed);
}

void ViewerSession::request()
{
    if (!asset_.videoPath.isEmpty()) {
        setState(Ready);
        return;
    }
    const quint64 number = ++lastRequest_;
    pending_ = number;
    setState(Loading);
    // A slot on stateChanged may already have moved on to another file.
    if (pending_ == number)
        backend_.requestFrame(number, currentId_);
}

void ViewerSession::cancelPending()
{
    if (pending_ == 0)
        return;
    const quint64 number = pending_;
    pending_ = 0;
    backend_.cancelFrame(number);
}

void ViewerSession::setState(State state, const QString &errorText)
{
    if (state_ == state && errorText_ == errorText)
        return;
    state_ = state;
    errorText_ = errorText;
    emit stateChanged();
}

void ViewerSession::setFrame(const QImage &frame)
{
    if (frame_.isNull() && frame.isNull())
        return;
    frame_ = frame;
    emit frameChanged();
}

void ViewerSession::acceptFrame(quint64 request, const QImage &frame)
{
    if (request != pending_ || request == 0)
        return;
    pending_ = 0;
    if (frame.isNull()) {
        setState(Failed, tr("This photo could not be decoded."));
        return;
    }
    setFrame(frame);
    setState(Ready);
    findMotion();
}

void ViewerSession::acceptFailure(quint64 request, const QString &message)
{
    if (request != pending_ || request == 0)
        return;
    pending_ = 0;
    setState(Failed, message);
}

void ViewerSession::revalidate()
{
    if (state_ == Closed || networkVideo_)
        return;
    const int source = backend_.indexOf(currentId_);
    if (source < 0) {
        close();
        return;
    }
    asset_ = backend_.assetAt(source);
    emit selectionChanged();
}

}  // namespace vetro
