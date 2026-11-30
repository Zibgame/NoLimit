"""Fix jerky movement - match on code, not comments."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\HumanizedMovement.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Fix 1: Reduce blend - match on the code part
old = 'const double blend = 0.5 + (1.0 - profile_.skill) * 0.3; // plus de poids lognormal pour novices\n    desired_x = desired_x * (1.0 - blend) + stroke_dx * blend;\n    desired_y = desired_y * (1.0 - blend) + stroke_dy * blend;'
new = 'const double blend = 0.05 + (1.0 - profile_.skill) * 0.10;\n    desired_x += (stroke_dx - desired_x) * blend;\n    desired_y += (stroke_dy - desired_y) * blend;'
if old in content:
    content = content.replace(old, new)
    print("1. Blend fixed")
else:
    # Try partial match
    pos = content.find('0.5 + (1.0 - profile_.skill) * 0.3')
    if pos >= 0:
        print(f"Found at {pos}")
        print(repr(content[pos-20:pos+200]))
    else:
        print("1. Not found")

# Fix 2: Intermittent corrections - match on code
old2 = 'double correction_x = 0.0, correction_y = 0.0;\n    if (t - state_.last_correction_ms >= profile_.correction_interval_ms) {\n        state_.last_correction_ms = t;\n        state_.correction_count++;\n\n        // Erreur residuelle\n        const double err_x = state_.target_x - state_.x;\n        const double err_y = state_.target_y - state_.y;\n\n        // Correction proportionnelle (gain ~0.5-0.7, sous-unitaire = undershoot naturel)\n        const double gain = 0.5 + profile_.skill * 0.2;\n        correction_x = err_x * gain;\n        correction_y = err_y * gain;'
new2 = 'double correction_x = 0.0, correction_y = 0.0;\n    // Pas de sauts : fondu progressif de la correction\n    if (t - state_.last_correction_ms >= profile_.correction_interval_ms) {\n        state_.last_correction_ms = t;\n        state_.correction_count++;\n\n        // Erreur residuelle sur la trajectoire desiree (pas la position)\n        const double err_x = state_.target_x - desired_x;\n        const double err_y = state_.target_y - desired_y;\n\n        // Gain doux : < 1.0 = pas de saut\n        const double gain = 0.3 + profile_.skill * 0.15;\n        correction_x = err_x * gain * 0.1;\n        correction_y = err_y * gain * 0.1;'
if old2 in content:
    content = content.replace(old2, new2)
    print("2. Intermittent fixed")
else:
    # Try to find with different encoding
    pos = content.find('double correction_x = 0.0, correction_y = 0.0;')
    if pos >= 0:
        print(f"2. Found at {pos}: {repr(content[pos:pos+400])}")
    else:
        print("2. Not found")

# Fix 3: Remove the novices agressive correction block
old3 = '        // Les novices corrigent plus agressivement → oscillations\n        if (profile_.skill < 0.5) {\n            correction_x *= 1.0 + (0.5 - profile_.skill);\n            correction_y *= 1.0 + (0.5 - profile_.skill);\n        }'
if old3 in content:
    content = content.replace(old3, '        // (correction douce, pas d oscillations)')
    print("3. Novice aggression removed")

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\HumanizedMovement.cpp', 'w', encoding='utf-8') as f:
    f.write(content)
print("Done")