"""Integrate AimingEngine into Main.cpp and add Tiger Bot CSS."""
import re

# === Part 1: Add include to Main.cpp ===
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\App\Main.cpp', 'r', encoding='utf-8') as f:
    main_cpp = f.read()

# Add include
old_include = '#include <NoLimit/Renderer/MotionTracker.hpp>\n#include <fstream>'
if old_include in main_cpp:
    main_cpp = main_cpp.replace(old_include, '#include <NoLimit/Renderer/MotionTracker.hpp>\n#include <NoLimit/Aiming/AimingEngine.hpp>\n#include <fstream>')
    print("1. Added AimingEngine include")

# Find where to add AimingEngine instance - after tracker
old_tracker = 'renderer::MotionTracker tracker;'
if old_tracker in main_cpp:
    main_cpp = main_cpp.replace(old_tracker, 'renderer::MotionTracker tracker;\n    aiming::AimingEngine aiming_engine;')
    print("2. Added AimingEngine instance")

# Add aiming engine update in the render loop - after tracker.update(latest)
old_update = 'tracker.update(latest);'
# Only replace the one in the render loop (not the reset one)
# Find the second occurrence (first is in commit(), second is in the render loop)
count = 0
new_main = []
for line in main_cpp.split('\n'):
    if 'tracker.update(latest);' in line:
        count += 1
        if count == 2:  # Second occurrence is in the render loop
            line = line.replace('tracker.update(latest);', 
                                'tracker.update(latest);\n            // Tiger Bot aim assist\n            POINT cursor;GetCursorPos(&cursor);\n            aiming_engine.update(latest,controls.tiger,static_cast<double>(cursor.x),static_cast<double>(cursor.y),renderer.width(),renderer.height());')
            print("3. Added aiming engine update in render loop")
    new_main.append(line)
main_cpp = '\n'.join(new_main)

# Add Tiger Bot telemetry to publish view
old_publish = 'view.eof=pipeline&&pipeline->eof();'
if old_publish in main_cpp:
    main_cpp = main_cpp.replace(old_publish, 
        'view.eof=pipeline&&pipeline->eof();\n    view.tiger_active=aiming_engine.is_active();\n    view.tiger_target_x=aiming_engine.target_x();\n    view.tiger_target_y=aiming_engine.target_y();\n    view.tiger_target_score=aiming_engine.target_score();\n    view.tiger_aim_phase=aiming_engine.aim_phase();\n    view.tiger_shots_fired=aiming_engine.shots_fired();')
    print("4. Added Tiger Bot telemetry to view")

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\App\Main.cpp', 'w', encoding='utf-8') as f:
    f.write(main_cpp)
print("Main.cpp updated")

# === Part 2: Add Tiger Bot CSS ===
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\web\style.css', 'r', encoding='utf-8') as f:
    css = f.read()

tiger_css = '''
/* === Tiger Bot === */
.tiger-status {
    display: flex;
    align-items: center;
    gap: 10px;
    padding: 12px 16px;
    background: var(--bg-raised);
    border-radius: 8px;
    margin-bottom: 16px;
}
.status-indicator {
    width: 12px; height: 12px;
    border-radius: 50%;
    background: #555;
    transition: all 0.3s;
}
.status-indicator.active { background: #22c55e; box-shadow: 0 0 12px rgba(34,197,94,0.6); }
.status-indicator.tracking { background: #f59e0b; box-shadow: 0 0 8px rgba(245,158,11,0.5); }
.tiger-status span { font-size: 14px; color: var(--text); font-weight: 500; }
.tiger-stats {
    display: grid;
    grid-template-columns: repeat(3, 1fr);
    gap: 8px;
    margin-bottom: 16px;
}
.tiger-stats > div {
    background: var(--bg-raised);
    border-radius: 8px;
    padding: 10px 12px;
    text-align: center;
}
.tiger-stats .stat-label { font-size: 11px; color: var(--text-dim); text-transform: uppercase; letter-spacing: 0.5px; }
.tiger-stats span + span { display: block; font-size: 20px; font-weight: 700; color: var(--accent); margin-top: 2px; }
.sci-models dl { display: grid; gap: 4px; }
.sci-models dt { font-size: 12px; color: var(--text-dim); }
.sci-models dd { font-size: 13px; color: var(--accent); text-align: right; }
'''

if tiger_css not in css:
    css += tiger_css
    with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\web\style.css', 'w', encoding='utf-8') as f:
        f.write(css)
    print("5. Added Tiger Bot CSS")
else:
    print("5. CSS already present")

print("All done!")