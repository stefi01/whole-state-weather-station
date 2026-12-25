#!/usr/bin/env python3
"""Download real Esri imagery and write PROGMEM JPEG hex headers."""
import io
import urllib.request
from pathlib import Path
from PIL import Image

OUT = Path("/agent/repos/tmp-cafd02c9e9d88259/ct-weather-desk-43/sketch/ct_weather/maps")
OUT.mkdir(parents=True, exist_ok=True)

STATES = [
    ("Alabama", "AL", 30.14, -88.47, 35.01, -84.89),
    ("Alaska", "AK", 51.20, -170.0, 71.44, -129.98),
    ("Arizona", "AZ", 31.33, -114.82, 37.00, -109.04),
    ("Arkansas", "AR", 33.00, -94.62, 36.50, -89.64),
    ("California", "CA", 32.53, -124.41, 42.01, -114.13),
    ("Colorado", "CO", 36.99, -109.06, 41.00, -102.04),
    ("Connecticut", "CT", 40.98, -73.73, 42.05, -71.79),
    ("Delaware", "DE", 38.45, -75.79, 39.84, -75.05),
    ("District of Columbia", "DC", 38.79, -77.12, 38.995, -76.91),
    ("Florida", "FL", 24.52, -87.63, 31.00, -80.03),
    ("Georgia", "GA", 30.36, -85.61, 35.00, -80.84),
    ("Hawaii", "HI", 18.91, -160.25, 22.24, -154.81),
    ("Idaho", "ID", 41.99, -117.24, 49.00, -111.04),
    ("Illinois", "IL", 36.97, -91.51, 42.51, -87.02),
    ("Indiana", "IN", 37.77, -88.10, 41.76, -84.78),
    ("Iowa", "IA", 40.38, -96.64, 43.50, -90.14),
    ("Kansas", "KS", 36.99, -102.05, 40.00, -94.59),
    ("Kentucky", "KY", 36.50, -89.57, 39.15, -81.96),
    ("Louisiana", "LA", 28.93, -94.04, 33.02, -88.82),
    ("Maine", "ME", 43.06, -71.08, 47.46, -66.95),
    ("Maryland", "MD", 37.91, -79.49, 39.72, -75.05),
    ("Massachusetts", "MA", 41.24, -73.51, 42.89, -69.93),
    ("Michigan", "MI", 41.70, -90.42, 48.31, -82.41),
    ("Minnesota", "MN", 43.50, -97.24, 49.38, -89.49),
    ("Mississippi", "MS", 30.17, -91.66, 35.00, -88.10),
    ("Missouri", "MO", 35.995, -95.77, 40.61, -89.10),
    ("Montana", "MT", 44.36, -116.05, 49.00, -104.04),
    ("Nebraska", "NE", 40.00, -104.05, 43.00, -95.31),
    ("Nevada", "NV", 35.00, -120.01, 42.00, -114.04),
    ("New Hampshire", "NH", 42.70, -72.56, 45.31, -70.70),
    ("New Jersey", "NJ", 38.93, -75.56, 41.36, -73.89),
    ("New Mexico", "NM", 31.33, -109.05, 37.00, -103.00),
    ("New York", "NY", 40.50, -79.76, 45.02, -71.86),
    ("North Carolina", "NC", 33.84, -84.32, 36.59, -75.46),
    ("North Dakota", "ND", 45.94, -104.05, 49.00, -96.55),
    ("Ohio", "OH", 38.40, -84.82, 42.33, -80.52),
    ("Oklahoma", "OK", 33.62, -103.00, 37.00, -94.43),
    ("Oregon", "OR", 41.99, -124.57, 46.29, -116.46),
    ("Pennsylvania", "PA", 39.72, -80.52, 42.27, -74.69),
    ("Rhode Island", "RI", 41.15, -71.86, 42.02, -71.12),
    ("South Carolina", "SC", 32.03, -83.35, 35.22, -78.54),
    ("South Dakota", "SD", 42.48, -104.06, 45.95, -96.44),
    ("Tennessee", "TN", 34.98, -90.31, 36.68, -81.65),
    ("Texas", "TX", 25.84, -106.65, 36.50, -93.51),
    ("Utah", "UT", 36.998, -114.05, 42.00, -109.04),
    ("Vermont", "VT", 42.73, -73.44, 45.02, -71.46),
    ("Virginia", "VA", 36.54, -83.68, 39.47, -75.24),
    ("Washington", "WA", 45.54, -124.85, 49.00, -116.92),
    ("West Virginia", "WV", 37.20, -82.64, 40.64, -77.72),
    ("Wisconsin", "WI", 42.49, -92.89, 47.31, -86.25),
    ("Wyoming", "WY", 40.99, -111.06, 45.01, -104.05),
]
USA = ("United States", "USA", 24.0, -125.0, 50.0, -66.0)

def fetch(west, south, east, north, w=640, h=280):
    url = (
        "https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/export"
        f"?bbox={west},{south},{east},{north}&bboxSR=4326&imageSR=4326"
        f"&size={w},{h}&format=jpg&f=image"
    )
    req = urllib.request.Request(url, headers={"User-Agent": "CTWeatherDesk/1.0"})
    data = None
    last = None
    for attempt in range(4):
        try:
            with urllib.request.urlopen(req, timeout=40) as r:
                data = r.read()
            break
        except Exception as exc:
            last = exc
            print("  retry", attempt + 1, exc, flush=True)
    if data is None:
        raise last
    im = Image.open(io.BytesIO(data)).convert("RGB")
    if im.size != (w, h):
        im = im.resize((w, h), Image.Resampling.LANCZOS)
    buf = io.BytesIO()
    im.save(buf, format="JPEG", quality=50, optimize=True)
    return im, buf.getvalue()

def write_hex(path, symbol, jpg, south, west, north, east, title):
    lines = [
        "#pragma once",
        "#include <pgmspace.h>",
        f"/* Real Esri World Imagery for {title}. */",
        f"static const float {symbol}_SOUTH = {south:.4f}f;",
        f"static const float {symbol}_WEST = {west:.4f}f;",
        f"static const float {symbol}_NORTH = {north:.4f}f;",
        f"static const float {symbol}_EAST = {east:.4f}f;",
        f"static const unsigned {symbol}_LEN = {len(jpg)};",
        f"static const uint8_t {symbol}_JPG[] PROGMEM = {{",
    ]
    row = []
    for i, b in enumerate(jpg):
        row.append(f"0x{b:02X}")
        if len(row) == 16:
            lines.append("  " + ",".join(row) + ",")
            row = []
    if row:
        lines.append("  " + ",".join(row))
    lines.append("};")
    path.write_text("\n".join(lines) + "\n")

def main():
    items = [("usa", USA)] + [(s[1].lower(), s) for s in STATES]
    total = 0
    index = []
    for key, rec in items:
        name, abbr, south, west, north, east = rec
        print("fetch", abbr, flush=True)
        im, jpg = fetch(west, south, east, north)
        sym = "MAP_" + abbr
        write_hex(OUT / f"{abbr.lower()}.h", sym, jpg, south, west, north, east, name)
        raw = Path("/tmp/wxmaps/jpg")
        raw.mkdir(parents=True, exist_ok=True)
        im.save(raw / f"{abbr.lower()}.jpg", quality=85)
        total += len(jpg)
        index.append((abbr, sym, name, len(jpg)))
        print(" ", len(jpg), "total", total, flush=True)
    print("GRAND", total, "files", len(index))

if __name__ == "__main__":
    main()
