// Units: pixels, milliseconds, radians. See dev/docs/humanization.md.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <random>
#include <utility>
namespace nolimit::aiming {
enum class MovementTiming { minimum_jerk, lognormal };
struct MovementProfile {
    double skill{.5}, reaction_time_ms{150};
    double fitts_a{.12}, fitts_b{.08}; // seconds; Shannon formulation
    double noise_k{.025};              // control-increment noise at the fixed 1 ms integration step
    double tremor_freq_hz{9}, tremor_amp_px{.3}, tremor_strength{.5};
    double overshoot_prob{.35}, overshoot_amount{.15};
    double correction_interval_ms{100}, sensorimotor_delay_ms{};
    double jitter_amp_px{};
    double max_speed_px_per_ms{}; // 0: derive from skill, otherwise explicit bounded limit
    MovementTiming timing{MovementTiming::minimum_jerk};
    bool curved_path{true};
};
struct MotorStroke {
    double D{}, t0{}, mu{}, sigma{.4}, theta{};
    std::optional<double> end_angle; // absent: constant direction; present: Sigma-Lognormal arc
};
struct MovementState {
    double x{}, y{}, vx{}, vy{}, ax{}, ay{}, jx{}, jy{};
    double target_x{}, target_y{}, remaining_distance{};
    double elapsed_ms{}, total_duration_ms{};
    bool completed{true};
    std::array<MotorStroke, 3> strokes{};
    double tremor_phase{}, last_correction_ms{};
    int correction_count{}, submovement_count{};
    double fitts_duration_ms{}, peak_velocity{};
};
class HumanizedMovement {
  public:
    explicit HumanizedMovement(std::uint64_t seed = 0);
    void start_movement(double dx, double dy, const MovementProfile&, double target_width_px = 20);
    // Observation relative to the current pointer, not the previous plan's origin.
    void observe_target(double remaining_dx, double remaining_dy, double target_width_px);
    [[nodiscard]] std::pair<double, double> update(double dt_ms);
    void reset() noexcept;
    [[nodiscard]] bool is_completed() const noexcept {
        return state_.completed;
    }
    [[nodiscard]] const MovementState& state() const noexcept {
        return state_;
    }
    [[nodiscard]] double elapsed() const noexcept {
        return state_.elapsed_ms;
    }
    [[nodiscard]] double duration() const noexcept {
        return state_.total_duration_ms;
    }
    [[nodiscard]] double progress() const noexcept;
    void set_profile(const MovementProfile&);
    [[nodiscard]] const MovementProfile& profile() const noexcept {
        return profile_;
    }
    void set_bezier_control_points(double, double, double, double);
    void auto_generate_bezier(double dx, double dy);
    [[nodiscard]] static std::pair<double, double>
    bezier_point(double, double, double, double, double, double, double, double, double);
    [[nodiscard]] std::array<MotorStroke, 3> generate_strokes(double, double, double,
                                                              const MovementProfile&);
    [[nodiscard]] static double evaluate_stroke_velocity(double, const MotorStroke&);
    [[nodiscard]] static double evaluate_stroke_position(double, const MotorStroke&);
    [[nodiscard]] static std::pair<double, double> evaluate_stroke_displacement(double,
                                                                                const MotorStroke&);
    [[nodiscard]] static double minimum_jerk_position(double);

  private:
    struct Observation {
        double x{}, y{}, width{}, due_ms{};
    };
    void plan(double x, double y, double width, bool correction);
    void advance_one_ms();
    [[nodiscard]] double temporal_progress(double u) const;
    MovementState state_{};
    MovementProfile profile_{};
    std::mt19937_64 rng_;
    std::normal_distribution<double> normal_{0, 1};
    std::array<Observation, 512> observations_{};
    std::size_t read_{}, count_{};
    Observation latest_{};
    bool has_latest_{};
    double accumulator_ms_{}, plan_started_ms_{}, plan_duration_ms_{}, reaction_ms_{};
    double origin_x_{}, origin_y_{}, initial_vx_{}, initial_vy_{};
    double p1x_{}, p1y_{}, p2x_{}, p2y_{};
    double phase0_{}, overshoot_{}, jitter_x_{}, jitter_y_{};
    double width_{20};
    bool use_bezier_{};
};
} // namespace nolimit::aiming
