// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QPointer>
#include <QVariantAnimation>
#include <QWindow>
#include <qqmlintegration.h>

namespace vetro {

class WindowMotion : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QWindow *window READ window WRITE setWindow NOTIFY windowChanged)
    Q_PROPERTY(bool running READ running NOTIFY runningChanged)
    Q_PROPERTY(qreal contentScale READ contentScale NOTIFY contentScaleChanged)
    Q_PROPERTY(bool pictureInPicture READ pictureInPicture NOTIFY pictureInPictureChanged)

public:
    explicit WindowMotion(QObject *parent = nullptr);
    QWindow *window() const { return window_; }
    void setWindow(QWindow *window);
    bool running() const { return running_; }
    qreal contentScale() const { return contentScale_; }
    bool pictureInPicture() const { return pictureInPicture_; }

    Q_INVOKABLE void toggleFullScreen();
    Q_INVOKABLE void toggleMaximized();
    Q_INVOKABLE void togglePictureInPicture(const QSize &videoSize);
    Q_INVOKABLE void leavePictureInPicture();
    Q_INVOKABLE void togglePictureInPicturePin();

signals:
    void windowChanged();
    void runningChanged();
    void contentScaleChanged();
    void pictureInPictureChanged();

private:
    void transition(QWindow::Visibility target);
    void rememberBounds();

    QPointer<QWindow> window_;
    QVariantAnimation animation_;
    QRect windowedBounds_;
    QWindow::Visibility beforeFullScreen_ = QWindow::Windowed;
    QWindow::Visibility destination_ = QWindow::Windowed;
    QWindow::Visibility beforePip_ = QWindow::Windowed;
    QRect beforePipBounds_;
    QSize beforePipMinimum_;
    bool wasOnTop_ = false;
    bool pictureInPicture_ = false;
    bool running_ = false;
    bool compositorGeometry_ = false;
    qreal contentScale_ = 1;
};

}  // namespace vetro
