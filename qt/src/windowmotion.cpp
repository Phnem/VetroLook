// SPDX-License-Identifier: GPL-3.0-or-later
#include "windowmotion.h"

#include <QGuiApplication>
#include <QScreen>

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
    if (window_ && !running_ && window_->visibility() == QWindow::Windowed)
        windowedBounds_ = window_->geometry();
}

void WindowMotion::toggleFullScreen()
{
    if (!window_ || running_)
        return;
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
    if (window_->visibility() == QWindow::FullScreen)
        toggleFullScreen();
    else
        transition(window_->visibility() == QWindow::Maximized ? QWindow::Windowed : QWindow::Maximized);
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
