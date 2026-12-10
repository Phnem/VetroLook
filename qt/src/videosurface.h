// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QtGlobal>
#ifdef Q_OS_LINUX
#include "frameview.h"
#else
#include <QQuickRhiItem>
#endif
#include <QImage>
#include <QTimer>
#include <QVariantList>
#include <qqmlintegration.h>
#include <memory>

namespace vetro {

class VideoPreview;
class VideoRenderer;
struct VideoEvents;

#ifdef Q_OS_LINUX
class VideoSurface : public FrameView {
#else
class VideoSurface : public QQuickRhiItem {
#endif
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(bool rememberPosition MEMBER rememberPosition_)
    Q_PROPERTY(QString errorText READ errorText NOTIFY playbackChanged)
    Q_PROPERTY(double position READ position NOTIFY playbackChanged)
    Q_PROPERTY(double duration READ duration NOTIFY playbackChanged)
    Q_PROPERTY(bool paused READ paused NOTIFY playbackChanged)
    Q_PROPERTY(bool playingVideo READ playingVideo NOTIFY playbackChanged)
    Q_PROPERTY(bool seekable MEMBER seekable_ NOTIFY playbackChanged)
    Q_PROPERTY(bool muted MEMBER muted_ NOTIFY playbackChanged)
    Q_PROPERTY(double volume MEMBER volume_ NOTIFY playbackChanged)
    Q_PROPERTY(double speed MEMBER speed_ NOTIFY playbackChanged)
    Q_PROPERTY(double audioDelay MEMBER audioDelay_ NOTIFY playbackChanged)
    Q_PROPERTY(double subtitleDelay MEMBER subtitleDelay_ NOTIFY playbackChanged)
    Q_PROPERTY(int chapterCount MEMBER chapterCount_ NOTIFY playbackChanged)
    Q_PROPERTY(double loopStart MEMBER loopStart_ NOTIFY playbackChanged)
    Q_PROPERTY(double loopEnd MEMBER loopEnd_ NOTIFY playbackChanged)
    Q_PROPERTY(QString subtitle MEMBER subtitle_ NOTIFY playbackChanged)
    Q_PROPERTY(QSize videoSize MEMBER videoSize_ NOTIFY playbackChanged)
    Q_PROPERTY(double zoom MEMBER zoom_ NOTIFY playbackChanged)
    Q_PROPERTY(QImage previewFrame READ previewFrame NOTIFY previewChanged)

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
    QImage previewFrame() const { return previewFrame_; }

    void setSource(const QString &path);
    Q_INVOKABLE void retry();
    Q_INVOKABLE void togglePlayback();
    Q_INVOKABLE void seek(double seconds);
    Q_INVOKABLE void seekBy(double seconds);
    Q_INVOKABLE void stepFrame(int direction);
    Q_INVOKABLE void setVolume(double percent);
    Q_INVOKABLE void toggleMute();
    Q_INVOKABLE void setSpeed(double rate);
    Q_INVOKABLE void adjustDelay(bool subtitles, double seconds);
    Q_INVOKABLE void jumpChapter(int direction);
    Q_INVOKABLE void toggleLoop();
    Q_INVOKABLE void setZoom(double scale);
    Q_INVOKABLE QString saveFrame();
    Q_INVOKABLE QVariantList tracks(bool subtitles) const;
    Q_INVOKABLE void selectTrack(bool subtitles, qint64 id);
    Q_INVOKABLE void requestPreview(double seconds);
    Q_INVOKABLE void clearPreview();
#ifdef Q_OS_LINUX
protected:
    void geometryChange(const QRectF &newGeometry, const QRectF &oldGeometry) override;
#else
    QQuickRhiItemRenderer *createRenderer() override;
#endif

signals:
    void sourceChanged();
    void playbackChanged();
    void playbackEnded();
    void previewChanged();

private:
    friend class VideoRenderer;
    void failed(const QString &message);
    void attached(bool rtx, const QSize &pixels);
    void poll();
    void saveResume() const;
    QString resumeKey() const;
#ifdef Q_OS_LINUX
    void softwareFrame();
    QTimer frameTimer_;
#endif

    std::shared_ptr<VideoEvents> events_;
    std::shared_ptr<VideoPreview> player_;
    QString source_, error_, subtitle_;
    bool rememberPosition_ = true;
    QTimer timer_;
    QTimer startupTimer_;
    QSize output_;
    QSize videoSize_;
    QImage previewFrame_;
    double position_ = 0, duration_ = 0, appliedScale_ = 1, testedScale_ = 1;
    double volume_ = 100, speed_ = 1, audioDelay_ = 0, subtitleDelay_ = 0;
    double loopStart_ = -1, loopEnd_ = -1, zoom_ = 1;
    int chapterCount_ = 0;
    bool loaded_ = false, paused_ = false, rtx_ = false, opened_ = false;
    bool seekable_ = false, muted_ = false, ended_ = false;
    bool hardwareDecoding_ = false;
};

} // namespace vetro
