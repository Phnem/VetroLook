// SPDX-License-Identifier: GPL-3.0-or-later
#include "videosurface.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QPointer>
#include <QSettings>
#include <QStandardPaths>
#include <QThread>
#include <QThreadPool>
#include <algorithm>
#include <atomic>
#include <cmath>

#ifdef VETRO_QT_HAS_VIDEO
#include "video-preview.h"
#include "enhance.h"
#include "image-frame.h"
#include <QQuickWindow>
#ifndef Q_OS_LINUX
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQuickOpenGLUtils>
#include <rhi/qrhi.h>
#endif
#ifdef _WIN32
#include <d3d11.h>
#include <dxgi.h>
#include <rhi/qrhi_platform.h>
#include <wrl/client.h>
#endif
#endif

namespace vetro {

#ifdef VETRO_QT_HAS_VIDEO
struct VideoEvents : QObject {
    // Queued calls already belong to this receiver. A shared reference in one
    // of those calls can trigger deleteLater() during Qt's event-queue cleanup.
    QPointer<VideoSurface> item;
    std::atomic_uint previewSerial{0};
};

#ifndef Q_OS_LINUX
class VideoRenderer final : public QQuickRhiItemRenderer {
public:
    ~VideoRenderer() override { stop(); }

    void synchronize(QQuickRhiItem *item) override
    {
        const auto &video = *static_cast<VideoSurface *>(item);
        if (player_ == video.player_)
            return;
        stop();
        player_ = video.player_;
        events_ = video.events_;
    }

    void initialize(QRhiCommandBuffer *) override {}

    void render(QRhiCommandBuffer *commands) override
    {
        if (!player_ || !colorTexture() || failed_)
            return;
        const auto size = colorTexture()->pixelSize();
        if (size.isEmpty())
            return;
        const auto texture = colorTexture()->nativeTexture().object;
        commands->beginExternal();
        if (prepare(size)) {
#ifdef _WIN32
            if (d3d_) {
                immediate_->ClearState();
                player_->renderD3D11(reinterpret_cast<void *>(texture));
                immediate_->ClearState();
            } else
#endif
            if (auto *context = QOpenGLContext::currentContext()) {
                QQuickOpenGLUtils::resetOpenGLState();
                auto *gl = context->functions();
                GLuint fbo = 0;
                gl->glGenFramebuffers(1, &fbo);
                gl->glBindFramebuffer(GL_FRAMEBUFFER, fbo);
                gl->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                                           GLuint(texture), 0);
                if (gl->glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
                    player_->renderOpenGL(int(fbo), size.width(), size.height());
                gl->glBindFramebuffer(GL_FRAMEBUFFER, 0);
                gl->glDeleteFramebuffers(1, &fbo);
                QQuickOpenGLUtils::resetOpenGLState();
            }
        }
        commands->endExternal();
    }
private:
    bool prepare(const QSize &size)
    {
        if (!attached_) {
            attached_ = attach();
            if (!attached_) {
                failed_ = true;
                auto *events = events_.get();
                QMetaObject::invokeMethod(events, [events] {
                    if (events->item)
                        events->item->failed(VideoSurface::tr("Could not initialize video on this graphics backend."));
                }, Qt::QueuedConnection);
                return false;
            }
            player_->setUpdateCallback(frameAvailable, events_.get());
        }
        if (size != size_) {
            size_ = size;
            auto *events = events_.get();
            QMetaObject::invokeMethod(events, [events, rtx = rtx_, size] {
                if (events->item)
                    events->item->attached(rtx, size);
            }, Qt::QueuedConnection);
        }
        return true;
    }

    static void frameAvailable(void *data)
    {
        auto *events = static_cast<VideoEvents *>(data);
        QMetaObject::invokeMethod(events, [events] {
            if (events->item)
                events->item->update();
        }, Qt::QueuedConnection);
    }

    static void *resolveGl(void *context, const char *symbol)
    {
        return reinterpret_cast<void *>(static_cast<QOpenGLContext *>(context)->getProcAddress(symbol));
    }

    bool attach()
    {
#ifdef _WIN32
        if (rhi()->backend() == QRhi::D3D11) {
            const auto *handles = static_cast<const QRhiD3D11NativeHandles *>(rhi()->nativeHandles());
            auto *device = static_cast<ID3D11Device *>(handles->dev);
            Microsoft::WRL::ComPtr<IDXGIDevice> dxgi;
            Microsoft::WRL::ComPtr<IDXGIAdapter> adapter;
            DXGI_ADAPTER_DESC desc{};
            if (SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dxgi))) &&
                SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter->GetDesc(&desc)))
                rtx_ = desc.VendorId == 0x10de && std::wstring(desc.Description).find(L"RTX") != std::wstring::npos;
            device->GetImmediateContext(&immediate_);
            immediate_->ClearState();
            d3d_ = true;
            return player_->attachD3D11(device);
        }
#endif
        auto *context = QOpenGLContext::currentContext();
        if (!context)
            return false;
        if (rhi()->backend() != QRhi::OpenGLES2)
            return false;
        return player_->attachOpenGL(resolveGl, context, nullptr, false);
    }

    void stop()
    {
        if (attached_)
            player_->detachRenderer();
        attached_ = failed_ = rtx_ = false;
        size_ = {};
#ifdef _WIN32
        immediate_.Reset();
        d3d_ = false;
#endif
    }

    std::shared_ptr<VideoEvents> events_;
    std::shared_ptr<VideoPreview> player_;
    QSize size_;
    bool attached_ = false, failed_ = false, rtx_ = false;
#ifdef _WIN32
    bool d3d_ = false;
    Microsoft::WRL::ComPtr<ID3D11DeviceContext> immediate_;
#endif
};
#endif
#endif

VideoSurface::VideoSurface(QQuickItem *parent)
#ifdef Q_OS_LINUX
    : FrameView(parent, false)
#else
    : QQuickRhiItem(parent)
#endif
{
#ifdef Q_OS_LINUX
    frameTimer_.setSingleShot(true);
    frameTimer_.setInterval(16);
    connect(&frameTimer_, &QTimer::timeout, this, &VideoSurface::softwareFrame);
#else
    // libmpv writes a single-sample, non-sRGB texture.
    setColorBufferFormat(TextureFormat::RGBA8);
    setAlphaBlending(false);
#endif
    timer_.setInterval(150);
    connect(&timer_, &QTimer::timeout, this, &VideoSurface::poll);
    startupTimer_.setSingleShot(true);
    startupTimer_.setInterval(10000);
    connect(&startupTimer_, &QTimer::timeout, this, [this] {
        failed(tr("No video frame arrived. Check the file and graphics backend."));
    });
}

VideoSurface::~VideoSurface()
{
    saveResume();
#ifdef VETRO_QT_HAS_VIDEO
    if (events_) {
        ++events_->previewSerial;
        events_->item.clear();
    }
#ifdef Q_OS_LINUX
    if (player_)
        player_->detachRenderer();
#endif
#endif
}

void VideoSurface::setSource(const QString &path)
{
    if (source_ == path)
        return;
    saveResume();
    clearPreview();
    timer_.stop();
    startupTimer_.stop();
#ifdef Q_OS_LINUX
    frameTimer_.stop();
    setImage({});
#if defined(VETRO_QT_HAS_VIDEO)
    if (player_)
        player_->detachRenderer();
#endif
#endif
    source_ = path;
    error_.clear();
    player_.reset();
#ifdef VETRO_QT_HAS_VIDEO
    if (events_)
        events_->item.clear();
#endif
    events_.reset();
    output_ = {};
    videoSize_ = {};
    position_ = duration_ = 0;
    volume_ = 100;
    speed_ = zoom_ = 1;
    subtitleDelay_ = audioDelay_ = 0;
    loopStart_ = loopEnd_ = -1;
    chapterCount_ = 0;
    seekable_ = muted_ = ended_ = false;
    subtitle_.clear();
    appliedScale_ = testedScale_ = 1;
    loaded_ = paused_ = rtx_ = opened_ = false;
    hardwareDecoding_ = false;
    emit sourceChanged();
    if (!path.isEmpty()) {
#ifdef VETRO_QT_HAS_VIDEO
#ifdef _WIN32
        const auto directory = QCoreApplication::applicationDirPath().toStdWString();
#else
        const auto directory = QCoreApplication::applicationDirPath().toStdString();
#endif
        std::string error;
        player_ = VideoPreview::create(directory, error);
        if (player_) {
            events_ = std::shared_ptr<VideoEvents>(new VideoEvents, [](VideoEvents *events) {
                events->deleteLater();
            });
            events_->item = this;
            startupTimer_.start();
#ifdef Q_OS_LINUX
            if (player_->attachSoftware()) {
                player_->setUpdateCallback([](void *context) {
                    auto *events = static_cast<VideoEvents *>(context);
                    QMetaObject::invokeMethod(events, [events] {
                        if (events->item && !events->item->frameTimer_.isActive())
                            events->item->frameTimer_.start();
                    }, Qt::QueuedConnection);
                }, events_.get());
                attached(false, {});
            } else {
                failed(tr("Could not initialize software video output."));
            }
#endif
        } else {
            error_ = QString::fromStdString(error);
        }
#else
        error_ = tr("This build does not include a video engine.");
#endif
    }
    emit playbackChanged();
    update();
}

void VideoSurface::failed(const QString &message)
{
    timer_.stop();
    startupTimer_.stop();
    error_ = message;
    loaded_ = false;
    emit playbackChanged();
}

void VideoSurface::retry()
{
    if (error_.isEmpty() || source_.isEmpty())
        return;
    const auto path = source_;
    source_.clear();
    setSource(path);
}

void VideoSurface::attached(bool rtx, const QSize &pixels)
{
    output_ = pixels;
    rtx_ = rtx;
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && !opened_) {
        opened_ = player_->open(source_.toUtf8().toStdString());
        if (opened_)
            timer_.start();
        else
            failed(tr("The video file could not be opened."));
    }
#endif
}

void VideoSurface::poll()
{
#ifdef VETRO_QT_HAS_VIDEO
    if (!player_)
        return;
    const auto state = player_->poll();
    if (!state.error.empty()) {
        failed(QString::fromStdString(state.error));
        return;
    }
    hardwareDecoding_ = state.d3d11Decode;
    if (state.loaded) {
        startupTimer_.stop();
        if (rememberPosition_ && !loaded_ && state.seekable && state.duration > 20 && QFileInfo::exists(source_)) {
            const auto resume = QSettings().value(resumeKey(), 0).toDouble();
            if (resume > 5 && resume < state.duration - 5)
                player_->seek(resume);
        }
    }
#ifdef _WIN32
    SYSTEM_POWER_STATUS power{};
    const bool knownPower = GetSystemPowerStatus(&power) != 0;
    EnhancementInputs inputs;
    inputs.rtxGpu = rtx_;
    inputs.hardwareDecodeD3D11 = state.d3d11Decode;
    inputs.hdrSource = state.hdr;
    inputs.onBattery = knownPower && power.ACLineStatus == 0;
    inputs.batterySaver = knownPower && power.SystemStatusFlag == 1;
    inputs.governorAllows = isVisible() && window() && window()->isExposed();
    inputs.sourceWidth = unsigned(state.width);
    inputs.sourceHeight = unsigned(state.height);
    inputs.presentWidth = unsigned(output_.width());
    inputs.presentHeight = unsigned(output_.height());
    const auto scale = DecideEnhancement(EnhancementMode::Auto, inputs).scale;
    if (scale != testedScale_) {
        testedScale_ = scale;
        if (scale != appliedScale_ && player_->setSuperResolution(scale))
            appliedScale_ = scale;
    }
#endif
    const auto subtitle = QString::fromStdString(state.subtitle);
    const auto size = QSize(state.width, state.height);
    const bool finished = state.ended && !ended_;
    ended_ = state.ended;
    if (loaded_ != state.loaded || paused_ != state.paused ||
        duration_ != state.duration || position_ != state.position || seekable_ != state.seekable ||
        muted_ != state.muted || volume_ != state.volume || speed_ != state.speed ||
        subtitle_ != subtitle || videoSize_ != size || chapterCount_ != state.chapterCount ||
        audioDelay_ != state.audioDelay || subtitleDelay_ != state.subtitleDelay ||
        loopStart_ != state.loopStart || loopEnd_ != state.loopEnd) {
        loaded_ = state.loaded;
        paused_ = state.paused;
        duration_ = state.duration;
        position_ = state.position;
        seekable_ = state.seekable;
        muted_ = state.muted;
        volume_ = state.volume;
        speed_ = state.speed;
        subtitle_ = subtitle;
        videoSize_ = size;
        chapterCount_ = state.chapterCount;
        audioDelay_ = state.audioDelay;
        subtitleDelay_ = state.subtitleDelay;
        loopStart_ = state.loopStart;
        loopEnd_ = state.loopEnd;
        emit playbackChanged();
    }
    if (finished)
        emit playbackEnded();
#endif
}

void VideoSurface::togglePlayback()
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_) {
        if (ended_ && seekable_)
            player_->seek(0);
        player_->setPaused(!paused_);
        poll();
    }
#endif
}

void VideoSurface::seek(double seconds)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_ && seekable_ && std::isfinite(seconds))
        player_->seek(std::clamp(seconds, 0., std::max(0., duration_)));
#else
    Q_UNUSED(seconds);
#endif
}

void VideoSurface::seekBy(double seconds)
{
    seek(position_ + seconds);
}

void VideoSurface::stepFrame(int direction)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_)
        player_->stepFrame(direction);
#else
    Q_UNUSED(direction);
#endif
}

void VideoSurface::setVolume(double percent)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_ && std::isfinite(percent)) {
        player_->setVolume(percent);
        poll();
    }
#else
    Q_UNUSED(percent);
#endif
}

void VideoSurface::toggleMute()
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_) {
        player_->toggleMute();
        poll();
    }
#endif
}

void VideoSurface::setSpeed(double rate)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_ && std::isfinite(rate)) {
        player_->setSpeed(rate);
        poll();
    }
#else
    Q_UNUSED(rate);
#endif
}

void VideoSurface::adjustDelay(bool subtitles, double seconds)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_ && std::isfinite(seconds)) {
        player_->adjustDelay(subtitles, seconds);
        poll();
    }
#else
    Q_UNUSED(subtitles);
    Q_UNUSED(seconds);
#endif
}

void VideoSurface::jumpChapter(int direction)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_ && chapterCount_ > 0)
        player_->jumpChapter(direction);
#else
    Q_UNUSED(direction);
#endif
}

void VideoSurface::toggleLoop()
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_ && seekable_) {
        player_->toggleLoop();
        poll();
    }
#endif
}

void VideoSurface::setZoom(double scale)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_ && std::isfinite(scale)) {
        zoom_ = std::clamp(scale, 1., 8.);
        player_->setZoom(zoom_);
        emit playbackChanged();
    }
#else
    Q_UNUSED(scale);
#endif
}

QVariantList VideoSurface::tracks(bool subtitles) const
{
    QVariantList result;
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_) {
        for (const auto &track : player_->tracks(subtitles))
            result.append(QVariantMap{{"id", qint64(track.id)},
                                      {"label", QString::fromStdString(track.label)},
                                      {"selected", track.selected}});
    }
#else
    Q_UNUSED(subtitles);
#endif
    return result;
}

void VideoSurface::selectTrack(bool subtitles, qint64 id)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_) {
        player_->selectTrack(subtitles, id);
        poll();
    }
#else
    Q_UNUSED(subtitles);
    Q_UNUSED(id);
#endif
}

QString VideoSurface::saveFrame()
{
#ifdef VETRO_QT_HAS_VIDEO
    if (player_ && loaded_) {
        const QDir directory(QStandardPaths::writableLocation(QStandardPaths::PicturesLocation));
        if (!directory.exists() && !QDir().mkpath(directory.absolutePath()))
            return {};
        const auto name = QFileInfo(source_).completeBaseName().left(80);
        const auto now = QDateTime::currentDateTime().toString("yyyyMMdd-HHmmss-zzz");
        const auto path = directory.filePath(name + "-" + now + ".png");
        if (!QFileInfo::exists(path) && player_->screenshot(path.toUtf8().toStdString()))
            return QDir::toNativeSeparators(path);
    }
#endif
    return {};
}

QString VideoSurface::resumeKey() const
{
    const auto file = QFileInfo(source_);
    const auto key = file.absoluteFilePath() + '|' + QString::number(file.size()) + '|'
                   + QString::number(file.lastModified().toMSecsSinceEpoch());
    return QStringLiteral("video/resume/") + QString::fromLatin1(QCryptographicHash::hash(key.toUtf8(),
                                                                                       QCryptographicHash::Sha256).toHex());
}

void VideoSurface::saveResume() const
{
    if (!rememberPosition_)
        return;
    if (!loaded_ || !seekable_ || duration_ <= 20 || !QFileInfo::exists(source_))
        return;
    QSettings settings;
    if (position_ > 5 && position_ < duration_ - 5)
        settings.setValue(resumeKey(), position_);
    else
        settings.remove(resumeKey());
}

void VideoSurface::requestPreview(double seconds)
{
#ifdef VETRO_QT_HAS_VIDEO
    if (!events_ || !seekable_ || !std::isfinite(seconds) || !QFileInfo::exists(source_))
        return;
    const auto events = events_;
    const auto serial = ++events->previewSerial;
    const auto clip = QFileInfo(source_).filesystemFilePath();
    const auto directory = QFileInfo(QCoreApplication::applicationDirPath()).filesystemFilePath();
    const auto target = std::clamp(seconds, 0., std::max(0., duration_ - .1));
    static QThreadPool pool;
    static const bool configured = [] { pool.setMaxThreadCount(1); pool.setThreadPriority(QThread::LowPriority); return true; }();
    Q_UNUSED(configured);
    pool.start([events, serial, clip, directory, target] {
        const auto cancelled = [&] { return events->previewSerial.load() != serial; };
        const auto frame = VideoPreview::cover(directory, clip, 336, cancelled, target);
        if (!frame || cancelled())
            return;
        const QImage image(frame->pixels.data(), int(frame->w), int(frame->h), int(frame->w * 4),
                           QImage::Format_RGB32);
        auto *receiver = events.get();
        QMetaObject::invokeMethod(receiver, [receiver, serial, image = image.copy()] {
            if (receiver->item && receiver->previewSerial.load() == serial) {
                receiver->item->previewFrame_ = image;
                emit receiver->item->previewChanged();
            }
        }, Qt::QueuedConnection);
    });
#else
    Q_UNUSED(seconds);
#endif
}

void VideoSurface::clearPreview()
{
#ifdef VETRO_QT_HAS_VIDEO
    if (events_)
        ++events_->previewSerial;
    if (!previewFrame_.isNull()) {
        previewFrame_ = {};
        emit previewChanged();
    }
#endif
}

#ifdef Q_OS_LINUX
void VideoSurface::geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    FrameView::geometryChange(newGeometry, oldGeometry);
    if (opened_ && !frameTimer_.isActive())
        frameTimer_.start();
}

void VideoSurface::softwareFrame()
{
#ifdef VETRO_QT_HAS_VIDEO
    if (!player_ || !opened_ || width() < 1 || height() < 1)
        return;
    QSize size{int(width()), int(height())};
    if (size.width() > 1280 || size.height() > 720)
        size.scale(1280, 720, Qt::KeepAspectRatio);
    if (size.isEmpty())
        return;
    QImage frame(size, QImage::Format_RGB32);
    if (frame.isNull() || !player_->renderSoftware(frame.bits(), size.width(), size.height(), size_t(frame.bytesPerLine())))
        return;
    // bgr0 leaves the top byte unspecified; Qt's RGB32 requires opaque pixels.
    auto *pixels = reinterpret_cast<quint32 *>(frame.bits());
    for (qsizetype i = 0; i < frame.sizeInBytes() / 4; ++i)
        pixels[i] |= 0xff000000u;
    setImage(frame);
#endif
}
#else
QQuickRhiItemRenderer *VideoSurface::createRenderer()
{
#ifdef VETRO_QT_HAS_VIDEO
    return new VideoRenderer;
#else
    return nullptr;
#endif
}
#endif

} // namespace vetro
