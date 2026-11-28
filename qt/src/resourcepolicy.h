// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QObject>
#include <QPointer>
#include <QTimer>

class QQuickWindow;

namespace vetro {

class MediaBackend;

// How much of the machine the viewer takes. In the foreground the system
// decides; hidden, the process asks for efficiency (EcoQoS on Windows), gives
// back decoded frames and its working set, and it does the same whenever the
// system reports low memory. It never lifts a limit somebody else set, such as
// Efficiency mode chosen in Task Manager.
class ResourcePolicy final : public QObject {
    Q_OBJECT
public:
    ResourcePolicy(QQuickWindow &window, MediaBackend &backend, QObject *parent = nullptr);
    ~ResourcePolicy() override;

    bool background() const { return background_; }

private:
    void update();
    void enterBackground();
    void leaveBackground();
    void trim();
    void checkMemory();

    QPointer<QQuickWindow> window_;
    MediaBackend &backend_;
    QTimer settle_, memory_;
    bool background_ = false;
    bool throttledByUs_ = false;
    bool loweredByUs_ = false;
    void *lowMemory_ = nullptr;
};

}  // namespace vetro
