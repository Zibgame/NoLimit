"""Fix intermittent corrections - direct position-based."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\HumanizedMovement.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Find the intermittent control section
pos = content.find('double correction_x = 0.0, correction_y = 0.0;')
if pos < 0:
    print("Not found")
    exit(1)

# Find the end of this section (next double blank line)
end = content.find('\n\n\n', pos)  # triple newline
if end < 0:
    end = content.find('\n    // === 6.', pos)

print(f"Found at {pos}, ends at {end}")
old_text = content[pos:end]
print(f"Old: {repr(old_text[:100])}...")

# Build replacement text
new_text = '''    double correction_x = 0.0, correction_y = 0.0;
    // Correction continue : pas de saut, on fond la correction dans le mouvement
    if (t - state_.last_correction_ms >= profile_.correction_interval_ms) {
        state_.last_correction_ms = t;
        state_.correction_count++;

        // Erreur residuelle sur la trajectoire (pas la position brute)
        const double err_x = state_.target_x - desired_x;
        const double err_y = state_.target_y - desired_y;

        // Gain doux : < 0.2 pour eviter les sauts
        const double gain = 0.10 + profile_.skill * 0.08;
        correction_x = err_x * gain;
        correction_y = err_y * gain;
    }'''

content = content[:pos] + new_text + content[end:]
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\HumanizedMovement.cpp', 'w', encoding='utf-8') as f:
    f.write(content)
print("Fixed intermittent corrections")