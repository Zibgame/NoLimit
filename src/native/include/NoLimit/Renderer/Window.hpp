#pragma once
#include <NoLimit/Core/Windows.hpp>
#include <exception>
#include <utility>
namespace nolimit::renderer {
using MessageHandler = bool (*)(HWND, UINT, WPARAM, LPARAM);
enum class WindowMode { windowed, overlay };
class Window final {
public:
    Window(int width, int height, WindowMode mode = WindowMode::windowed);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    void show() const;
    [[nodiscard]] bool pump() const;
    void set_mode(WindowMode mode);
    void set_click_through(bool enabled);
    void set_always_on_top(bool enabled);
    void set_monitor(HMONITOR monitor);
    bool take_control_request() noexcept {return std::exchange(control_requested_,false);}
    bool take_display_change() noexcept {return std::exchange(display_changed_,false);}
    [[nodiscard]] HMONITOR monitor() const noexcept { return monitor_; }
    [[nodiscard]] bool overlay() const noexcept { return mode_ == WindowMode::overlay; }
    [[nodiscard]] bool click_through() const noexcept { return click_through_; }
    [[nodiscard]] bool always_on_top() const noexcept { return always_on_top_; }
    void set_message_handler(MessageHandler handler) noexcept { handler_ = handler; }
    [[nodiscard]] HWND handle() const noexcept { return hwnd_; }
    [[nodiscard]] bool minimized() const noexcept { return IsIconic(hwnd_) != FALSE; }
private:
    void fit_monitor();
    void assert_topmost();
    void update_topmost_timer();
    void enable_hotkeys();
    void disable_hotkeys() noexcept;
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    HWND hwnd_{};
    HMONITOR monitor_{};
    HINSTANCE instance_{GetModuleHandleW(nullptr)};
    MessageHandler handler_{};
    WindowMode mode_{WindowMode::windowed};
    RECT windowed_bounds_{};
    bool click_through_{}, hotkeys_{},control_requested_{},always_on_top_{true},display_changed_{};
    UINT_PTR topmost_timer_{};
    std::exception_ptr callback_error_;
};
}
