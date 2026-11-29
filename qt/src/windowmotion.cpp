// SPDX-License-Identifier: GPL-3.0-or-later
#include "windowmotion.h"

#include <QGuiApplication>
#include <QScreen>
#include <algorithm>

namespace vetro {

WindowMotion::WindowMotion(QObject *parent) : QObject(parent)
{
    animation_.setDuration(235);
    animation_.setEasingCurve(QEasingCurve::InOutCubic);
    connect(&animation_, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        if (compositorGeometry_) {
            contentScale_ = value.toReal();
            emit contentScaleChanged();
        } else if (window_ && running_ && value.toRect().isValid()) {
            window_->setGeometry(value.toRect());
        }
    });
    connect(&animation_, &QVariantAnimation::finished, this, [this] {
        if (window_ && !compositorGeometry_ && destination_ != QWindow::Windowed)
            window_->setVisibility(destination_);
        running_ = false;
        rememberBounds();
        emit runningChanged();
    });
}

void WindowMotion::setWindow(QWindow *window)
{
    if (window_ == window)
        return;
    if (window_)
        disconnect(window_, nullptr, this, nullptr);
    window_ = window;
    if (window_) {
        connect(window_, &QWindow::xChanged, this, &WindowMotion::rememberBounds);
        connect(window_, &QWindow::yChanged, this, &WindowMotion::rememberBounds);
        connect(window_, &QWindow::widthChanged, this, &WindowMotion::rememberBounds);
        connect(window_, &QWindow::heightChanged, this, &WindowMotion::rememberBounds);
        rememberBounds();
    }
    emit windowChanged();
}

void WindowMotion::rememberBounds()
{
    if (window_ && !running_ && !pictureInPicture_ && window_->visibility() == QWindow::Windowed)
        windowedBounds_ = window_->geometry();
}

void WindowMotion::toggleFullScreen()
{
    if (!window_ || running_)
        return;
    if (pictureInPicture_) {
        leavePictureInPicture();
        return;
    }
    if (window_->visibility() == QWindow::FullScreen) {
        transition(beforeFullScreen_);
        return;
    }
    beforeFullScreen_ = window_->visibility() == QWindow::Maximized ? QWindow::Maximized : QWindow::Windowed;
    transition(QWindow::FullScreen);
}

void WindowMotion::toggleMaximized()
{
    if (!window_ || running_)
        return;
    if (pictureInPicture_) {
        leavePictureInPicture();
        return;
    }
    if (window_->visibility() == QWindow::FullScreen)
        toggleFullScreen();
    else
        transition(window_->visibility() == QWindow::Maximized ? QWindow::Windowed : QWindow::Maximized);
}

void WindowMotion::togglePictureInPicture(const QSize &videoSize)
{
    if (!window_ || running_ || !window_->screen())
        return;
    if (pictureInPicture_) {
        leavePictureInPicture();
        return;
    }
    rememberBounds();
    beforePip_ = window_->visibility();
    beforePipBounds_ = windowedBounds_;
    beforePipMinimum_ = window_->minimumSize();
    wasOnTop_ = window_->flags().testFlag(Qt::WindowStaysOnTopHint);
    pictureInPicture_ = true;

    const auto area = window_->screen()->availableGeometry();
    QSize size = videoSize.isEmpty() ? QSize(16, 9) : videoSize;
    size.scale(QSize(std::min(420, area.width()), std::min(360, area.height())), Qt::KeepAspectRatio);
    size = size.expandedTo(QSize(250, 144));
    window_->setMinimumSize(QSize(250, 144));
    window_->setFlag(Qt::WindowStaysOnTopHint, true);
    window_->showNormal();
    window_->setGeometry(QRect(area.bottomRight() - QPoint(size.width() + 20, size.height() + 20), size));
    emit pictureInPictureChanged();
}

void WindowMotion::leavePictureInPicture()
{
    if (!window_ || !pictureInPicture_)
        return;
    window_->setFlag(Qt::WindowStaysOnTopHint, wasOnTop_);
    window_->setMinimumSize(beforePipMinimum_);
    window_->showNormal();
    if (beforePipBounds_.isValid())
        window_->setGeometry(beforePipBounds_);
    pictureInPicture_ = false;
    if (beforePip_ == QWindow::Maximized || beforePip_ == QWindow::FullScreen)
        window_->setVisibility(beforePip_);
    emit pictureInPictureChanged();
}

void WindowMotion::togglePictureInPicturePin()
{
    if (!window_ || !pictureInPicture_)
        return;
    const auto bounds = window_->geometry();
    window_->setFlag(Qt::WindowStaysOnTopHint, !window_->flags().testFlag(Qt::WindowStaysOnTopHint));
    window_->showNormal();
    window_->setGeometry(bounds);
}

void WindowMotion::transition(QWindow::Visibility target)
{
    const auto *screen = window_->screen();
    if (!screen)
        return;
    rememberBounds();
    destination_ = target;
    running_ = true;
    emit runningChanged();
    compositorGeometry_ = QGuiApplication::platformName().startsWith(QLatin1String("wayland"));

    if (compositorGeometry_) {
        // Wayland leaves placement to the compositor. Ease the contents in
        // while the compositor applies the native visibility state.
        window_->setVisibility(target);
        animation_.setStartValue(.965);
        animation_.setEndValue(1.0);
    } else {
        const QRect from = window_->geometry();
        const QRect to = target == QWindow::FullScreen ? screen->geometry()
                       : target == QWindow::Maximized ? screen->availableGeometry()
                       : windowedBounds_.isValid() ? windowedBounds_ : from;
        if (window_->visibility() != QWindow::Windowed) {
            window_->showNormal();
            window_->setGeometry(from);
        }
        animation_.setStartValue(from);
        animation_.setEndValue(to);
    }
    animation_.start();
}

}  // namespace vetro
