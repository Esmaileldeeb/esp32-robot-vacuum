#!/usr/bin/env python3
"""Rebuild dashboard_html.h from dashboard.html."""
from pathlib import Path

SKETCH = Path(__file__).resolve().parent.parent / "ESP32_Robot_Vacuum_v2"
HEADER = '''// Wi-Fi console page, served by the robot at http://192.168.4.1
// Generated from dashboard.html by tools/embed_dashboard.py. Edit the HTML, then run the script.
#pragma once
#include <Arduino.h>

const char DASHBOARD_HTML[] PROGMEM = R"HTMLPAGE('''

html = (SKETCH / "dashboard.html").read_text(encoding="utf-8")
if ')HTMLPAGE"' in html:
    raise SystemExit("dashboard.html contains the raw-string terminator")
(SKETCH / "dashboard_html.h").write_text(HEADER + html + ')HTMLPAGE";\n', encoding="utf-8")
print("Updated dashboard_html.h")
