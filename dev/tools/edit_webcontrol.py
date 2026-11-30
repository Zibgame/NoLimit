"""Edit WebControl.cpp to add Tiger Bot settings parsing and telemetry."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# 1. Add tiger parsing in parse_settings (after s.model_path line)
old = 's.model_path=local_path(j.at("model").at("path"));\n    return s;'
new = 's.model_path=local_path(j.at("model").at("path"));\n    if(j.contains("tiger"))c.tiger=parse_tiger(j.at("tiger"));\n    return s;'
if old in content:
    content = content.replace(old, new)
    print("1. Added tiger parsing in parse_settings")
else:
    print("1. Could not find exact match")

# 2. Add tiger telemetry to the state response
old_telemetry = '{"hardware",state.hardware},{"ort",state.version}}});'
new_telemetry = '{"hardware",state.hardware},{"ort",state.version},{"tigerActive",state.tiger_active},{"tigerTargetX",state.tiger_target_x},{"tigerTargetY",state.tiger_target_y},{"tigerScreenX",state.tiger_screen_x},{"tigerScreenY",state.tiger_screen_y},{"tigerTargetScore",state.tiger_target_score},{"tigerAimPhase",state.tiger_aim_phase},{"tigerShotsFired",state.tiger_shots_fired},{"tigerShotsHit",state.tiger_shots_hit}}});'
if old_telemetry in content:
    content = content.replace(old_telemetry, new_telemetry)
    print("2. Added tiger telemetry to state response")
else:
    print("2. Could not find telemetry endpoint")

# 3. Add tiger to known_keys in the update method
old_update = 'auto next=settings_json(settings);known_keys(patch,next);next.merge_patch(patch);'
# The known_keys needs to accept tiger keys - add tiger schema to the baseline
old_baseline_merge = 'auto baseline=settings_json(settings);known_keys(j,baseline);baseline.merge_patch(j);'
new_baseline = 'auto baseline=settings_json(settings);add_tiger_keys(baseline);known_keys(j,baseline);baseline.merge_patch(j);'
if old_baseline_merge in content:
    content = content.replace(old_baseline_merge, new_baseline)
    print("3. Added tiger keys to baseline")
else:
    print("3. Could not find baseline merge")

# Also add tiger keys to update()
old_next = 'auto next=settings_json(settings);known_keys(patch,next);next.merge_patch(patch);'
new_next = 'auto next=settings_json(settings);add_tiger_keys(next);known_keys(patch,next);next.merge_patch(patch);'
if old_next in content:
    content = content.replace(old_next, new_next)
    print("4. Added tiger keys to update()")
else:
    print("4. Could not find update() keys")
    # Try to find where it is
    pos = content.find('known_keys(patch,next)')
    if pos > 0:
        print(f"  Found 'known_keys(patch,next)' at pos {pos}")
        print(f"  Context: {content[pos-50:pos+50]}")

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'w', encoding='utf-8') as f:
    f.write(content)
print("Done")