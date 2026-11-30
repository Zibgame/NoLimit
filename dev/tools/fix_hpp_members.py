"""Add Bezier member variables properly."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\include\NoLimit\Aiming\HumanizedMovement.hpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Find rng_ declaration and add member vars after it
old = '    std::mt19937_64 rng_;\n\n    // Calcule la durée Fitts'
new = '    std::mt19937_64 rng_;\n\n    // Points de contr\xf4le B\xe9zier (chemin courbe)\n    double bezier_p1x_ = 0, bezier_p1y_ = 0;\n    double bezier_p2x_ = 0, bezier_p2y_ = 0;\n    bool use_bezier_ = true;\n\n    // Calcule la durée Fitts'

if old in content:
    content = content.replace(old, new)
    with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\include\NoLimit\Aiming\HumanizedMovement.hpp', 'w', encoding='utf-8') as f:
        f.write(content)
    print("OK - member variables added")
else:
    print("Match not found")
    # Print what's around rng_
    pos = content.find('mt19937_64 rng_')
    if pos >= 0:
        print(repr(content[pos-5:pos+80]))