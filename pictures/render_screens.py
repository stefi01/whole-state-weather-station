#!/usr/bin/env python3
"""Draw the 4.3 inch weather desk screens from the real stored maps.

These are drawings of the screens, not photos of a flashed unit.
Map pixels come from the same Esri World Imagery used in the hex files.
Storm pixels come from the Iowa State NEXRAD download saved for this drawing.
"""

import json
import math
import re
from datetime import datetime
from pathlib import Path
from zoneinfo import ZoneInfo

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = Path(__file__).resolve().parent
MAPS = Path("/tmp/wxmaps")
W, H = 800, 480
BG = (6, 10, 18)
CARD = (14, 24, 40)
RIM = (40, 78, 110)
HOT = (255, 196, 48)
TXT = (230, 236, 242)
MUTE = (140, 160, 180)
UP = (80, 210, 140)
DN = (240, 80, 80)
PINK = (255, 70, 180)
SEA = (8, 24, 48)
AMB = (255, 160, 60)

FONT = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"
FONTB = "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf"

CT = dict(south=40.98, west=-73.73, north=42.05, east=-71.79)
TOWN = dict(south=41.2158, west=-73.5234, north=42.3158, east=-71.8234)
USA = dict(south=24.0, west=-125.0, north=50.0, east=-66.0)
HART = (41.7658, -72.6734)

CT_TOWNS = [
    ("Hartford", 41.77, -72.67),
    ("New Haven", 41.31, -72.93),
    ("Stamford", 41.05, -73.54),
    ("Bridgeport", 41.19, -73.20),
    ("New London", 41.36, -72.10),
]
USA_TOWNS = [
    ("Seattle", 47.61, -122.33), ("Los Angeles", 34.05, -118.24), ("Denver", 39.74, -104.99),
    ("Phoenix", 33.45, -112.07), ("Dallas", 32.78, -96.80), ("Chicago", 41.88, -87.63),
    ("Houston", 29.76, -95.37), ("Miami", 25.76, -80.19), ("Atlanta", 33.75, -84.39),
    ("New York", 40.71, -74.01), ("Boston", 42.36, -71.06), ("Hartford", 41.77, -72.67),
    ("Minneapolis", 44.98, -93.27), ("Detroit", 42.33, -83.05), ("San Francisco", 37.77, -122.42),
    ("Portland", 45.52, -122.68), ("Salt Lake", 40.76, -111.89), ("Kansas City", 39.10, -94.58),
    ("St Louis", 38.63, -90.20), ("Nashville", 36.16, -86.78), ("Charlotte", 35.23, -80.84),
    ("Philadelphia", 39.95, -75.17), ("Washington", 38.91, -77.04), ("New Orleans", 29.95, -90.07),
    ("Cleveland", 41.50, -81.69), ("Pittsburgh", 40.44, -79.99), ("Omaha", 41.26, -95.94),
    ("Oklahoma City", 35.47, -97.52),
]


def font(size, bold=False):
    return ImageFont.truetype(FONTB if bold else FONT, size)


def new():
    im = Image.new("RGB", (W, H), BG)
    return im, ImageDraw.Draw(im)


def chip(d, x, y, w, h, lab, on=False):
    d.rounded_rectangle((x, y, x + w, y + h), 8, fill=HOT if on else CARD, outline=RIM)
    f = font(16, True)
    bb = d.textbbox((0, 0), lab, font=f)
    tw, th = bb[2] - bb[0], bb[3] - bb[1]
    d.text((x + (w - tw) / 2, y + (h - th) / 2 - 1), lab, fill=BG if on else TXT, font=f)


def foot(d, active):
    for i, lab in enumerate(["MAP", "WX", "RAIN", "SKY", "SET", "MORE"]):
        chip(d, 8 + i * 132, 436, 124, 36, lab, lab == active)


def clock_text():
    now = datetime.now(ZoneInfo("America/New_York"))
    hour = now.hour % 12 or 12
    return f"{hour}:{now.minute:02d}", now


def clock(d):
    text, _ = clock_text()
    d.text((700, 12), text, fill=HOT, font=font(18, True))


def save(im, name):
    im.save(OUT / f"{name}.png")
    glass = im.resize((480, 272), Image.Resampling.LANCZOS)
    glass.save(OUT / f"{name}-glass-480x272.png")


def load_wx():
    data = json.loads((MAPS / "render" / "wx.json").read_text())
    cur = data["current"]
    day = data["daily"]
    def rnd(v):
        return int(v + (0.5 if v >= 0 else -0.5))
    def clock12(iso):
        hh = int(iso[11:13])
        mm = int(iso[14:16])
        h12 = hh % 12 or 12
        return f"{h12}:{mm:02d}{'p' if hh >= 12 else 'a'}"
    return {
        "temp": rnd(cur["temperature_2m"]),
        "feels": rnd(cur["apparent_temperature"]),
        "humid": rnd(cur["relative_humidity_2m"]),
        "wind": rnd(cur["wind_speed_10m"]),
        "gust": rnd(cur["wind_gusts_10m"]),
        "uv": rnd(cur["uv_index"]),
        "press": cur["pressure_msl"],
        "sky": "clear" if cur["weather_code"] == 0 else "cloudy",
        "hi": rnd(day["temperature_2m_max"][0]),
        "lo": rnd(day["temperature_2m_min"][0]),
        "rain": int(day["precipitation_probability_max"][0]),
        "rise": clock12(day["sunrise"][0]),
        "set": clock12(day["sunset"][0]),
        "rise_min": int(day["sunrise"][0][11:13]) * 60 + int(day["sunrise"][0][14:16]),
        "set_min": int(day["sunset"][0][11:13]) * 60 + int(day["sunset"][0][14:16]),
    }


WX = load_wx()


def radar_keep(rgb):
    r, g, b = rgb
    r5, g6, b5 = r >> 3, g >> 2, b >> 3
    if r5 > 24 and g6 > 48 and b5 > 22:
        return False
    mx, mn = max(r5, g6, b5), min(r5, g6, b5)
    if mx - mn < 10:
        return False
    green = g6 > 30 and g6 > r5 + 8 and g6 > b5 + 6
    yellow = r5 > 16 and g6 > 30 and b5 < 14 and g6 + 4 > r5
    red = r5 > 20 and r5 > g6 + 4 and b5 < 16
    return green or yellow or red


def overlay_radar(base, radar, src_box, dst_box):
    out = base.copy()
    px = out.load()
    rp = radar.load()
    rw, rh = radar.size
    for y in range(out.size[1]):
        lat = dst_box["north"] - (y + 0.5) / out.size[1] * (dst_box["north"] - dst_box["south"])
        if lat < src_box["south"] or lat > src_box["north"]:
            continue
        sy = int((src_box["north"] - lat) / (src_box["north"] - src_box["south"]) * rh)
        if sy < 0 or sy >= rh:
            continue
        for x in range(out.size[0]):
            lon = dst_box["west"] + (x + 0.5) / out.size[0] * (dst_box["east"] - dst_box["west"])
            if lon < src_box["west"] or lon > src_box["east"]:
                continue
            sx = int((lon - src_box["west"]) / (src_box["east"] - src_box["west"]) * rw)
            if sx < 0 or sx >= rw:
                continue
            col = rp[sx, sy]
            if radar_keep(col):
                px[x, y] = col
    return out


def map_xy(box, lon, lat, mx, my, mw, mh):
    x = mx + int((lon - box["west"]) / (box["east"] - box["west"]) * mw)
    y = my + int((box["north"] - lat) / (box["north"] - box["south"]) * mh)
    return x, y


def draw_map_screen(title, subtitle, image, box, towns, storm, zoom, loc_name, frame_note):
    im, d = new()
    d.text((12, 10), title, fill=HOT, font=font(18, True))
    d.text((12, 32), subtitle, fill=MUTE, font=font(14))
    clock(d)
    chip(d, 250, 8, 80, 32, "SAT", not storm)
    chip(d, 336, 8, 96, 32, "STORM", storm)
    chip(d, 438, 8, 44, 32, "-")
    chip(d, 488, 8, 44, 32, "+")
    chip(d, 538, 8, 88, 32, "PAUSE", True)
    mx, my, mw, mh = 0, 52, 800, 280
    shown = image.resize((mw, mh), Image.Resampling.LANCZOS)
    im.paste(shown, (mx, my))
    f = font(11)
    used = 0
    limit = 28 if box is USA else 12
    placed = []
    px, py = map_xy(box, HART[1], HART[0], mx, my, mw, mh)
    if mx <= px < mx + mw and my <= py < my + mh:
        placed.append(d.textbbox((px + 8, py - 12), loc_name, font=font(16, True)))
    for name, lat, lon in towns:
        if not (box["west"] <= lon <= box["east"] and box["south"] <= lat <= box["north"]):
            continue
        x, y = map_xy(box, lon, lat, mx, my, mw, mh)
        d.ellipse((x - 3, y - 3, x + 3, y + 3), fill=HOT)
        bb = d.textbbox((x + 5, y - 6), name, font=f)
        clash = any(not (bb[2] < p[0] or bb[0] > p[2] or bb[3] < p[1] or bb[1] > p[3]) for p in placed)
        if not clash and bb[2] < mx + mw - 2 and bb[0] > mx + 2:
            d.text((x + 6, y - 5), name, fill=(8, 16, 28), font=f)
            d.text((x + 5, y - 6), name, fill=TXT, font=f)
            placed.append(bb)
        used += 1
        if used >= limit:
            break
    px, py = map_xy(box, HART[1], HART[0], mx, my, mw, mh)
    if mx <= px < mx + mw and my <= py < my + mh:
        d.ellipse((px - 4, py - 4, px + 4, py + 4), fill=PINK)
        d.text((px + 8, py - 12), loc_name, fill=TXT, font=font(16, True))
    d.text((12, 348), f"zoom {zoom}", fill=TXT, font=font(16))
    if storm:
        d.text((140, 348), frame_note, fill=TXT, font=font(16))
    d.text((400, 348), f"{WX['temp']}F  {WX['sky']}", fill=TXT, font=font(16))
    d.text((12, 376), "alerts waiting", fill=UP, font=font(16))
    d.text((12, 404), "SAT is the overhead picture. STORM adds radar and plays recent frames.", fill=MUTE, font=font(13))
    foot(d, "MAP")
    return im


def screen_maps():
    state = Image.open(MAPS / "jpg" / "ct.jpg").convert("RGB")
    town = Image.open(MAPS / "render" / "town.jpg").convert("RGB")
    usa = Image.open(MAPS / "jpg" / "usa.jpg").convert("RGB")
    radar = Image.open(MAPS / "render" / "state_radar.jpg").convert("RGB")
    state_storm = overlay_radar(state.resize((800, 280)), radar, CT, CT)
    town_storm = overlay_radar(town.resize((800, 280)), radar, CT, TOWN)
    save(draw_map_screen("Connecticut", "whole state", state_storm, CT, CT_TOWNS, True, 0, "Hartford", "current radar"), "01-state-storm")
    save(draw_map_screen("Hartford", "Connecticut", town_storm, TOWN, CT_TOWNS, True, 2, "Hartford", "current radar"), "02-town-storm")
    save(draw_map_screen("Connecticut", "whole state", state, CT, CT_TOWNS, False, 0, "Hartford", ""), "03-state-satellite")
    save(draw_map_screen("Hartford", "Connecticut", town, TOWN, CT_TOWNS, False, 2, "Home", ""), "12-town-map-name")
    save(draw_map_screen("United States", "all America", usa, USA, USA_TOWNS, False, 0, "Hartford", ""), "13-america-satellite")


def sun_arc(d, x, y, w, h, now):
    cx = x + w // 2
    base = y + h - 18
    rad = w // 2 - 12
    if rad > h - 30:
        rad = h - 30
    for deg in range(0, 181, 8):
        a = math.radians(180 - deg)
        d.ellipse((cx + int(math.cos(a) * rad) - 2, base - int(math.sin(a) * rad) - 2,
                   cx + int(math.cos(a) * rad) + 2, base - int(math.sin(a) * rad) + 2), fill=RIM)
    now_min = now.hour * 60 + now.minute
    rise, setm = WX["rise_min"], WX["set_min"]
    if rise <= now_min < setm:
        frac = (now_min - rise) / (setm - rise)
        a = math.radians(180 - frac * 180)
        d.ellipse((cx + int(math.cos(a) * rad) - 7, base - int(math.sin(a) * rad) - 7,
                   cx + int(math.cos(a) * rad) + 7, base - int(math.sin(a) * rad) + 7), fill=HOT)
    d.text((x + 4, base + 4), WX["rise"], fill=MUTE, font=font(14))
    d.text((x + w - 70, base + 4), WX["set"], fill=MUTE, font=font(14))


def moon(d, cx, cy, r, now):
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=(230, 230, 210))
    days = now.timestamp() / 86400.0 - 10962.0
    p = days / 29.530588
    p = p - math.floor(p)
    shift = int(math.cos(p * 2.0 * math.pi) * r)
    d.ellipse((cx + shift - r, cy - r, cx + shift + r, cy + r), fill=BG)


def screen_home():
    im, d = new()
    _, now = clock_text()
    d.text((16, 12), "Hartford", fill=HOT, font=font(28, True))
    clock(d)
    d.text((16, 48), "Connecticut", fill=MUTE, font=font(16))
    d.text((16, 84), str(WX["temp"]), fill=TXT, font=font(64, True))
    d.text((180, 110), WX["sky"], fill=TXT, font=font(18))
    d.text((16, 170), f"H {WX['hi']}   L {WX['lo']}   feels {WX['feels']}", fill=TXT, font=font(18))
    d.text((16, 200), f"wind {WX['wind']} mph  gust {WX['gust']}  hum {WX['humid']}%", fill=TXT, font=font(18))
    d.text((16, 230), f"UV {WX['uv']}   rain {WX['rain']}%   {WX['press']:.0f} hPa", fill=TXT, font=font(18))
    d.text((16, 260), f"sun {WX['rise']}  to  {WX['set']}", fill=TXT, font=font(18))
    moon(d, 700, 120, 28, now)
    sun_arc(d, 500, 248, 280, 150, now)
    for i, lab in enumerate(["HOURS", "WEEK", "ALERT"]):
        chip(d, 16 + i * 152, 300, 140, 40, lab)
    for i, lab in enumerate(["SUN", "MOON", "AIR"]):
        chip(d, 16 + i * 152, 352, 140, 40, lab)
    foot(d, "WX")
    save(im, "04-weather-home")


def screen_sun():
    im, d = new()
    _, now = clock_text()
    d.text((16, 12), "SUN", fill=HOT, font=font(28, True))
    clock(d)
    sun_arc(d, 60, 70, 680, 300, now)
    d.text((16, 400), "The mark follows the sun from rise to set at this place.", fill=TXT, font=font(14))
    foot(d, "SKY")
    save(im, "05-sun-tracking")


def screen_set():
    im, d = new()
    d.text((16, 12), "SETTINGS", fill=HOT, font=font(28, True))
    d.text((16, 60), "Main map", fill=TXT, font=font(16))
    chip(d, 16, 88, 200, 48, "WHOLE STATE", True)
    chip(d, 228, 88, 180, 48, "THIS TOWN")
    chip(d, 420, 88, 200, 48, "AMERICA")
    chip(d, 632, 88, 150, 48, "MAP NAME")
    d.text((16, 156), "Units and lamp", fill=TXT, font=font(16))
    chip(d, 16, 184, 140, 44, "FAHRENHEIT")
    chip(d, 168, 184, 120, 44, "DIM")
    chip(d, 300, 184, 120, 44, "MID")
    chip(d, 432, 184, 140, 44, "BRIGHT", True)
    chip(d, 16, 248, 200, 44, "TIDES ON", True)
    chip(d, 232, 248, 200, 44, "CHANGE STATE")
    chip(d, 448, 248, 200, 44, "CHANGE TOWN")
    d.text((16, 316), "Hartford", fill=MUTE, font=font(16))
    d.text((16, 344), "Connecticut", fill=MUTE, font=font(16))
    d.text((16, 380), "Zoom stays with the view you chose. State zoom and town zoom are separate.", fill=MUTE, font=font(13))
    foot(d, "SET")
    save(im, "06-settings")


def screen_keys():
    im, d = new()
    d.text((12, 8), "MAP NAME", fill=HOT, font=font(18, True))
    d.text((168, 8), "Home", fill=TXT, font=font(18))
    d.text((12, 32), "Connecticut", fill=MUTE, font=font(14))
    rows = ["1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"]
    for r, row in enumerate(rows):
        kw, gap = 72, 4
        span = len(row) * kw + (len(row) - 1) * gap
        x = (W - span) // 2
        y = 248 + r * 40
        for ch in row:
            d.rounded_rectangle((x, y, x + kw, y + 36), 6, fill=CARD, outline=RIM)
            bb = d.textbbox((0, 0), ch, font=font(16, True))
            d.text((x + (kw - (bb[2] - bb[0])) / 2, y + 8), ch, fill=TXT, font=font(16, True))
            x += kw + gap
    chip(d, 8, 408, 100, 40, "ABC")
    chip(d, 116, 408, 100, 40, "!#")
    chip(d, 224, 408, 280, 40, "SPACE")
    chip(d, 512, 408, 120, 40, "DEL")
    chip(d, 640, 408, 152, 40, "FIND", True)
    save(im, "07-keyboard")


def screen_quake():
    im, d = new()
    d.text((16, 12), "EARTHQUAKES", fill=HOT, font=font(26, True))
    chip(d, 360, 10, 140, 36, "MAP")
    chip(d, 520, 10, 120, 36, "USA", True)
    chip(d, 652, 10, 130, 36, "WORLD")
    data = json.loads((MAPS / "render" / "quakes.json").read_text())
    for i, feat in enumerate(data["features"][:6]):
        prop = feat["properties"]
        mag = prop["mag"]
        line = f"M{mag:.1f}  {prop['place']}"
        d.text((16, 70 + i * 44), line[:62], fill=TXT, font=font(16))
    foot(d, "MORE")
    save(im, "08-quakes")


def screen_qmap():
    im, d = new()
    d.text((16, 12), "USA QUAKES", fill=HOT, font=font(26, True))
    usa = Image.open(MAPS / "jpg" / "usa.jpg").convert("RGB").resize((720, 340), Image.Resampling.LANCZOS)
    im.paste(usa, (40, 60))
    d.rectangle((40, 60, 760, 400), outline=RIM)
    data = json.loads((MAPS / "render" / "quakes.json").read_text())
    for feat in data["features"]:
        lon, lat = feat["geometry"]["coordinates"][:2]
        if not (USA["west"] <= lon <= USA["east"] and USA["south"] <= lat <= USA["north"]):
            continue
        x = 40 + int((lon + 125.0) / 60.0 * 720)
        y = 60 + int((50.0 - lat) / 26.0 * 340)
        mag = feat["properties"]["mag"] or 0
        r = 6 if mag >= 5 else 4
        d.ellipse((x - r, y - r, x + r, y + r), fill=AMB if mag >= 5 else HOT)
    px = 40 + int((HART[1] + 125.0) / 60.0 * 720)
    py = 60 + int((50.0 - HART[0]) / 26.0 * 340)
    d.ellipse((px - 4, py - 4, px + 4, py + 4), fill=PINK)
    foot(d, "MORE")
    save(im, "14-quake-map")


def screen_iss():
    im, d = new()
    d.text((16, 12), "ISS", fill=HOT, font=font(28, True))
    x0, y0, w, h = 40, 60, 720, 300
    d.rectangle((x0, y0, x0 + w, y0 + h), fill=SEA, outline=RIM)
    iss = json.loads((MAPS / "render" / "iss.json").read_text())
    lat, lon, alt = iss["latitude"], iss["longitude"], iss["altitude"]
    x = x0 + int((lon + 180.0) / 360.0 * w)
    y = y0 + int((90.0 - lat) / 180.0 * h)
    d.rectangle((x - 16, y - 4, x - 4, y + 4), fill=HOT)
    d.rectangle((x + 4, y - 4, x + 16, y + 4), fill=HOT)
    d.rectangle((x - 4, y - 8, x + 4, y + 8), fill=TXT)
    d.text((16, 380), f"{lat:.1f}  {lon:.1f}   {alt:.0f} km", fill=TXT, font=font(16))
    foot(d, "SKY")
    save(im, "09-iss")


def screen_rain():
    im, d = new()
    d.text((16, 12), "RAIN NEXT 12 HOURS", fill=HOT, font=font(26, True))
    vals = json.loads((MAPS / "render" / "rain.json").read_text())["hourly"]["precipitation_probability"][:12]
    for i, v in enumerate(vals):
        x = 30 + i * 62
        h = int(v) * 2
        d.rectangle((x, 360 - h, x + 40, 360), fill=AMB if v >= 50 else UP)
        d.text((x, 370), str(v), fill=TXT, font=font(14))
    foot(d, "RAIN")
    save(im, "10-rain")


def load_stars():
    text = (ROOT / "sketch" / "ct_weather" / "stars.h").read_text()
    names = re.findall(r'\{\"([^\"]+)\",\s*-?\d+\}', text.split("STAR_NAME")[1].split("STARS")[0])
    stars = []
    block = text.split("STARS[]")[1].split("STAR_LINE")[0]
    for ra, dec, mag, name in re.findall(r"\{(-?\d+),(-?\d+),(-?\d+),(-?\d+)\}", block):
        stars.append((int(ra), int(dec), int(mag), int(name)))
    return names, stars


def star_alt_az(ra_h, dec_d, now):
    lat = math.radians(HART[0])
    lon = HART[1]
    d = now.timestamp() / 86400.0 - 10957.5
    gmst = 18.697374558 + 24.06570982441908 * d
    gmst = gmst - 24.0 * math.floor(gmst / 24.0)
    lst = gmst + lon / 15.0
    ha = math.radians((lst - ra_h) * 15.0)
    dec = math.radians(dec_d)
    s = math.sin(lat) * math.sin(dec) + math.cos(lat) * math.cos(dec) * math.cos(ha)
    s = max(-1, min(1, s))
    alt = math.degrees(math.asin(s))
    az = math.atan2(-math.sin(ha) * math.cos(dec), math.sin(dec) * math.cos(lat) - math.cos(dec) * math.sin(lat) * math.cos(ha))
    return alt, az


def screen_night():
    im, d = new()
    _, now = clock_text()
    d.text((16, 12), "NIGHT SKY", fill=HOT, font=font(26, True))
    clock(d)
    cx, cy, radius = 280, 250, 160
    d.ellipse((cx - radius, cy - radius, cx + radius, cy + radius), outline=RIM)
    names, stars = load_stars()
    shown = 0
    for ra, dec, mag, name in stars:
        if mag > 40:
            continue
        alt, az = star_alt_az(ra / 100.0, dec / 10.0, now)
        if alt < 5:
            continue
        rr = (90.0 - alt) / 90.0 * (radius - 8)
        px = cx + int(math.sin(az) * rr)
        py = cy - int(math.cos(az) * rr)
        rad = 2 if mag <= 15 else 1
        d.ellipse((px - rad, py - rad, px + rad, py + rad), fill=(236, 230, 210))
        if 0 <= name < len(names) and mag <= 15 and shown < 8:
            d.text((px + 4, py - 8), names[name], fill=TXT, font=font(11))
            shown += 1
    moon(d, 700, 360, 24, now)
    foot(d, "SKY")
    save(im, "11-night-sky")


def screen_planes():
    im, d = new()
    d.text((16, 12), "PLANES", fill=HOT, font=font(28, True))
    data = json.loads((MAPS / "render" / "planes.json").read_text())
    rows = []
    for ac in data.get("ac") or []:
        lat, lon = ac.get("lat"), ac.get("lon")
        if lat is None or lon is None:
            continue
        # same mile formula is not required for the label; use the sketch fields
        call = (ac.get("flight") or ac.get("hex") or "").strip()
        alt = ac.get("alt_baro")
        gs = ac.get("gs")
        if not call or alt in (None, "ground"):
            continue
        dist = miles(HART[0], HART[1], lat, lon)
        rows.append((dist, f"{call}  {int(alt)} ft  {int(float(gs) + 0.5)} kt  {dist:.0f} mi"))
    rows.sort()
    for i, (_, line) in enumerate(rows[:8]):
        d.text((16, 64 + i * 40), line, fill=TXT, font=font(16))
    if not rows:
        d.text((300, 200), "quiet sky", fill=MUTE, font=font(18))
    foot(d, "MORE")
    save(im, "15-planes")


def miles(lat1, lon1, lat2, lon2):
    p1, p2 = math.radians(lat1), math.radians(lat2)
    dp = math.radians(lat2 - lat1)
    dl = math.radians(lon2 - lon1)
    a = math.sin(dp / 2) ** 2 + math.cos(p1) * math.cos(p2) * math.sin(dl / 2) ** 2
    return 3958.8 * 2 * math.atan2(math.sqrt(a), math.sqrt(1 - a))


def main():
    screen_maps()
    screen_home()
    screen_sun()
    screen_set()
    screen_keys()
    screen_quake()
    screen_qmap()
    screen_iss()
    screen_rain()
    screen_night()
    screen_planes()
    print("wrote", len(list(OUT.glob("*.png"))), "pngs")


if __name__ == "__main__":
    main()
