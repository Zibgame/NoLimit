"""Analyse the existing web UI structure."""
import json
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\web\app.js', 'r', encoding='utf-8') as f:
    content = f.read()
print(f"Size: {len(content)} chars")
print("=== FIRST 8000 CHARS ===")
print(content[:8000])
print("\n=== LAST 4000 CHARS ===")
print(content[-4000:])