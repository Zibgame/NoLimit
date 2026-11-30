#include <NoLimit/Aiming/AimingEngine.hpp>
#include <NoLimit/Aiming/Makcu.hpp>
#include <NoLimit/Core/Keybind.hpp>
namespace nolimit::aiming {
AimingEngine::~AimingEngine() {
    reset();
}
void AimingEngine::set_settings(const AimSettings& s) noexcept {
    settings_.store(s, std::memory_order_release);
}
AimSettings AimingEngine::get_settings() const noexcept {
    return settings_.load(std::memory_order_acquire);
}
void AimingEngine::reset() noexcept {
    controller_.reset();
}
bool AimingEngine::update(const DetectionBatch& batch, const AimSettings& s, double x, double y,
                          int width, int height, int head) {
    set_settings(s);
    const std::string_view primary(s.aim_keybind), secondary(s.second_aim_keybind);
    if (!s.enabled || !input::binding_active(primary, secondary, input::is_down(primary),
                                             input::is_down(secondary))) {
        reset();
        return false;
    }
    auto& device = mouse::makcu_device();
    if (!device.connected()) {
        reset();
        return false;
    }
    const auto command = controller_.step(batch, s, x, y, width, height, head,
                                          milliseconds(Clock::now().time_since_epoch()));
    // A virtual touch down/up is not a mouse click. Only relative motion crosses
    // this boundary; only a successfully written packet is recorded below.
    if ((command.dx || command.dy) && !device.move_now(command.dx, command.dy)) {
        reset();
        return false;
    }
    if (command.dx || command.dy)
        controller_.record_applied(command.dx, command.dy,
                                   milliseconds(Clock::now().time_since_epoch()));
    return command.active;
}
} // namespace nolimit::aiming
