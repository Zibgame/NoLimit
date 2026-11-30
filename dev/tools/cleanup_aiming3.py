"""Clean up unused functions - direct position-based edit."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Find positions
ns_pos = content.find('namespace nolimit::aiming {')
impl_pos = content.find('// Aiming Engine Implementation\n// ======')
# If the above is not found, search for "Aiming Engine Implementation"
if impl_pos < 0:
    impl_pos = content.find('Aiming Engine Implementation')
    if impl_pos >= 0:
        # Go to end of that comment block
        impl_pos = content.find('\n', impl_pos + 50) + 1

# Find the first function after namespace
func_pos = content.find('double minimum_jerk', ns_pos)

# Find the last function before implementation comment - look for the closing brace of IntermittentController
last_func_end = content.find('return {current.yaw', impl_pos - 300)
if last_func_end > 0:
    last_func_end = content.find('\n\n', last_func_end) + 1

print(f"ns_pos={ns_pos}, func_pos={func_pos}, last_func_end={last_func_end}, impl_pos={impl_pos}")

# Replace from after namespace line to before Implementation comment
before = content[:ns_pos]
# Find end of namespace line
ns_line_end = content.find('\n', ns_pos + 30) + 1
middle = content[ns_line_end:impl_pos]
after = content[impl_pos:]

print(f"Removing {len(middle)} chars of old model functions")
print(f"New namespace section: '{content[ns_pos:ns_line_end]}Tous les modèles...'")

new_middle = """
// Tous les modèles scientifiques sont dans HumanizedMovement
// (Minimum Jerk, Sigma-Lognormal, Fitts, Signal-Dependent Noise,
//  Intermittent Control, Two-Thirds Power Law, Tremblement physiologique)
// ============================================================================
// Aiming Engine Implementation
// ============================================================================
""".lstrip('\n')

new_content = before + content[ns_pos:ns_line_end] + new_middle + after

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'w', encoding='utf-8') as f:
    f.write(new_content)

print("Done - cleaned up old functions")
print(f"New file size: {len(new_content)} chars")