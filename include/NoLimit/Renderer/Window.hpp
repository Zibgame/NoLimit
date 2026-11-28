#pragma once
#include <NoLimit/Core/Windows.hpp>
#include <exception>
namespace nolimit::renderer {
using MessageHandler = bool (*)(HWND, UINT, WPARAM, LPARAM);
enum class WindowMode { windowed, overlay };
class Window final {
public:
    Window(int width, int height, WindowMode mode = WindowMode::windowed);
    ~Window();
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    void show() const noexcept;
    [[nodiscard]] bool pump() const;
    void set_mode(WindowMode mode);
    void set_click_through(bool enabled);
    [[nodiscard]] bool overlay() const noexcept { return mode_ == WindowMode::overlay; }
    [[nodiscard]] bool click_through() const noexcept { return click_through_; }
    void set_message_handler(MessageHandler handler) noexcept { handler_ = handler; }
    [[nodiscard]] HWND handle() const noexcept { return hwnd_; }
    [[nodiscard]] bool minimized() const noexcept { return IsIconic(hwnd_) != FALSE; }
private:
    void fit_monitor();
    void enable_hotkeys();
    void disable_hotkeys() noexcept;
    static LRESULT CALLBACK procedure(HWND, UINT, WPARAM, LPARAM);
    HWND hwnd_{};
    HINSTANCE instance_{GetModuleHandleW(nullptr)};
    MessageHandler handler_{};
    WindowMode mode_{WindowMode::windowed};
    RECT windowed_bounds_{};
    bool click_through_{}, hotkeys_{};
    std::exception_ptr callback_error_;
};
}
