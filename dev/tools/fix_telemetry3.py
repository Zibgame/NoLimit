"""Fix the telemetry endpoint."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

old = '{"ort",state.version}}});\n        });'
new = '{"ort",state.version},{"tigerActive",state.tiger_active},{"tigerTargetX",state.tiger_target_x},{"tigerTargetY",state.tiger_target_y},{"tigerScreenX",state.tiger_screen_x},{"tigerScreenY",state.tiger_screen_y},{"tigerTargetScore",state.tiger_target_score},{"tigerAimPhase",state.tiger_aim_phase},{"tigerShotsFired",state.tiger_shots_fired},{"tigerShotsHit",state.tiger_shots_hit}}});\n        });'

if old in content:
    content = content.replace(old, new)
    with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'w', encoding='utf-8') as f:
        f.write(content)
    print("DONE - tiger telemetry added")
else:
    print(f"Could not find, trying alternative...")
    # Look at the exact content around 'ort'
    pos = content.find('{"ort",state.version}')
    print(f"Content from pos {pos}: {repr(content[pos:pos+40])}")