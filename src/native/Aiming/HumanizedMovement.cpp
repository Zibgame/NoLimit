#include <NoLimit/Aiming/HumanizedMovement.hpp>
#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>
namespace nolimit::aiming {
namespace {
constexpr double pi = std::numbers::pi;
void bounded(double value, double low, double high) {
    if (!std::isfinite(value) || value < low || value > high)
        throw std::invalid_argument("Invalid trajectory parameter");
}
void validate(const MovementProfile& p) {
    bounded(p.skill, 0, 1);
    bounded(p.reaction_time_ms, 0, 2000);
    bounded(p.fitts_a, .001, 10);
    bounded(p.fitts_b, 0, 10);
    bounded(p.noise_k, 0, 1);
    bounded(p.tremor_freq_hz, 0, 100);
    bounded(p.tremor_amp_px, 0, 20);
    bounded(p.tremor_strength, 0, 1);
    bounded(p.overshoot_prob, 0, 1);
    bounded(p.overshoot_amount, 0, .3);
    bounded(p.correction_interval_ms, 1, 2000);
    bounded(p.sensorimotor_delay_ms, 0, 200);
    bounded(p.jitter_amp_px, 0, 20);
    bounded(p.max_speed_px_per_ms, 0, 30.0);
    if (p.timing != MovementTiming::minimum_jerk && p.timing != MovementTiming::lognormal)
        throw std::invalid_argument("Unknown trajectory timing");
}
void validate_stroke(double time, const MotorStroke& s) {
    if (!std::isfinite(time) || !std::isfinite(s.D) || s.D < 0 || !std::isfinite(s.t0) ||
        !std::isfinite(s.mu) || !std::isfinite(s.sigma) || s.sigma <= 0 ||
        !std::isfinite(s.theta) || (s.end_angle && !std::isfinite(*s.end_angle)))
        throw std::invalid_argument("Invalid lognormal stroke");
}
} // namespace
HumanizedMovement::HumanizedMovement(std::uint64_t seed)
    : rng_(seed ? seed : std::random_device{}()) {}
void HumanizedMovement::reset() noexcept {
    state_ = MovementState{};
    read_ = count_ = 0;
    has_latest_ = false;
    accumulator_ms_ = 0;
    plan_started_ms_ = plan_duration_ms_ = reaction_ms_ = 0;
    jitter_x_ = jitter_y_ = 0;
    normal_.reset();
}
void HumanizedMovement::set_profile(const MovementProfile& p) {
    validate(p);
    profile_ = p;
}
double HumanizedMovement::progress() const noexcept {
    if (state_.completed)
        return 1;
    return state_.total_duration_ms > 0
               ? std::min(.999999, state_.elapsed_ms / state_.total_duration_ms)
               : 0;
}
double HumanizedMovement::minimum_jerk_position(double u) {
    if (!std::isfinite(u))
        throw std::invalid_argument("Invalid normalized time");
    u = std::clamp(u, 0.0, 1.0);
    return u * u * u * (10 + u * (-15 + 6 * u));
}
std::pair<double, double> HumanizedMovement::bezier_point(double t, double x0, double y0, double x1,
                                                          double y1, double x2, double y2,
                                                          double x3, double y3) {
    const double a = 1 - t;
    for (double value : {t, x0, y0, x1, y1, x2, y2, x3, y3})
        if (!std::isfinite(value))
            throw std::invalid_argument("Invalid Bezier parameter");
    return {a * a * a * x0 + 3 * a * a * t * x1 + 3 * a * t * t * x2 + t * t * t * x3,
            a * a * a * y0 + 3 * a * a * t * y1 + 3 * a * t * t * y2 + t * t * t * y3};
}
void HumanizedMovement::set_bezier_control_points(double x1, double y1, double x2, double y2) {
    bounded(x1, -1e6, 1e6);
    bounded(y1, -1e6, 1e6);
    bounded(x2, -1e6, 1e6);
    bounded(y2, -1e6, 1e6);
    p1x_ = x1;
    p1y_ = y1;
    p2x_ = x2;
    p2y_ = y2;
    use_bezier_ = true;
}
void HumanizedMovement::auto_generate_bezier(double dx, double dy) {
    bounded(dx, -1e6, 1e6);
    bounded(dy, -1e6, 1e6);
    const double distance = std::hypot(dx, dy);
    use_bezier_ = profile_.curved_path && distance >= 5;
    if (!use_bezier_)
        return;
    const double side = std::bernoulli_distribution(.5)(rng_) ? 1 : -1;
    const double curve = (.03 + (1 - profile_.skill) * .08) * side;
    p1x_ = .3 * dx - 1.2 * curve * dy;
    p1y_ = .3 * dy + 1.2 * curve * dx;
    p2x_ = .7 * dx + .8 * curve * dy;
    p2y_ = .7 * dy - .8 * curve * dx;
}
double HumanizedMovement::evaluate_stroke_velocity(double time, const MotorStroke& s) {
    validate_stroke(time, s);
    const double dt = time - s.t0;
    if (dt <= 0 || s.D == 0)
        return 0;
    const double z = (std::log(dt) - s.mu) / s.sigma;
    const double value = std::exp(std::log(s.D) - std::log(s.sigma) - .5 * std::log(2 * pi) -
                                  std::log(dt) - .5 * z * z);
    if (!std::isfinite(value))
        throw std::overflow_error("Lognormal density exceeds floating point range");
    return value;
}
double HumanizedMovement::evaluate_stroke_position(double time, const MotorStroke& s) {
    validate_stroke(time, s);
    const double dt = time - s.t0;
    if (dt <= 0 || s.D == 0)
        return 0;
    return s.D * .5 * std::erfc(-(std::log(dt) - s.mu) / (s.sigma * std::sqrt(2.0)));
}
std::pair<double, double> HumanizedMovement::evaluate_stroke_displacement(double time,
                                                                          const MotorStroke& s) {
    const double length = evaluate_stroke_position(time, s);
    if (s.D == 0)
        return {0, 0};
    const double turn = s.end_angle ? *s.end_angle - s.theta : 0;
    const double half = .5 * turn * length / s.D;
    const double sinc = std::abs(half) < 1e-6 ? 1 - half * half / 6 : std::sin(half) / half;
    return {length * sinc * std::cos(s.theta + half), length * sinc * std::sin(s.theta + half)};
}
std::array<MotorStroke, 3> HumanizedMovement::generate_strokes(double dx, double dy,
                                                               double duration,
                                                               const MovementProfile& p) {
    validate(p);
    bounded(duration, .001, 1e9);
    bounded(dx, -1e6, 1e6);
    bounded(dy, -1e6, 1e6);
    const double distance = std::hypot(dx, dy), angle = std::atan2(dy, dx);
    const bool extra = std::bernoulli_distribution(p.overshoot_prob)(rng_);
    const double amount = extra ? p.overshoot_amount : 0;
    std::array<MotorStroke, 3> strokes{};
    strokes[0] = {distance * (1 + amount), 0, std::log(duration * .25), .35, angle, {}};
    if (amount > 0)
        strokes[1] = {
            distance * amount, duration * .45, std::log(duration * .18), .25, angle + pi, {}};
    return strokes;
}
void HumanizedMovement::start_movement(double dx, double dy, const MovementProfile& p,
                                       double width) {
    validate(p);
    bounded(dx, -1e6, 1e6);
    bounded(dy, -1e6, 1e6);
    bounded(width, .001, 1e6);
    reset();
    profile_ = p;
    phase0_ = std::uniform_real_distribution<double>(0, 2 * pi)(rng_);
    state_.tremor_phase = phase0_;
    plan(dx, dy, width, false);
}
void HumanizedMovement::plan(double x, double y, double width, bool correction) {
    origin_x_ = state_.x;
    origin_y_ = state_.y;
    initial_vx_ = correction ? state_.vx : 0;
    initial_vy_ = correction ? state_.vy : 0;
    const double dx = x - origin_x_, dy = y - origin_y_, distance = std::hypot(dx, dy);
    state_.target_x = x;
    state_.target_y = y;
    state_.remaining_distance = distance;
    width_ = width;
    state_.completed = distance <= 1e-9;
    plan_started_ms_ = state_.elapsed_ms;
    reaction_ms_ = correction ? 0 : profile_.reaction_time_ms;
    state_.fitts_duration_ms =
        1000 * (profile_.fitts_a + profile_.fitts_b * std::log2(1 + distance / width));
    auto_generate_bezier(dx, dy);
    overshoot_ =
        std::bernoulli_distribution(profile_.overshoot_prob)(rng_) ? profile_.overshoot_amount : 0;
    double derivative_bound = distance;
    if (use_bezier_)
        derivative_bound =
            3 * std::max({std::hypot(p1x_, p1y_), std::hypot(p2x_ - p1x_, p2y_ - p1y_),
                          std::hypot(dx - p2x_, dy - p2y_)});
    const double speed = profile_.max_speed_px_per_ms > 0 ? profile_.max_speed_px_per_ms
                                                          : 2.5 * (.25 + .75 * profile_.skill);
    const double peak = overshoot_ > 0 ? 1.875 * (1 + overshoot_) / .7 : 1.875;
    plan_duration_ms_ = std::max({1.0, state_.fitts_duration_ms, peak * derivative_bound / speed});
    state_.total_duration_ms = plan_started_ms_ + reaction_ms_ + plan_duration_ms_;
    auto stroke_profile = profile_;
    stroke_profile.overshoot_prob = overshoot_ > 0 ? 1 : 0;
    stroke_profile.overshoot_amount = overshoot_;
    state_.strokes = generate_strokes(dx, dy, plan_duration_ms_, stroke_profile);
    state_.submovement_count = state_.strokes[1].D > 0 ? 2 : 1;
}
void HumanizedMovement::observe_target(double dx, double dy, double width) {
    bounded(dx, -1e6, 1e6);
    bounded(dy, -1e6, 1e6);
    bounded(width, .001, 1e6);
    if (state_.completed)
        return;
    if (count_ == observations_.size()) {
        read_ = (read_ + 1) % observations_.size();
        --count_;
    }
    observations_[(read_ + count_) % observations_.size()] = {
        state_.x + dx, state_.y + dy, width, state_.elapsed_ms + profile_.sensorimotor_delay_ms};
    ++count_;
}
double HumanizedMovement::temporal_progress(double u) const {
    if (u >= 1)
        return 1;
    if (profile_.timing == MovementTiming::lognormal) {
        const double angle = std::atan2(state_.target_y - origin_y_, state_.target_x - origin_x_);
        double now = 0, end = 0;
        for (const auto& stroke : state_.strokes)
            if (stroke.D > 0) {
                const double direction = std::cos(stroke.theta - angle);
                now += direction * evaluate_stroke_position(u * plan_duration_ms_, stroke);
                end += direction * evaluate_stroke_position(plan_duration_ms_, stroke);
            }
        return end > 1e-12 ? std::clamp(now / end, 0.0, 1.5) : minimum_jerk_position(u);
    }
    if (overshoot_ > 0)
        return u < .7 ? (1 + overshoot_) * minimum_jerk_position(u / .7)
                      : 1 + overshoot_ - overshoot_ * minimum_jerk_position((u - .7) / .3);
    return minimum_jerk_position(u);
}
void HumanizedMovement::advance_one_ms() {
    state_.elapsed_ms += 1;
    while (count_ && observations_[read_].due_ms <= state_.elapsed_ms) {
        latest_ = observations_[read_];
        has_latest_ = true;
        read_ = (read_ + 1) % observations_.size();
        --count_;
    }
    if (has_latest_ &&
        state_.elapsed_ms - state_.last_correction_ms >= profile_.correction_interval_ms) {
        if (std::hypot(latest_.x - state_.target_x, latest_.y - state_.target_y) > .5) {
            plan(latest_.x, latest_.y, latest_.width, true);
            ++state_.correction_count;
        }
        state_.last_correction_ms = state_.elapsed_ms;
        has_latest_ = false;
    }
    const double motion_time = state_.elapsed_ms - plan_started_ms_ - reaction_ms_;
    const double phase = phase0_ + 2 * pi * profile_.tremor_freq_hz * state_.elapsed_ms / 1000;
    state_.tremor_phase = std::fmod(phase, 2 * pi);
    if (motion_time <= 0)
        return;
    const double u = std::clamp(motion_time / plan_duration_ms_, 0.0, 1.0);
    const double progress = temporal_progress(u);
    const double dx = state_.target_x - origin_x_, dy = state_.target_y - origin_y_;
    auto [x, y] = use_bezier_ ? bezier_point(progress, 0, 0, p1x_, p1y_, p2x_, p2y_, dx, dy)
                              : std::pair{dx * progress, dy * progress};
    const double hv = u - 6 * u * u * u + 8 * std::pow(u, 4) - 3 * std::pow(u, 5);
    x += origin_x_ + initial_vx_ * plan_duration_ms_ * hv;
    y += origin_y_ + initial_vy_ * plan_duration_ms_ * hv;
    const double envelope = 16 * u * u * (1 - u) * (1 - u);
    const double amplitude = profile_.tremor_amp_px * profile_.tremor_strength * envelope;
    x += amplitude *
         (.7 * std::sin(phase) +
          .3 * std::sin(phase0_ * 1.37 +
                        2 * pi * profile_.tremor_freq_hz * 1.37 * state_.elapsed_ms / 1000 + 1.2));
    y += amplitude *
         (.7 * std::sin(phase + .7) +
          .3 * std::sin(phase0_ * 1.37 +
                        2 * pi * profile_.tremor_freq_hz * 1.37 * state_.elapsed_ms / 1000 + 1.9));
    if (profile_.jitter_amp_px > 0 && u < 1) {
        const double decay = std::exp(-1.0 / 20);
        const double sigma = profile_.jitter_amp_px / 3 * std::sqrt(1 - decay * decay);
        jitter_x_ = std::clamp(decay * jitter_x_ + sigma * normal_(rng_), -profile_.jitter_amp_px,
                               profile_.jitter_amp_px);
        jitter_y_ = std::clamp(decay * jitter_y_ + sigma * normal_(rng_), -profile_.jitter_amp_px,
                               profile_.jitter_amp_px);
        x += envelope * jitter_x_;
        y += envelope * jitter_y_;
    }
    double move_x = x - state_.x, move_y = y - state_.y;
    if (profile_.noise_k > 0 && u < 1) {
        move_x += profile_.noise_k * std::abs(move_x) * normal_(rng_);
        move_y += profile_.noise_k * std::abs(move_y) * normal_(rng_);
    }
    const double speed_limit = profile_.max_speed_px_per_ms > 0
                                   ? profile_.max_speed_px_per_ms
                                   : 2.5 * (.25 + .75 * profile_.skill);
    const double magnitude = std::hypot(move_x, move_y);
    if (magnitude > speed_limit) {
        move_x *= speed_limit / magnitude;
        move_y *= speed_limit / magnitude;
    }
    const double old_ax = state_.ax, old_ay = state_.ay;
    state_.ax = move_x - state_.vx;
    state_.ay = move_y - state_.vy;
    state_.vx = move_x;
    state_.vy = move_y;
    state_.jx = state_.ax - old_ax;
    state_.jy = state_.ay - old_ay;
    state_.x += move_x;
    state_.y += move_y;
    state_.peak_velocity = std::max(state_.peak_velocity, std::hypot(move_x, move_y));
    state_.remaining_distance = std::hypot(state_.target_x - state_.x, state_.target_y - state_.y);
    if (u >= 1 && state_.remaining_distance <= 1e-9) {
        state_.completed = true;
        state_.total_duration_ms = state_.elapsed_ms;
    }
}
std::pair<double, double> HumanizedMovement::update(double dt_ms) {
    bounded(dt_ms, .000001, 10000);
    if (state_.completed)
        return {0, 0};
    const double x = state_.x, y = state_.y;
    accumulator_ms_ += dt_ms;
    while (accumulator_ms_ + 1e-9 >= 1 && !state_.completed) {
        accumulator_ms_ = std::max(0.0, accumulator_ms_ - 1);
        advance_one_ms();
    }
    return {state_.x - x, state_.y - y};
}
} // namespace nolimit::aiming
