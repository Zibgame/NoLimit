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
    recoil_.reset();
}
bool AimingEngine::update(const DetectionBatch& batch, const AimSettings& s, double x, double y,
                          int width, int height, int head) {
    set_settings(s);
    const std::string_view primary(s.aim_keybind), secondary(s.second_aim_keybind);
    const bool aiming =
        s.enabled && input::binding_active(primary, secondary, input::is_down(primary),
                                           input::is_down(secondary));
    const bool firing = s.recoil_enabled && input::is_down("MouseLeft");
    if (!aiming && !firing) {
        reset();
        return false;
    }
    auto& device = mouse::makcu_device();
    if (!device.connected()) {
        reset();
        return false;
    }
    const double now = milliseconds(Clock::now().time_since_epoch());
    AimCommand command;
    if (aiming) {
        int scene_direction = 0;
        bool diagonal = false;
        if (s.strafe_compensation && s.strafe_intensity > 0) {
            const auto held = [](int key) { return (GetAsyncKeyState(key) & 0x8000) != 0; };
            const bool left = held('A') || held('Q');
            const bool right = held('D');
            scene_direction = static_cast<int>(left) - static_cast<int>(right);
            diagonal = scene_direction != 0 && ((held('W') || held('Z')) != held('S'));
        }
        command = controller_.step(batch, s, x, y, width, height, head, now, scene_direction,
                                   diagonal);
    } else {
        controller_.reset();
    }
    // One owner of output: AimBuddy tracking takes priority over recoil dynamics.
    const auto recoil = recoil_.step(firing && !command.active, s, now);
    if (!command.active) {
        command.dx = recoil.first;
        command.dy = recoil.second;
    }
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
