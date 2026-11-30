"""Clean up unused functions from AimingEngine.cpp"""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Remove the old model functions that are now in HumanizedMovement
# They're between "namespace nolimit::aiming {" and "// Aiming Engine Implementation"
old_section = '''namespace nolimit::aiming {

// ============================================================================
// Minimum Jerk Model — Flash & Hogan (1985)
// ============================================================================
double minimum_jerk_position(double t, double T) noexcept {
    if (T <= 0.0 || t >= T) return 1.0;
    if (t <= 0.0) return 0.0;
    const double tau = t / T;
    // p(τ) = 10τ³ - 15τ⁴ + 6τ⁵
    return 10.0 * tau * tau * tau - 15.0 * tau * tau * tau * tau + 6.0 * tau * tau * tau * tau * tau;
}

// ============================================================================
// Sigma-Lognormal Model — Plamondon (1995)
// ============================================================================
double lognormal_velocity(double t, const LognormalStroke& s) noexcept {
    const double dt = t - s.t0;
    if (dt <= 0.0) return 0.0;
    const double ln_dt = std::log(dt);
    const double exponent = -(ln_dt - s.mu) * (ln_dt - s.mu) / (2.0 * s.sigma * s.sigma);
    const double norm = s.D / (s.sigma * std::sqrt(2.0 * std::numbers::pi) * dt);
    return norm * std::exp(exponent);
}

double lognormal_position(double t, const LognormalStroke& s) noexcept {
    const double dt = t - s.t0;
    if (dt <= 0.0) return 0.0;
    const double ln_dt = std::log(dt);
    // CDF de la log-normale
    return s.D * 0.5 * (1.0 + std::erf((ln_dt - s.mu) / (s.sigma * std::sqrt(2.0))));
}

// ============================================================================
// Fitts' Law (1954)
// ============================================================================
double fitts_movement_time(double distance_rad, double target_width_rad, double a, double b) noexcept {
    if (distance_rad <= 0.0 || target_width_rad <= 0.0) return 0.0;
    const double id = std::log2(1.0 + distance_rad / target_width_rad);
    return a + b * id;
}

// ============================================================================
// Signal-Dependent Noise — Harris & Wolpert (1998)
// ============================================================================
double signal_dependent_noise(double control_signal, std::mt19937_64& rng, double k) noexcept {
    std::normal_distribution<double> noise(0.0, k * std::abs(control_signal));
    return control_signal + noise(rng);
}

// ============================================================================
// Intermittent Control — Gawthrop & Loram (2011)
// ============================================================================
bool IntermittentController::due(double current_time_ms) const noexcept {
    return (current_time_ms - last_correction_time_ms) >= correction_period_ms;
}

AngularPosition IntermittentController::apply_correction(
    AngularPosition current, AngularPosition target,
    double current_time_ms, std::mt19937_64& rng) noexcept
{
    const double error_yaw = target.yaw - current.yaw;
    const double error_pitch = target.pitch - current.pitch;

    const double gain = 0.6;
    const double corrected_yaw = signal_dependent_noise(error_yaw * gain, rng, 0.02);
    const double corrected_pitch = signal_dependent_noise(error_pitch * gain, rng, 0.02);

    last_correction_time_ms = current_time_ms;
    return {current.yaw + corrected_yaw, current.pitch + corrected_pitch};
}

// ============================================================================
// Aiming Engine Implementation
// ============================================================================'''

new_section = '''namespace nolimit::aiming {

// Tous les modèles scientifiques délégués à HumanizedMovement
// ============================================================================
// Aiming Engine Implementation
// ============================================================================'''

if old_section in content:
    content = content.replace(old_section, new_section)
    with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'w', encoding='utf-8') as f:
        f.write(content)
    print("OK - Cleaned up old model functions from AimingEngine.cpp")
else:
    print("Match not found - checking content...")
    # Print first 2000 chars
    print(content[:2000])