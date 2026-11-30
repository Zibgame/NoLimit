"""Fetch key pages for research."""
import requests, json, sys, os, re
from html.parser import HTMLParser

class TextExtractor(HTMLParser):
    def __init__(self):
        super().__init__()
        self._text = []
        self._skip = False
    def handle_starttag(self, tag, attrs):
        if tag in ('script','style','noscript'):
            self._skip = True
    def handle_endtag(self, tag):
        if tag in ('script','style','noscript'):
            self._skip = False
    def handle_data(self, data):
        if not self._skip:
            self._text.append(data.strip())
    def get_text(self):
        return '\n'.join(t for t in self._text if t)

URLS = {
    "makcu_api": "https://makcu.com/en/api/",
    "makcu_dev": "https://makcu.com/en/developers/",
    "makcu_protocol": "https://deepwiki.com/guobaren/ESP32-S3-HID-Bridge/2.4-makcu-protocol-implementations-(v2v3v4)",
    "strokes_of_insight": "https://www.sciencedirect.com/science/article/pii/S0306457316300723",
    "intermittent_control": "https://link.springer.com/article/10.1007/s00422-010-0416-4",
    "signal_dependent_noise": "https://www.nature.com/articles/29528",
    "fps_kinematic_markers": "https://academic.oup.com/pnasnexus/article/2/8/pgad249/7233873",
    "fps_aim_model": "https://www.sciencedirect.com/science/article/pii/S1071581925000606",
    "aimlab_expertise": "https://www.frontiersin.org/journals/human-neuroscience/articles/10.3389/fnhum.2022.979293/full",
}

for name, url in URLS.items():
    try:
        r = requests.get(url, timeout=15, 
            headers={'User-Agent': 'Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36'})
        ext = TextExtractor()
        ext.feed(r.text)
        text = ext.get_text()[:8000]
        # Save to file
        fpath = os.path.join(os.path.dirname(__file__), f"research_{name}.txt")
        with open(fpath, 'w', encoding='utf-8') as f:
            f.write(f"URL: {url}\nStatus: {r.status_code}\n\n{text}")
        print(f"[OK] {name} -> {len(text)} chars -> {fpath}")
    except Exception as e:
        print(f"[ERR] {name}: {e}")