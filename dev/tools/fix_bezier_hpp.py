"""Add Bezier member variables to HumanizedMovement.hpp"""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\include\NoLimit\Aiming\HumanizedMovement.hpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Add bezier member vars after rng_
old = '    std::mt19937_64 rng_;\n\n    // Bézier\n    double bezier_p1x_ = 0, bezier_p1y_ = 0;\n    double bezier_p2x_ = 0, bezier_p2y_ = 0;\n    bool use_bezier_ = true;\n\n    // Calcule la durée Fitts'
new = '    std::mt19937_64 rng_;\n\n    // Points de contrôle Bézier (chemin courbe)\n    double bezier_p1x_ = 0, bezier_p1y_ = 0;\n    double bezier_p2x_ = 0, bezier_p2y_ = 0;\n    bool use_bezier_ = true;\n\n    // Calcule la durée Fitts'

if old in content:
    content = content.replace(old, new)
    print("Bezier vars already present, skipping")
else:
    # Check if they're already there
    if 'bezier_p1x_' in content:
        print("Bezier vars already present")
    else:
        # Find line after rng_
        pos = content.find('std::mt19937_64 rng_;')
        if pos > 0:
            eol = content.find('\n', pos)
            insert_at = eol + 1
            new_vars = '\n    // Points de contrôle Bézier (chemin courbe)\n    double bezier_p1x_ = 0, bezier_p1y_ = 0;\n    double bezier_p2x_ = 0, bezier_p2y_ = 0;\n    bool use_bezier_ = true;\n'
            content = content[:insert_at] + new_vars + content[insert_at:]
            print(f"Added at pos {insert_at}")

with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\include\NoLimit\Aiming\HumanizedMovement.hpp', 'w', encoding='utf-8') as f:
    f.write(content)
print("Done")