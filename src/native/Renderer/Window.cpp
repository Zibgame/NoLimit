#include <NoLimit/Renderer/Window.hpp>
#include <NoLimit/Core/Keybind.hpp>
namespace nolimit::renderer {
namespace {
constexpr wchar_t class_name[] = L"NoLimit.NativeWindow";
constexpr int edit_hotkey = 1, quit_hotkey = 2;
constexpr UINT_PTR topmost_timer = 1;
constexpr UINT topmost_interval_ms = 500;
constexpr LONG_PTR windowed_style = WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX | WS_MAXIMIZEBOX;
void set_style(HWND window, int index, LONG_PTR value) {
    SetLastError(0);
    if (!SetWindowLongPtrW(window, index, value) && GetLastError())
        throw std::runtime_error("SetWindowLongPtrW failed");
}
}
Window::Window(const int width, const int height, const WindowMode mode) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSEXW wc{}; wc.cbSize=sizeof(WNDCLASSEXW);
    wc.lpfnWndProc = procedure;
    wc.hInstance = instance_;
    wc.lpszClassName = class_name;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&wc)) throw std::runtime_error("RegisterClassExW failed");
    hwnd_ = CreateWindowExW(WS_EX_NOREDIRECTIONBITMAP, class_name, L"NoLimit - Vision",
                           static_cast<DWORD>(windowed_style),
                           120, 100, width, height, nullptr, nullptr, instance_, this);
    try {
        if (!hwnd_) throw std::runtime_error("CreateWindowExW failed");
        if (!GetWindowRect(hwnd_, &windowed_bounds_)) throw std::runtime_error("GetWindowRect failed");
        set_mode(mode);
        RAWINPUTDEVICE mouse{0x01,0x02,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,hwnd_};
        // Keep legacy input enabled. If registration fails, polling remains available.
        RegisterRawInputDevices(&mouse,1,sizeof(mouse));
    } catch (...) {
        disable_hotkeys();
        if (hwnd_) DestroyWindow(hwnd_);
        UnregisterClassW(class_name, instance_);
        throw;
    }
}
Window::~Window() {
    disable_hotkeys();
    if (hwnd_ && IsWindow(hwnd_)) {
        if (topmost_timer_) KillTimer(hwnd_, topmost_timer);
        DestroyWindow(hwnd_);
    }
    UnregisterClassW(class_name, instance_);
}
void Window::enable_hotkeys() {
    if (hotkeys_) return;
    if (!RegisterHotKey(hwnd_, edit_hotkey, MOD_NOREPEAT, VK_F8))
        throw std::runtime_error("F8 is already registered. Close the other NoLimit instance or use --windowed.");
    if (!RegisterHotKey(hwnd_, quit_hotkey, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'Q')) {
        UnregisterHotKey(hwnd_, edit_hotkey);
        throw std::runtime_error("Ctrl+Alt+Q is already registered. Use --windowed.");
    }
    hotkeys_ = true;
}
void Window::disable_hotkeys() noexcept {
    if (!hotkeys_) return;
    UnregisterHotKey(hwnd_, edit_hotkey);
    UnregisterHotKey(hwnd_, quit_hotkey);
    hotkeys_ = false;
}
void Window::set_monitor(HMONITOR monitor) {
    MONITORINFO info{};info.cbSize=sizeof(info);
    if(!GetMonitorInfoW(monitor,&info))throw std::runtime_error("Invalid capture monitor");
    monitor_=monitor;
    if(overlay())fit_monitor();
}
void Window::fit_monitor() {
    MONITORINFO monitor{}; monitor.cbSize=sizeof(monitor);
    // A hot-unplugged display invalidates the selected handle. Fall back to
    // the nearest monitor instead of terminating the overlay.
    HMONITOR target=monitor_;
    if (!target || !GetMonitorInfoW(target, &monitor)) {
        target=MonitorFromWindow(hwnd_, MONITOR_DEFAULTTONEAREST);
        if (!target || !GetMonitorInfoW(target, &monitor)) {
            target=MonitorFromPoint(POINT{0,0}, MONITOR_DEFAULTTOPRIMARY);
            if (!target || !GetMonitorInfoW(target, &monitor))
                throw std::runtime_error("GetMonitorInfoW failed");
        }
        monitor_=target;
    }
    const auto& r=monitor.rcMonitor;
    const auto z_order=overlay() && always_on_top_ ? HWND_TOPMOST : HWND_NOTOPMOST;
    if (!SetWindowPos(hwnd_, z_order, r.left, r.top, r.right-r.left, r.bottom-r.top,
                      SWP_FRAMECHANGED | SWP_NOACTIVATE))
        throw std::runtime_error("Cannot fit overlay to monitor");
}
void Window::assert_topmost() {
    // Periodic best-effort reassertion: another topmost window can be placed
    // above the overlay after Alt+Tab or a foreground application switch.
    if (!hwnd_ || !overlay() || !always_on_top_ || !IsWindowVisible(hwnd_)) return;
    if ((GetWindowLongPtrW(hwnd_, GWL_EXSTYLE) & WS_EX_TOPMOST) &&
        !GetWindow(hwnd_, GW_HWNDPREV)) return;
    SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0,
                 SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}
void Window::update_topmost_timer() {
    const bool active=hwnd_ && overlay() && always_on_top_;
    if (active && !topmost_timer_)
        topmost_timer_=SetTimer(hwnd_, topmost_timer, topmost_interval_ms, nullptr);
    else if (!active && topmost_timer_) {
        KillTimer(hwnd_, topmost_timer_);
        topmost_timer_=0;
    }
}
void Window::set_always_on_top(const bool enabled) {
    if (always_on_top_ == enabled) {
        update_topmost_timer();
        return;
    }
    always_on_top_=enabled;
    update_topmost_timer();
    if (!hwnd_ || !overlay()) return;
    if (!SetWindowPos(hwnd_, enabled ? HWND_TOPMOST : HWND_NOTOPMOST, 0, 0, 0, 0,
                      SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE))
        throw std::runtime_error("Cannot update overlay topmost mode");
}
void Window::set_mode(const WindowMode mode) {
    if (mode == mode_) return;
    if (mode == WindowMode::overlay) {
        enable_hotkeys();
        if (!GetWindowRect(hwnd_, &windowed_bounds_)) throw std::runtime_error("GetWindowRect failed");
        mode_=mode;
        set_style(hwnd_, GWL_STYLE, WS_POPUP);
        set_click_through(true);
        fit_monitor();
        update_topmost_timer();
    } else {
        disable_hotkeys();
        mode_=mode;
        update_topmost_timer();
        set_click_through(false);
        set_style(hwnd_, GWL_STYLE, windowed_style);
        const auto& r=windowed_bounds_;
        if (!SetWindowPos(hwnd_, HWND_NOTOPMOST, r.left, r.top, r.right-r.left, r.bottom-r.top,
                          SWP_FRAMECHANGED | SWP_NOACTIVATE))
            throw std::runtime_error("Cannot restore window bounds");
    }
}
void Window::set_click_through(const bool enabled) {
    const bool value=overlay() && enabled;
    LONG_PTR style=GetWindowLongPtrW(hwnd_, GWL_EXSTYLE);
    style &= ~(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW);
    style |= WS_EX_NOREDIRECTIONBITMAP;
    // Documented cross-process mouse passthrough requires a layered top-level window.
    // DirectComposition supports layered composition targets; no CPU bitmap upload is used.
    if (overlay()) style |= WS_EX_LAYERED | WS_EX_TOOLWINDOW;
    if (value) style |= WS_EX_TRANSPARENT | WS_EX_NOACTIVATE;
    set_style(hwnd_, GWL_EXSTYLE, style);
    if (overlay() && !SetLayeredWindowAttributes(hwnd_, 0, 255, LWA_ALPHA))
        throw std::runtime_error("SetLayeredWindowAttributes failed");
    const auto z_order=overlay() ? (always_on_top_ ? HWND_TOPMOST : HWND_NOTOPMOST) : HWND_NOTOPMOST;
    const auto z_flags=overlay() ? 0 : SWP_NOZORDER;
    if (!SetWindowPos(hwnd_, z_order, 0, 0, 0, 0,
                      SWP_NOMOVE | SWP_NOSIZE | z_flags | SWP_FRAMECHANGED | SWP_NOACTIVATE))
        throw std::runtime_error("Cannot update overlay input mode");
    click_through_=value;
}
void Window::show() const {
    ShowWindow(hwnd_, click_through_ ? SW_SHOWNOACTIVATE : SW_SHOW);
    if (overlay() && always_on_top_ && !SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0,
        SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE))
        throw std::runtime_error("Cannot keep overlay above windows");
}
bool Window::pump() const {
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        if (message.message == WM_QUIT) return false;
        TranslateMessage(&message); DispatchMessageW(&message);
        if (callback_error_) std::rethrow_exception(callback_error_);
    }
    return true;
}
LRESULT CALLBACK Window::procedure(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    Window* self = reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        self = static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    if(msg==WM_INPUT){RAWINPUT raw{};UINT bytes=sizeof(raw);
        if(GetRawInputData(reinterpret_cast<HRAWINPUT>(lp),RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))!=UINT(-1) && raw.header.dwType==RIM_TYPEMOUSE)
            input::mouse_edges(raw.data.mouse.usButtonFlags);
        return DefWindowProcW(hwnd,msg,wp,lp);
    }
    if(msg==WM_INPUT_DEVICE_CHANGE || msg==WM_DESTROY){input::raw_down.fill(false);input::raw_time.fill(0);}
    // Exceptions must never escape the Win32 callback.
    try {
        if (self && self->overlay() && self->always_on_top_ && msg == WM_WINDOWPOSCHANGING) {
            auto* position=reinterpret_cast<WINDOWPOS*>(lp);
            position->hwndInsertAfter=HWND_TOPMOST;
            position->flags &= ~SWP_NOZORDER;
        }
        if (self && msg == WM_TIMER && wp == topmost_timer) {
            self->assert_topmost();
            return 0;
        }
        if (self && msg == WM_HOTKEY) {
            if (wp == quit_hotkey) { PostQuitMessage(0); return 0; }
            if (wp == edit_hotkey) {
                self->control_requested_=true;
                return 0;
            }
        }
        if (self && msg == WM_KEYDOWN && wp == VK_F11) {
            self->set_mode(self->overlay() ? WindowMode::windowed : WindowMode::overlay);
            return 0;
        }
        if (self && msg == WM_DISPLAYCHANGE) {
            self->display_changed_=true;
            if (self->overlay()) self->fit_monitor();
            return 0;
        }
        if (self && self->handler_ && self->handler_(hwnd, msg, wp, lp)) return 1;
        switch (msg) {
        case WM_ERASEBKGND: return 1;
        case WM_KEYDOWN: if (wp == VK_ESCAPE) { PostQuitMessage(0); return 0; } break;
        case WM_CLOSE: PostQuitMessage(0); return 0;
        case WM_DESTROY: PostQuitMessage(0); return 0;
        case WM_DPICHANGED: {
            if (self && self->overlay()) self->fit_monitor();
            else {
                const auto* r = reinterpret_cast<RECT*>(lp);
                SetWindowPos(hwnd, nullptr, r->left, r->top, r->right-r->left, r->bottom-r->top, SWP_NOZORDER | SWP_NOACTIVATE);
            }
            return 0;
        }
        case WM_NCHITTEST: {
            if (self && self->overlay()) return HTCLIENT;
            const auto result = DefWindowProcW(hwnd, msg, wp, lp);
            if (result != HTCLIENT) return result;
            POINT point{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
            ScreenToClient(hwnd, &point);
            if (point.y < 28) return HTCAPTION;
            return HTCLIENT;
        }
        }
    } catch (...) {
        // Hide the overlay on failure and rethrow on the application side of pump().
        if (self) self->callback_error_=std::current_exception();
        ShowWindow(hwnd, SW_HIDE);
        PostQuitMessage(1);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}
}
