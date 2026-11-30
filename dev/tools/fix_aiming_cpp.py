"""Fix AimingEngine.cpp - remove intermittent_ ref and duplicate headers."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Remove intermittent_ ref from reset()
content = content.replace(
    '    submovement_index_ = 0;\n    intermittent_.last_correction_time_ms = 0;',
    '    submovement_index_ = 0;'
)

# Fix duplicate headers
old_headers = '// ============================================================================\n// Tous les modèles scientifiques sont dans HumanizedMovement\n// (Minimum Jerk, Sigma-Lognormal, Fitts, Signal-Dependent Noise,\n//  Intermittent Control, Two-Thirds Power Law, Tremblement physiologique)\n// ============================================================================\n// Aiming Engine Implementation\n// ============================================================================\n// Aiming Engine Implementation\n// ============================================================================'
new_headers = '// ============================================================================\n// Délègue les modèles scientifiques à HumanizedMovement\n// ============================================================================\n// Aiming Engine Implementation\n// ============================================================================'

if old_headers in content:
    content = content.replace(old_headers, new_headers)
    print("Fixed headers")
else:
    print("Headers not found - checking...")
    # Find the section
    pos = content.find('Tous les mod')
    if pos >= 0:
        end = content.find('\n\n', pos)
        print(f"At {pos}: {repr(content[pos:pos+150])}")

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'w', encoding='utf-8') as f:
    f.write(content)

print("Done")