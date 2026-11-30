"""Fix the telemetry endpoint in WebControl.cpp."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'r', encoding='utf-8') as f:
    lines = f.readlines()

# Find line with hardware/ort
for i, line in enumerate(lines):
    if 'hardware' in line and 'ort' in line:
        print(f"Found at line {i+1}: {line[:80]}...")
        # Replace this line
        old_line = line.rstrip()
        new_line = old_line.replace(
            '{"hardware",state.hardware},{"ort",state.version}}});',
            '{"hardware",state.hardware},{"ort",state.version},{"tigerActive",state.tiger_active},{"tigerTargetX",state.tiger_target_x},{"tigerTargetY",state.tiger_target_y},{"tigerScreenX",state.tiger_screen_x},{"tigerScreenY",state.tiger_screen_y},{"tigerTargetScore",state.tiger_target_score},{"tigerAimPhase",state.tiger_aim_phase},{"tigerShotsFired",state.tiger_shots_fired},{"tigerShotsHit",state.tiger_shots_hit}}});'
        )
        lines[i] = new_line + '\n'
        print(f"Replaced with: {new_line[:80]}...")
        break
else:
    print("Could not find hardware/ort line")
    # Search for it differently
    for i, line in enumerate(lines):
        if 'hardware' in line:
            print(f"Found 'hardware' at line {i+1}: {line.strip()[:100]}")
        if 'ort' in line:
            print(f"Found 'ort' at line {i+1}: {line.strip()[:100]}")

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'w', encoding='utf-8') as f:
    f.writelines(lines)
print("Done")