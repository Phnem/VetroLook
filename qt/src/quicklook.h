// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QString>
#include <memory>

class QQmlApplicationEngine;
class QQuickWindow;
class QScreen;

namespace vetro {

class QuickLook final : public QObject {
    Q_OBJECT
public:
    explicit QuickLook(bool fromExplorer);
    ~QuickLook() override;

    static bool canPreview(const QString &file);
    bool showFile(const QString &file, QScreen *screen);
    bool visible() const;
    QQuickWindow *window() const { return window_; }

    Q_INVOKABLE void dismiss();
    Q_INVOKABLE void openInViewer();

private:
    struct Media;
    bool loadWindow();
    void openFirstPage();

    const bool fromExplorer_;
    QString file_;
    std::unique_ptr<Media> media_;
    std::unique_ptr<QQmlApplicationEngine> engine_;
    QQuickWindow *window_ = nullptr;
};

#ifdef Q_OS_WIN
int runExplorerQuickLook();
#endif

} // namespace vetro
