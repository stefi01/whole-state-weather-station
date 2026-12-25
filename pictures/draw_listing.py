#!/usr/bin/env python3
"""Draw listing pictures of the current screens. These are drawings, not photos."""

import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parent
MAPS = Path(r"C:\tmp\wxmaps")
W, H = 800, 480
BG = (6, 10, 18)
CARD = (14, 24, 40)
RIM = (40, 78, 110)
HOT = (255, 196, 48)
TXT = (230, 236, 242)
MUTE = (140, 160, 180)
UP = (80, 210, 140)
DN = (240, 80, 80)
AMB = (255, 160, 60)
PINK = (255, 70, 180)
FONT = r"C:\Windows\Fonts\arial.ttf"
FONTB = r"C:\Windows\Fonts\arialbd.ttf"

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


def font(size, bold=False):
    return ImageFont.truetype(FONTB if bold else FONT, size)


def new():
    im = Image.new("RGB", (W, H), BG)
    return im, ImageDraw.Draw(im)


def chip(d, x, y, w, h, lab, on=False):
    d.rounded_rectangle((x, y, x + w, y + h), 8, fill=HOT if on else CARD, outline=RIM)
    f = font(16, True)
    bb = d.textbbox((0, 0), lab, font=f)
    d.text((x + (w - (bb[2] - bb[0])) / 2, y + (h - (bb[3] - bb[1])) / 2 - 1), lab,
           fill=BG if on else TXT, font=f)


def foot(d, active):
    for i, lab in enumerate(["MAP", "WX", "RAIN", "SKY", "SET", "MORE"]):
        chip(d, 8 + i * 132, 436, 124, 36, lab, lab == active)


def clock(d, text="7:06"):
    d.text((700, 12), text, fill=HOT, font=font(18, True))


def save(im, name):
    im.save(ROOT / f"{name}.png")
    im.resize((480, 272), Image.Resampling.LANCZOS).save(ROOT / f"{name}-480x272.png")


def map_xy(box, lon, lat):
    x = int((lon - box["west"]) / (box["east"] - box["west"]) * 800)
    y = 48 + int((box["north"] - lat) / (box["north"] - box["south"]) * 384)
    return x, y


def radar_keep(rgb):
    r, g, b = rgb[:3]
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


def overlay(base, radar, src, dst):
    out = base.resize((800, 384)).convert("RGB")
    rad = radar.convert("RGB").resize((800, 384))
    px, rp = out.load(), rad.load()
    for y in range(384):
        lat = dst["north"] - (y + 0.5) / 384 * (dst["north"] - dst["south"])
        if lat < src["south"] or lat > src["north"]:
            continue
        sy = int((src["north"] - lat) / (src["north"] - src["south"]) * 384)
        sy = max(0, min(383, sy))
        for x in range(800):
            lon = dst["west"] + (x + 0.5) / 800 * (dst["east"] - dst["west"])
            if lon < src["west"] or lon > src["east"]:
                continue
            sx = int((lon - src["west"]) / (src["east"] - src["west"]) * 800)
            sx = max(0, min(799, sx))
            if radar_keep(rp[sx, sy]):
                px[x, y] = rp[sx, sy]
    return out


def draw_map(title, sub, image, box, storm, zoom, name):
    im, d = new()
    chip(d, 8, 8, 120, 32, "BACK")
    clock(d)
    chip(d, 140, 8, 80, 32, "SAT", not storm)
    chip(d, 228, 8, 96, 32, "STORM", storm)
    chip(d, 332, 8, 44, 32, "-")
    chip(d, 384, 8, 44, 32, "+")
    chip(d, 436, 8, 88, 32, "PAUSE", True)
    im.paste(image.resize((800, 384)), (0, 48))
    d = ImageDraw.Draw(im)
    if storm:
        chip(d, 536, 56, 76, 32, "LIVE")
        chip(d, 618, 56, 80, 32, "SLOW", True)
        chip(d, 704, 56, 80, 32, "FAST")
    for town, lat, lon in CT_TOWNS:
        if not (box["west"] <= lon <= box["east"] and box["south"] <= lat <= box["north"]):
            continue
        x, y = map_xy(box, lon, lat)
        d.ellipse((x - 3, y - 3, x + 3, y + 3), fill=HOT)
        d.text((x + 6, y - 8), town, fill=TXT, font=font(12))
    px, py = map_xy(box, HART[1], HART[0])
    d.ellipse((px - 4, py - 4, px + 4, py + 4), fill=PINK)
    d.text((px + 8, py - 14), name, fill=TXT, font=font(16, True))
    d.rectangle((8, 52, 150, 74), fill=(8, 16, 28))
    d.text((12, 54), f"zoom {zoom}", fill=TXT, font=font(16))
    d.rectangle((8, 400, 420, 428), fill=(8, 16, 28))
    d.text((12, 404), title + "  " + sub, fill=TXT, font=font(16))
    foot(d, "MAP")
    return im


def dial(d, x, y, w, h, label, big, sub, accent):
    d.rounded_rectangle((x, y, x + w, y + h), 8, fill=CARD)
    d.text((x + 8, y + 6), label, fill=accent, font=font(16, True))
    bb = d.textbbox((0, 0), big, font=font(36, True))
    d.text((x + (w - (bb[2] - bb[0])) / 2, y + 52), big, fill=TXT, font=font(36, True))
    if sub:
        d.text((x + 12, y + 118), sub, fill=MUTE, font=font(14))


def screen_home():
    im, d = new()
    d.text((12, 10), "Hartford", fill=HOT, font=font(18, True))
    d.text((12, 30), "Connecticut", fill=MUTE, font=font(14))
    clock(d)
    d.text((220, 14), "clear", fill=UP, font=font(16))
    dial(d, 8, 52, 192, 150, "WIND mph", "5", "gust 8 mph", AMB)
    dial(d, 206, 52, 192, 150, "DIRECTION", "SW", "225 deg", UP)
    dial(d, 404, 52, 192, 150, "TEMP F", "39", "", DN)
    d.text((416, 176), "hi 42", fill=DN, font=font(16))
    d.text((500, 176), "lo 30", fill=TXT, font=font(16))
    dial(d, 602, 52, 190, 150, "HUMIDITY", "50%", "feels 36", (170, 90, 255))
    labels = [("DEW", "32"), ("UV", "1"), ("AIR", "28"), ("PRESSURE", "29.97"), ("RAIN", "0.00"), ("TODAY", "42/30")]
    for i, (lab, val) in enumerate(labels):
        x = 8 + i * 132
        d.rounded_rectangle((x, 210, x + 126, 262), 6, fill=CARD)
        d.text((x + 8, 214), lab, fill=MUTE, font=font(14))
        d.text((x + 8, 234), val, fill=TXT, font=font(16, True))
    d.rounded_rectangle((8, 270, 258, 428), 8, fill=CARD)
    d.rounded_rectangle((266, 270, 534, 428), 8, fill=CARD)
    d.rounded_rectangle((542, 270, 792, 428), 8, fill=CARD)
    d.text((16, 278), "TODAY", fill=HOT, font=font(16, True))
    d.text((274, 278), "FORECAST", fill=HOT, font=font(16, True))
    d.text((550, 278), "SKY", fill=HOT, font=font(16, True))
    d.text((16, 306), "clear", fill=TXT, font=font(16))
    d.text((16, 334), "high 42", fill=DN, font=font(16))
    d.text((16, 360), "low 30", fill=TXT, font=font(16))
    d.text((16, 386), "rain 0%", fill=TXT, font=font(16))
    for i, day in enumerate(["Thu", "Fri", "Sat", "Sun"]):
        cx = 306 + i * 64
        d.text((cx - 16, 302), day, fill=MUTE, font=font(14))
        d.text((cx - 10, 362), str(42 - i), fill=DN, font=font(14))
        d.text((cx - 10, 386), str(30 - i), fill=TXT, font=font(14))
    d.text((550, 308), "rise 7:16a", fill=TXT, font=font(16))
    d.text((550, 334), "set 4:24p", fill=TXT, font=font(16))
    d.text((550, 360), "next hr 0%", fill=TXT, font=font(16))
    d.ellipse((718, 350, 762, 394), fill=(230, 230, 210))
    foot(d, "WX")
    save(im, "04-weather-home")


def screen_set():
    im, d = new()
    d.text((16, 12), "SETTINGS", fill=HOT, font=font(28, True))
    d.text((16, 60), "Main map", fill=TXT, font=font(16))
    chip(d, 16, 88, 200, 48, "STATE", True)
    chip(d, 228, 88, 180, 48, "THIS TOWN")
    chip(d, 420, 88, 200, 48, "AMERICA")
    chip(d, 632, 88, 150, 48, "MAP NAME")
    d.text((16, 156), "Units and lamp", fill=TXT, font=font(16))
    chip(d, 16, 184, 66, 44, "F", True)
    chip(d, 90, 184, 66, 44, "C")
    chip(d, 168, 184, 120, 44, "DIM")
    chip(d, 300, 184, 120, 44, "MID")
    chip(d, 432, 184, 140, 44, "BRIGHT", True)
    chip(d, 16, 248, 200, 44, "TIDES ON", True)
    chip(d, 232, 248, 200, 44, "CHANGE STATE")
    chip(d, 448, 248, 200, 44, "CHANGE TOWN")
    d.text((16, 316), "Hartford", fill=MUTE, font=font(16))
    d.text((16, 344), "Connecticut", fill=MUTE, font=font(16))
    d.text((16, 380), "Zoom stays with the view you chose.", fill=MUTE, font=font(14))
    chip(d, 448, 316, 200, 44, "UPDATE")
    chip(d, 16, 396, 240, 36, "FACTORY RESET")
    foot(d, "SET")
    save(im, "06-settings")


def keys(d, save_lab):
    rows = ["1234567890", "qwertyuiop", "asdfghjkl", "zxcvbnm"]
    for r, row in enumerate(rows):
        kw, gap = 72, 4
        span = len(row) * kw + (len(row) - 1) * gap
        x = (W - span) // 2
        y = 232 + r * 40
        for ch in row:
            d.rounded_rectangle((x, y, x + kw, y + 36), 6, fill=CARD, outline=RIM)
            d.text((x + 28, y + 8), ch, fill=TXT, font=font(16, True))
            x += kw + gap
    chip(d, 8, 394, 100, 38, "ABC")
    chip(d, 116, 394, 100, 38, "!#")
    chip(d, 224, 394, 280, 38, "SPACE")
    chip(d, 512, 394, 120, 38, "DEL")
    chip(d, 640, 394, 152, 38, save_lab, True)


def screen_wifi():
    im, d = new()
    chip(d, 8, 8, 120, 32, "BACK")
    chip(d, 656, 4, 132, 32, "CLEAR")
    d.text((140, 12), "PASSWORD", fill=HOT, font=font(18, True))
    d.text((140, 40), "type password", fill=MUTE, font=font(14))
    chip(d, 12, 64, 160, 36, "NAME")
    chip(d, 184, 64, 160, 36, "PASS", True)
    chip(d, 356, 64, 160, 36, "SCAN")
    keys(d, "SAVE")
    foot(d, "MORE")
    save(im, "16-wifi-password")


def screen_wifi_list():
    im, d = new()
    chip(d, 8, 8, 120, 32, "BACK")
    chip(d, 656, 4, 132, 32, "CLEAR")
    d.text((140, 12), "WIFI NAME", fill=HOT, font=font(18, True))
    d.text((140, 40), "tap a network", fill=MUTE, font=font(14))
    chip(d, 12, 64, 160, 36, "NAME", True)
    chip(d, 184, 64, 160, 36, "PASS")
    chip(d, 356, 64, 160, 36, "SCAN")
    for i, name in enumerate(["Home WiFi", "Kitchen", "Office 2.4"]):
        y = 112 + i * 40
        d.rounded_rectangle((12, y, 788, y + 36), 6, fill=CARD, outline=RIM)
        d.text((24, y + 8), name, fill=TXT, font=font(16))
    foot(d, "MORE")
    save(im, "17-wifi-scan")


def screen_more():
    im, d = new()
    chip(d, 8, 8, 120, 32, "BACK")
    d.text((140, 12), "MORE", fill=HOT, font=font(28, True))
    chip(d, 40, 80, 340, 70, "PLACE")
    chip(d, 420, 80, 340, 70, "WIFI")
    chip(d, 40, 170, 340, 70, "STATE")
    chip(d, 420, 170, 340, 70, "TIDES")
    chip(d, 40, 260, 340, 70, "LIGHTNING")
    chip(d, 420, 260, 340, 70, "HOURS")
    chip(d, 40, 350, 340, 70, "WEEK")
    chip(d, 420, 350, 160, 70, "ALERTS")
    chip(d, 600, 350, 160, 70, "PLANES")
    foot(d, "MORE")
    save(im, "18-more")


def screen_sky():
    im, d = new()
    d.text((16, 12), "SKY", fill=HOT, font=font(28, True))
    chip(d, 40, 70, 340, 70, "CLOCK")
    chip(d, 420, 70, 340, 70, "SUN")
    chip(d, 40, 154, 340, 70, "LAUNCHES")
    chip(d, 420, 154, 340, 70, "MOON")
    chip(d, 40, 238, 340, 70, "ISS")
    chip(d, 420, 238, 340, 70, "QUAKES")
    chip(d, 40, 322, 230, 70, "NIGHT SKY")
    chip(d, 280, 322, 230, 70, "ROCKS")
    chip(d, 520, 322, 240, 70, "SATELLITES")
    foot(d, "SKY")
    save(im, "19-sky")


def screen_sun():
    im, d = new()
    chip(d, 8, 8, 120, 32, "BACK")
    d.text((140, 12), "SUN", fill=HOT, font=font(28, True))
    clock(d, "2:10")
    cx, base, rad = 400, 352, 270
    for deg in range(0, 181, 8):
        a = math.radians(180 - deg)
        x = cx + int(math.cos(a) * rad)
        y = base - int(math.sin(a) * rad)
        d.ellipse((x - 3, y - 3, x + 3, y + 3), fill=HOT)
    frac = (14 * 60 + 10 - (7 * 60 + 16)) / ((16 * 60 + 24) - (7 * 60 + 16))
    a = math.radians(180 - frac * 180)
    x = cx + int(math.cos(a) * rad)
    y = base - int(math.sin(a) * rad)
    d.ellipse((x - 9, y - 9, x + 9, y + 9), fill=HOT)
    d.text((64, 356), "7:16a", fill=MUTE, font=font(16))
    d.text((680, 356), "4:24p", fill=MUTE, font=font(16))
    d.text((16, 390), "The mark follows the sun from rise to set at this place.", fill=TXT, font=font(16))
    foot(d, "SKY")
    save(im, "05-sun-tracking")


def screen_moon():
    im, d = new()
    chip(d, 8, 8, 120, 32, "BACK")
    d.text((140, 12), "MOON", fill=HOT, font=font(28, True))
    d.ellipse((330, 130, 470, 270), fill=(230, 230, 210))
    d.ellipse((360, 130, 500, 270), fill=BG)
    d.text((330, 300), "waxing crescent", fill=TXT, font=font(18))
    foot(d, "SKY")
    save(im, "20-moon")


def screen_clock():
    im, d = new()
    chip(d, 8, 8, 120, 32, "BACK")
    d.text((300, 140), "7:06", fill=TXT, font=font(72, True))
    d.text((310, 240), "12/24/2026", fill=TXT, font=font(28))
    d.text((40, 340), "SUN UP 7:16a", fill=AMB, font=font(24))
    d.text((430, 340), "SUN DOWN 4:24p", fill=AMB, font=font(24))
    foot(d, "SKY")
    save(im, "21-clock")


def screen_hours():
    im, d = new()
    chip(d, 8, 8, 120, 32, "BACK")
    d.text((140, 12), "NEXT 24 HOURS", fill=HOT, font=font(28, True))
    clock(d)
    temps = [32, 31, 30, 30, 31, 33, 36, 38, 40, 41, 42, 42, 41, 40, 38, 36, 35, 34, 33, 33, 32, 32, 31, 31]
    lo, hi = min(temps), max(temps)
    for i, t in enumerate(temps):
        h = 20 + (t - lo) * 180 / (hi - lo)
        x = 24 + i * 32
        d.rectangle((x, 360 - h, x + 22, 360), fill=HOT)
    d.text((16, 380), f"low {lo}  high {hi}", fill=TXT, font=font(16))
    foot(d, "WX")
    save(im, "22-hours")


def main():
    state = Image.open(MAPS / "jpg" / "ct.jpg").convert("RGB")
    town = Image.open(MAPS / "render" / "town.jpg").convert("RGB")
    usa = Image.open(MAPS / "jpg" / "usa.jpg").convert("RGB")
    save(draw_map("Connecticut", "whole state", state, CT, True, 0, "Hartford"), "01-state-storm")
    save(draw_map("Hartford", "Connecticut", town, TOWN, True, 2, "Hartford"), "02-town-storm")
    save(draw_map("Connecticut", "whole state", state, CT, False, 0, "Hartford"), "03-state-satellite")
    save(draw_map("Hartford", "Connecticut", town, TOWN, False, 2, "Home"), "12-town-map-name")
    save(draw_map("United States", "all America", usa, USA, False, 0, "Hartford"), "13-america-satellite")
    screen_home()
    screen_sun()
    screen_set()
    screen_wifi()
    screen_wifi_list()
    screen_more()
    screen_sky()
    screen_moon()
    screen_clock()
    screen_hours()
    print("pictures written")


if __name__ == "__main__":
    main()
