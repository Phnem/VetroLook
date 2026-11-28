// SPDX-License-Identifier: GPL-3.0-or-later
#include "resourcepolicy.h"
#include "mediabackend.h"

#include <QGuiApplication>
#include <QQuickWindow>

#ifdef _WIN32
#include <windows.h>
#elif defined(__GLIBC__)
#include <malloc.h>
#endif

namespace vetro {
namespace {

#ifdef _WIN32
bool readThrottling(PROCESS_POWER_THROTTLING_STATE &state)
{
    state = {};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    return GetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state)) != 0;
}

bool writeThrottling(ULONG control, ULONG state)
{
    PROCESS_POWER_THROTTLING_STATE value{};
    value.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    value.ControlMask = control;
    value.StateMask = state;
    return SetProcessInformation(GetCurrentProcess(), ProcessPowerThrottling, &value, sizeof(value)) != 0;
}
#endif

}  // namespace

ResourcePolicy::ResourcePolicy(QQuickWindow &window, MediaBackend &backend, QObject *parent)
    : QObject(parent), window_(&window), backend_(backend)
{
    // A quick Alt+Tab is not a reason to drop the frame cache.
    settle_.setSingleShot(true);
    settle_.setInterval(1500);
    connect(&settle_, &QTimer::timeout, this, &ResourcePolicy::update);
    connect(&window, &QWindow::visibilityChanged, this, [this] { settle_.start(); });
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this] { settle_.start(); });

#ifdef _WIN32
    lowMemory_ = CreateMemoryResourceNotification(LowMemoryResourceNotification);
#endif
    memory_.setInterval(5000);
    memory_.setTimerType(Qt::VeryCoarseTimer);
    connect(&memory_, &QTimer::timeout, this, &ResourcePolicy::checkMemory);
    memory_.start();
}

ResourcePolicy::~ResourcePolicy()
{
#ifdef _WIN32
    if (lowMemory_)
        CloseHandle(lowMemory_);
#endif
}

void ResourcePolicy::update()
{
    if (!window_)
        return;
    const auto visibility = window_->visibility();
    const bool hidden = visibility == QWindow::Minimized || visibility == QWindow::Hidden || !window_->isVisible();
    if (hidden && !background_)
        enterBackground();
    else if (!hidden && background_)
        leaveBackground();
}

void ResourcePolicy::enterBackground()
{
    background_ = true;
#ifdef _WIN32
    PROCESS_POWER_THROTTLING_STATE state;
    // Efficiency mode already chosen by the user or the system stays theirs.
    if (readThrottling(state) && !(state.ControlMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED)) {
        throttledByUs_ = writeThrottling(PROCESS_POWER_THROTTLING_EXECUTION_SPEED,
                                         PROCESS_POWER_THROTTLING_EXECUTION_SPEED);
    }
    if (GetPriorityClass(GetCurrentProcess()) == NORMAL_PRIORITY_CLASS)
        loweredByUs_ = SetPriorityClass(GetCurrentProcess(), BELOW_NORMAL_PRIORITY_CLASS) != 0;
#endif
    trim();
}

void ResourcePolicy::leaveBackground()
{
    background_ = false;
#ifdef _WIN32
    if (throttledByUs_) {
        PROCESS_POWER_THROTTLING_STATE state;
        // Only undo our own request: if the mask changed since, someone else owns it.
        if (readThrottling(state) && (state.StateMask & PROCESS_POWER_THROTTLING_EXECUTION_SPEED))
            writeThrottling(0, 0);
        throttledByUs_ = false;
    }
    if (loweredByUs_) {
        if (GetPriorityClass(GetCurrentProcess()) == BELOW_NORMAL_PRIORITY_CLASS)
            SetPriorityClass(GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
        loweredByUs_ = false;
    }
#endif
}

void ResourcePolicy::trim()
{
    backend_.trimMemory();
    if (window_)
        window_->releaseResources();
#ifdef _WIN32
    // Pages come back on demand; the number in Task Manager stops claiming
    // memory a hidden viewer does not use.
    SetProcessWorkingSetSize(GetCurrentProcess(), SIZE_T(-1), SIZE_T(-1));
#elif defined(__GLIBC__)
    malloc_trim(0);
#endif
}

void ResourcePolicy::checkMemory()
{
#ifdef _WIN32
    BOOL low = FALSE;
    if (lowMemory_ && QueryMemoryResourceNotification(lowMemory_, &low) && low)
        trim();
#endif
}

}  // namespace vetro
