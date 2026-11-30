"""Clean up unused functions from AimingEngine.cpp"""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\native\Aiming\AimingEngine.cpp', 'r', encoding='utf-8') as f:
    content = f.read()

# Find the namespace and the aim of the file
ns_pos = content.find('namespace nolimit::aiming {')
impl_pos = content.find('Aiming Engine Implementation')

print(f"namespace at: {ns_pos}")
print(f"Implementation at: {impl_pos}")

# Find what's between namespace and implementation
mid = content[ns_pos:impl_pos]
print(f"Content between namespace and Implementation ({len(mid)} chars):")
print(repr(mid[:200]))
print("...")
print(repr(mid[-200:]))