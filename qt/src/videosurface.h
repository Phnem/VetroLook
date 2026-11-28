// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QtGlobal>
#ifdef Q_OS_LINUX
#include <QQuickFramebufferObject>
#else
#include <QQuickRhiItem>
#endif
#include <QTimer>
#include <qqmlintegration.h>
#include <memory>

namespace vetro {

class VideoPreview;
class VideoRenderer;
struct VideoEvents;

#ifdef Q_OS_LINUX
using VideoItem = QQuickFramebufferObject;
using VideoItemRenderer = QQuickFramebufferObject::Renderer;
#else
using VideoItem = QQuickRhiItem;
using VideoItemRenderer = QQuickRhiItemRenderer;
#endif

class VideoSurface : public VideoItem {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(QString errorText READ errorText NOTIFY playbackChanged)
    Q_PROPERTY(double position READ position NOTIFY playbackChanged)
    Q_PROPERTY(double duration READ duration NOTIFY playbackChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY playbackChanged)
    Q_PROPERTY(bool playingVideo READ playingVideo NOTIFY playbackChanged)

public:
    explicit VideoSurface(QQuickItem *parent = nullptr);
    ~VideoSurface() override;
    QString source() const { return source_; }
    QString errorText() const { return error_; }
    double position() const { return position_; }
    double duration() const { return duration_; }
    bool paused() const { return paused_; }
    bool playingVideo() const { return loaded_; }
    bool hardwareDecoding() const { return hardwareDecoding_; }
    bool superResolutionRequested() const { return appliedScale_ > 1; }

    void setSource(const QString &path);
    Q_INVOKABLE void togglePlayback();
    Q_INVOKABLE void seek(double seconds);
#ifdef Q_OS_LINUX
    VideoItemRenderer *createRenderer() const override;
#else
    VideoItemRenderer *createRenderer() override;
#endif

signals:
    void sourceChanged();
    void playbackChanged();

private:
    friend class VideoRenderer;
    void failed(const QString &message);
    void attached(bool rtx, const QSize &pixels);
    void poll();

    std::shared_ptr<VideoEvents> events_;
    std::shared_ptr<VideoPreview> player_;
    QString source_, error_;
    QTimer timer_;
    QTimer startupTimer_;
    QSize output_;
    double position_ = 0, duration_ = 0, appliedScale_ = 1, testedScale_ = 1;
    bool loaded_ = false, paused_ = false, rtx_ = false, opened_ = false;
    bool hardwareDecoding_ = false;
};

} // namespace vetro
