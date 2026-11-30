"""Fix humanized_movement in AimingEngine.cpp - real dt + competitive params."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Find the humanized_movement function
marker = 'std::pair<double, double> AimingEngine::humanized_movement('
start = content.find(marker)
if start < 0:
    print("ERROR: Could not find humanized_movement function")
    exit(1)

# Find the end of this function - look for the next function or end of file
next_func = content.find('\nstd::pair<double, double> AimingEngine::aim_at_target(', start)
if next_func < 0:
    next_func = content.find('\nvoid AimingEngine::aim_at_target(', start)
if next_func < 0:
    next_func = content.find('\nvoid AimingEngine::send_mouse_move(', start)
if next_func < 0:
    next_func = content.find('\nvoid AimingEngine::auto_fire_control(', start)
if next_func < 0:
    next_func = len(content)

# Replace the function body
old_func = content[start:next_func]

new_func = '''std::pair<double, double> AimingEngine::humanized_movement(
    double dx, double dy,
    double distance_px,
    const ui::TigerBotSettings& settings) noexcept
{
    if (distance_px < 1.0) return {0, 0};

    // Vrai delta time (ms) entre les frames
    static auto g_last_move_time = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    const double dt_ms = std::max(0.5, std::chrono::duration<double, std::milli>(now - g_last_move_time).count());
    g_last_move_time = now;

    // Si un mouvement est deja en cours, l'avancer du vrai dt
    static HumanizedMovement g_humanizer;
    if (!g_humanizer.is_completed()) {
        return g_humanizer.update(dt_ms);
    }

    // Config competitive
    MovementProfile profile;
    profile.skill = settings.skill_level;
    profile.reaction_time_ms = std::max(50.0, settings.reaction_time_ms * (1.0 - settings.skill_level * 0.4));
    profile.fitts_a = 0.05 * (1.0 - settings.skill_level * 0.5);
    profile.fitts_b = 0.06 * (1.0 - settings.skill_level * 0.6);
    profile.noise_k = 0.025 * (1.0 - settings.skill_level * 0.7);
    profile.tremor_amp_px = 0.4 * (1.0 - settings.skill_level * 0.85);
    profile.overshoot_prob = 0.30 * (1.0 - settings.skill_level * 0.7);
    profile.overshoot_amount = 0.10 * (1.0 - settings.skill_level * 0.5);
    profile.correction_interval_ms = 100.0 - settings.skill_level * 40.0;
    profile.sensorimotor_delay_ms = 180.0 - settings.skill_level * 60.0;

    g_humanizer.start_movement(dx, dy, profile);
    return g_humanizer.update(dt_ms);
}
'''

print(f"Replacing {len(old_func)} chars with {len(new_func)} chars")
content = content[:start] + new_func + content[next_func:]

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'w', encoding='utf-8') as f:
    f.write(content)

print("Done")