#pragma once
#include <NoLimit/Core/Windows.hpp>
#include <atomic>
#include <mutex>
#include <string_view>
#include <vector>

namespace nolimit::mouse {
struct SerialPort {
    std::string name, label;
    bool makcu_candidate{};
};
struct MakcuStatus {
    bool connected{};
    std::string port;
    unsigned baud{}, movements{};
};
[[nodiscard]] std::vector<SerialPort> serial_ports();
class Makcu final {
  public:
    [[nodiscard]] bool connected() const noexcept {
        return connected_.load();
    }
    [[nodiscard]] MakcuStatus status() const;
    // Identify/connect only; never sends movement or button commands.
    MakcuStatus connect(std::string_view requested_port);
    // Explicit UI operation: discover/verify the device, then send three moves.
    MakcuStatus test_three_moves(std::string_view requested_port);
    bool move(int dx, int dy) noexcept;
    // Immediate relative move: MAKCU's km.move_now is delivered in the next USB
    // report and bypasses the device's AUTO interpolation. A snap commanded at
    // detection cadence would otherwise be smeared over the whole frame gap.
    bool move_now(int dx, int dy) noexcept;
    bool button(unsigned button, bool down) noexcept;
    bool wheel(int steps, bool horizontal = false) noexcept;

  private:
    bool probe_locked(const SerialPort& port, unsigned baud);
    bool write_locked(std::string_view command) noexcept;
    void close_locked() noexcept;
    mutable std::mutex mutex_;
    UniqueHandle handle_;
    std::atomic<bool> connected_{};
    std::string port_;
    unsigned baud_{};
};
Makcu& makcu_device();
} // namespace nolimit::mouse
