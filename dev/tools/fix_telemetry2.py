"""Fix the telemetry endpoint - direct line replacement."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Find the exact pattern
import re
pattern = r'\{"hardware",state\.hardware\},\{"ort",state\.version\}\}\)\}\);'
match = re.search(pattern, content)
if match:
    print(f"Found at pos {match.start()}: {match.group()}")
    old = match.group()
    new = old.replace(
        '{"ort",state.version}}});',
        '{"ort",state.version},{"tigerActive",state.tiger_active},{"tigerTargetX",state.tiger_target_x},{"tigerTargetY",state.tiger_target_y},{"tigerScreenX",state.tiger_screen_x},{"tigerScreenY",state.tiger_screen_y},{"tigerTargetScore",state.tiger_target_score},{"tigerAimPhase",state.tiger_aim_phase},{"tigerShotsFired",state.tiger_shots_fired},{"tigerShotsHit",state.tiger_shots_hit}}});'
    )
    content = content[:match.start()] + new + content[match.end():]
    with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'w', encoding='utf-8') as f:
        f.write(content)
    print("DONE - tiger telemetry added to state endpoint")
else:
    print("Could not find pattern with regex")
    # Try simpler search
    pos = content.find('{"ort",state.version}')
    if pos > 0:
        print(f"Found 'ort' at pos {pos}")
        print(f"Context: ...{content[pos-20:pos+50]}...")