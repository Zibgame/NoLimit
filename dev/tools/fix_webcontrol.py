"""Fix WebControl.cpp settings_json function."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Find the broken settings_json return statement
old = '''        {"tiger",tiger_json(c.tiger)},
            {"color",hex_color(c.fov_color)},{"opacity",c.fov_color.a}}},'''

# The problem is clear: `{"tiger",tiger_json(c.tiger)},` was inserted but the 
# original fov line is missing its outer `{"fov",` prefix
# Let me find the right context
marker = '{"tiger",tiger_json(c.tiger)},'
pos = content.find(marker)
if pos > 0:
    # Find the complete settings_json return and rewrite it
    # Look for beginning of return statement
    start_marker = 'return {{"boxes"'
    start = content.find(start_marker, pos - 500)
    if start < 0:
        start = content.find('return {{"boxes"')
    
    # Find closing of the return
    end_marker = '{"model",{{"path",s.model_path}}}};'
    end = content.find(end_marker, pos)
    if end >= 0:
        end += len(end_marker)
        
        print(f"Found return from {start} to {end}")
        print("Old content:")
        print(content[start:end])
        print("==========")
        
        # Build correct JSON
        correct = '''    return {{"boxes",style_json(c.boxes)},{"heads",heads},{"hud",{{"fps",c.show_fps},{"color",hex_color(c.fps_color)}}},
        {"detection",{{"confidence",c.confidence},{"iou",c.iou},{"classFilter",c.class_filter},
            {"format",c.format},{"cpu",c.cpu},{"stretch",c.stretch},{"holdMs",c.hold_ms},
            {"tracking",c.tracking},{"predictionMs",c.prediction_ms},{"staleMs",c.stale_ms},{"inputSize",c.input_size},{"captureSize",c.capture_size}}},
        {"tiger",tiger_json(c.tiger)},
        {"fov",{{"enabled",c.fov_enabled},{"radius",c.fov_radius},{"width",c.fov_thickness},
            {"color",hex_color(c.fov_color)},{"opacity",c.fov_color.a}}},
        {"capture",{{"monitor",c.monitor_index},{"mode",s.demo?"demo":s.screen?"screen":"file"},{"path",s.source_path}}},
        {"model",{{"path",s.model_path}}}};'''
        
        content = content[:start] + correct + content[end:]
        
        with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'w', encoding='utf-8') as f:
            f.write(content)
        print("Fixed!")
    else:
        print("Could not find end marker")
else:
    print("Not found")