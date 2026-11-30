"""Fix WebControl.cpp syntax error from broken JSON merge."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\UI\WebControl.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# The issue: `{"tiger",tiger_json(c.tiger)},` was inserted INSIDE the return statement
# breaking the JSON. Let me find the broken area.
pos = content.find('{"tiger",tiger_json(c.tiger)}')
if pos > 0:
    print(f"Found 'tiger' JSON at pos {pos}")
    # Show surrounding context
    start = max(0, pos - 100)
    end = min(len(content), pos + 200)
    print("=== BROKEN AREA ===")
    print(content[start:end])
    print("=== ===")
else:
    print("'tiger' not found - searching for settings_json")
    pos = content.find('settings_json')
    print(f"settings_json at {pos}")
    print(content[pos:pos+300])

print("\n---")
# Count braces
s = content[pos:pos+300]
opens = s.count('{')
closes = s.count('}')
print(f"Opens: {opens}, Closes: {closes}")