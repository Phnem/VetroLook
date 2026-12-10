// SPDX-License-Identifier: GPL-3.0-or-later
#include "quicklook.h"
#include "explorer.h"

#include <QCursor>
#include <QDir>
#include <QGuiApplication>
#include <QLocale>
#include <QScreen>
#include <QSettings>
#include <QTimer>
#include <shellapi.h>

namespace vetro {
namespace {

constexpr wchar_t listenerClass[] = L"VetroLook.QuickLook.Listener";
constexpr UINT trayMessage = WM_APP + 1;
constexpr UINT previewMessage = WM_APP + 2;
constexpr wchar_t runKey[] = L"HKEY_CURRENT_USER\\Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr auto runName = "VetroLookQuickLook";

QScreen *explorerScreen(HWND explorer)
{
    MONITORINFOEXW info{};
    info.cbSize = sizeof(info);
    const auto monitor = MonitorFromWindow(explorer, MONITOR_DEFAULTTONEAREST);
    if (GetMonitorInfoW(monitor, reinterpret_cast<MONITORINFO *>(&info))) {
        const auto device = QString::fromWCharArray(info.szDevice);
        for (auto *screen : QGuiApplication::screens()) {
            if (screen->name() == device)
                return screen;
        }
    }
    return QGuiApplication::screenAt(QCursor::pos());
}

class ExplorerQuickLook {
public:
    ExplorerQuickLook()
    {
        timer_.setInterval(150);
        QObject::connect(&timer_, &QTimer::timeout, &timer_, [this] { refreshSelection(); });
    }

    ~ExplorerQuickLook()
    {
        if (hook_)
            UnhookWindowsHookEx(hook_);
        current_ = nullptr;
        if (window_) {
            auto icon = trayIcon();
            Shell_NotifyIconW(NIM_DELETE, &icon);
            DestroyWindow(window_);
        }
        if (mutex_)
            CloseHandle(mutex_);
    }

    int run()
    {
        mutex_ = CreateMutexW(nullptr, FALSE, L"Local\\VetroLook.QuickLook");
        if (mutex_ && GetLastError() == ERROR_ALREADY_EXISTS)
            return 0;
        if (!mutex_)
            return error();

        const auto instance = GetModuleHandleW(nullptr);
        WNDCLASSW type{};
        type.hInstance = instance;
        type.lpszClassName = listenerClass;
        type.lpfnWndProc = windowProc;
        if (!RegisterClassW(&type))
            return error();
        current_ = this;
        window_ = CreateWindowExW(WS_EX_TOOLWINDOW, listenerClass, L"Vetro Look Quick Look",
                                  WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, instance, nullptr);
        if (!window_)
            return error();
        taskbarCreated_ = RegisterWindowMessageW(L"TaskbarCreated");
        hook_ = SetWindowsHookExW(WH_KEYBOARD_LL, keyboardProc, instance, 0);
        if (!hook_ || !showIcon())
            return error();

        QGuiApplication::setQuitOnLastWindowClosed(false);
        return QCoreApplication::exec();
    }

private:
    static int error()
    {
        qWarning("Could not start Explorer Quick Look (Windows error %lu).", GetLastError());
        return 1;
    }

    NOTIFYICONDATAW trayIcon() const
    {
        NOTIFYICONDATAW icon{};
        icon.cbSize = sizeof(icon);
        icon.hWnd = window_;
        icon.uID = 1;
        icon.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
        icon.uCallbackMessage = trayMessage;
        icon.hIcon = LoadIconW(GetModuleHandleW(nullptr), L"IDI_ICON1");
        if (!icon.hIcon)
            icon.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
        wcscpy_s(icon.szTip, L"Vetro Look Quick Look");
        return icon;
    }

    bool showIcon() const
    {
        auto icon = trayIcon();
        return Shell_NotifyIconW(NIM_ADD, &icon);
    }

    void showTrayMenu()
    {
        const bool russian = QLocale::system().language() == QLocale::Russian;
        QSettings registry(QString::fromWCharArray(runKey), QSettings::NativeFormat);
        const auto command = QStringLiteral("\"%1\" --quicklook-listen")
                                 .arg(QDir::toNativeSeparators(QCoreApplication::applicationFilePath()));
        const bool atLogin = registry.value(runName).toString() == command;
        const auto menu = CreatePopupMenu();
        if (!menu)
            return;
        AppendMenuW(menu, MF_STRING | (atLogin ? MF_CHECKED : MF_UNCHECKED), 1,
                    russian ? L"Запускать вместе с Windows" : L"Start with Windows");
        AppendMenuW(menu, MF_STRING, 2, russian ? L"Выйти из Quick Look" : L"Quit Quick Look");
        POINT cursor{};
        GetCursorPos(&cursor);
        SetForegroundWindow(window_);
        const auto action = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_NONOTIFY | TPM_RIGHTBUTTON,
                                           cursor.x, cursor.y, 0, window_, nullptr);
        DestroyMenu(menu);
        PostMessageW(window_, WM_NULL, 0, 0);
        if (action == 1) {
            if (atLogin)
                registry.remove(runName);
            else
                registry.setValue(runName, command);
            registry.sync();
        } else if (action == 2) {
            QCoreApplication::quit();
        }
    }

    void dismiss()
    {
        timer_.stop();
        explorer_ = nullptr;
        preview_.dismiss();
    }

    void toggle(HWND explorer)
    {
        if (preview_.visible()) {
            dismiss();
            return;
        }
        if (GetForegroundWindow() != explorer || !ExplorerCanPreview(explorer))
            return;
        const auto file = QString::fromStdWString(ExplorerSelection(explorer));
        if (file.isEmpty() || !preview_.showFile(file, explorerScreen(explorer)))
            return;
        explorer_ = explorer;
        selection_ = file;
        timer_.start();
    }

    void refreshSelection()
    {
        if (!preview_.visible() || GetForegroundWindow() != explorer_) {
            dismiss();
            return;
        }
        if (!ExplorerCanPreview(explorer_)) {
            dismiss();
            return;
        }
        const auto file = QString::fromStdWString(ExplorerSelection(explorer_));
        if (file == selection_)
            return;
        if (file.isEmpty() || !preview_.showFile(file, nullptr))
            dismiss();
        else
            selection_ = file;
    }

    static LRESULT CALLBACK windowProc(HWND hwnd, UINT message, WPARAM wp, LPARAM lp)
    {
        auto *self = current_;
        if (!self)
            return DefWindowProcW(hwnd, message, wp, lp);
        if (message == previewMessage) {
            if (wp == VK_SPACE)
                self->toggle(reinterpret_cast<HWND>(lp));
            else
                self->dismiss();
            return 0;
        }
        if (message == trayMessage && (lp == WM_RBUTTONUP || lp == WM_CONTEXTMENU)) {
            self->showTrayMenu();
            return 0;
        }
        if (message == WM_CLOSE || (message == WM_ENDSESSION && wp)) {
            QCoreApplication::quit();
            return 0;
        }
        if (self->taskbarCreated_ && message == self->taskbarCreated_) {
            self->showIcon();
            return 0;
        }
        return DefWindowProcW(hwnd, message, wp, lp);
    }

    static LRESULT CALLBACK keyboardProc(int code, WPARAM message, LPARAM data)
    {
        auto *self = current_;
        if (code != HC_ACTION || !self)
            return CallNextHookEx(nullptr, code, message, data);

        const DWORD key = reinterpret_cast<const KBDLLHOOKSTRUCT *>(data)->vkCode;
        if (key != VK_SPACE && key != VK_ESCAPE)
            return CallNextHookEx(nullptr, code, message, data);

        bool &held = key == VK_SPACE ? self->spaceHeld_ : self->escapeHeld_;
        if (message == WM_KEYUP || message == WM_SYSKEYUP) {
            if (held) {
                held = false;
                return 1;
            }
        } else if (held) {
            return 1;
        } else if (message == WM_KEYDOWN && !(GetAsyncKeyState(VK_CONTROL) & 0x8000) &&
                   !(GetAsyncKeyState(VK_MENU) & 0x8000) && !(GetAsyncKeyState(VK_SHIFT) & 0x8000) &&
                   !(GetAsyncKeyState(VK_LWIN) & 0x8000) && !(GetAsyncKeyState(VK_RWIN) & 0x8000)) {
            const auto foreground = GetForegroundWindow();
            const bool close = key == VK_ESCAPE && self->preview_.visible() && foreground == self->explorer_;
            const bool openOrClose = key == VK_SPACE && ExplorerCanPreview(foreground);
            // Keep COM and the Qt window out of the low-level keyboard callback.
            if ((close || openOrClose) &&
                PostMessageW(self->window_, previewMessage, key, reinterpret_cast<LPARAM>(foreground))) {
                held = true;
                return 1;
            }
        }
        return CallNextHookEx(nullptr, code, message, data);
    }

    inline static ExplorerQuickLook *current_ = nullptr;
    QuickLook preview_{true};
    QTimer timer_;
    QString selection_;
    HANDLE mutex_ = nullptr;
    HWND window_ = nullptr;
    HWND explorer_ = nullptr;
    HHOOK hook_ = nullptr;
    UINT taskbarCreated_ = 0;
    bool spaceHeld_ = false;
    bool escapeHeld_ = false;
};

} // namespace

int runExplorerQuickLook()
{
    const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    if (FAILED(apartment))
        return 1;
    int code = 1;
    {
        ExplorerQuickLook listener;
        code = listener.run();
    }
    CoUninitialize();
    return code;
}

} // namespace vetro
