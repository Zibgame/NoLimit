"""Fix jerky movement in HumanizedMovement.cpp update()."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\HumanizedMovement.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Fix 1: Reduce blend factor from 0.5-0.8 to 0.05-0.15
old_blend = '    // Combiner Minimum Jerk + Sigma-Lognormal (poids égaux pour l instant)\n    const double blend = 0.5 + (1.0 - profile_.skill) * 0.3; // plus de poids lognormal pour novices\n    desired_x = desired_x * (1.0 - blend) + stroke_dx * blend;\n    desired_y = desired_y * (1.0 - blend) + stroke_dy * blend;'
new_blend = '    // Sigma-Lognormal : micro-ajustements seulement (5-15% du mouvement)\n    const double blend = 0.05 + (1.0 - profile_.skill) * 0.10;\n    desired_x += (stroke_dx - desired_x) * blend;\n    desired_y += (stroke_dy - desired_y) * blend;'

if old_blend in content:
    content = content.replace(old_blend, new_blend)
    print("Fixed 1: Reduced blend factor")
else:
    print("Fixed 1: Blend pattern not found, searching...")
    # Find what's around "Combiner"
    pos = content.find('Combiner')
    if pos >= 0:
        end = content.find('\n\n', pos)
        if end < 0: end = pos + 200
        print(repr(content[pos:end]))

# Fix 2: Make intermittent corrections smooth instead of jumpy
# Replace the block where corrections are added
old_corrections = '''    // === 5. Intermittent Control (toutes les ~100ms) ===
    double correction_x = 0.0, correction_y = 0.0;
    if (t - state_.last_correction_ms >= profile_.correction_interval_ms) {
        state_.last_correction_ms = t;
        state_.correction_count++;

        // Erreur residuelle
        const double err_x = state_.target_x - state_.x;
        const double err_y = state_.target_y - state_.y;

        // Correction proportionnelle (gain ~0.5-0.7, sous-unitaire = undershoot naturel)
        const double gain = 0.5 + profile_.skill * 0.2;
        correction_x = err_x * gain;
        correction_y = err_y * gain;

        // Les novices corrigent plus agressivement → oscillations
        if (profile_.skill < 0.5) {
            correction_x *= 1.0 + (0.5 - profile_.skill);
            correction_y *= 1.0 + (0.5 - profile_.skill);
        }
    }'''

new_corrections = '''    // === 5. Intermittent Control (toutes les ~100ms) ===
    // Au lieu d ajouter un saut, on ajuste en douceur la cible restante
    if (t - state_.last_correction_ms >= profile_.correction_interval_ms) {
        state_.last_correction_ms = t;
        state_.correction_count++;

        // Erreur residuelle (distance restante jusqu a la cible)
        const double err_x = state_.target_x - desired_x;
        const double err_y = state_.target_y - desired_y;

        // Rediriger legerement la trajectoire restante
        // Gain doux : 0.3-0.5, les pros corrigent mieux
        const double gain = 0.3 + profile_.skill * 0.2;

        // Au lieu d ajouter un delta, on modifie desired_x/y directement
        // (la difference avec state_.x sera appliquee via la velocite)
        desired_x += err_x * gain * 0.15;
        desired_y += err_y * gain * 0.15;
    }'''

if old_corrections in content:
    content = content.replace(old_corrections, new_corrections)
    print("Fixed 2: Smooth intermittent corrections")
else:
    print("Fixed 2: Correction pattern not found")
    pos = content.find('Intermittent Control')
    if pos >= 0:
        end = content.find('\n\n', pos)
        if end < 0: end = pos + 300
        print(repr(content[pos:end+200]))

# Fix 3: Ensure continuous movement - remove early termination that causes stops
old_early = '''    // Si proche de la cible, terminer en douceur
    if (state_.remaining_distance < 1.0 && tau > 0.8) {
        state_.completed = true;
        move_dx = state_.target_x - state_.x;
        move_dy = state_.target_y - state_.y;
    }'''

new_early = '''    // Fin en douceur : on se rapproche jusqu a etre vraiment sur la cible
    // (pas d arret brutal, la velocite naturelle du jerk termine le mouvement)'''

if old_early in content:
    content = content.replace(old_early, new_early)
    print("Fixed 3: Removed early termination")
else:
    print("Fixed 3: Early termination not found")
    pos = content.find('proche de la cible')
    if pos >= 0:
        end = content.find('\n\n', pos)
        if end < 0: end = pos + 150
        print(repr(content[pos:end]))

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\HumanizedMovement.cpp', 'w', encoding='utf-8') as f:
    f.write(content)
print("Done")