"""Modify index.html to add Tiger Bot tab panel."""
with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\web\index.html', 'r', encoding='utf-8') as f:
    html = f.read()

# Add tiger tab panel after workshop panel
old = '<section class="tab-panel" data-panel="workshop" hidden><div id="workshop-controls"></div></section>\n<section class="tab-panel" data-panel="system" hidden><div id="system-controls"></div></section>'
new = '<section class="tab-panel" data-panel="workshop" hidden><div id="workshop-controls"></div></section>\n<section class="tab-panel" data-panel="tiger" hidden><div id="tiger-controls"></div></section>\n<section class="tab-panel" data-panel="system" hidden><div id="system-controls"></div></section>'

if old in html:
    html = html.replace(old, new)
    with open(r'C:\Users\faniz\Documents\Projects\NoLimit\src\web\index.html', 'w', encoding='utf-8') as f:
        f.write(html)
    print("OK - Tiger Bot panel added to HTML")
else:
    print("NOT FOUND")