#!/usr/bin/env python3
"""Build the Statewide Weather Station manual."""

from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
PIC = ROOT / "pictures"
OUT = Path(__file__).resolve().parent / "Statewide-Weather-Station-Manual.pdf"
TMP = Path(__file__).resolve().parent / "Statewide-Weather-Station-Manual-new.pdf"
FONT = r"C:\Windows\Fonts\arial.ttf"
FONTB = r"C:\Windows\Fonts\arialbd.ttf"
PAGE = (1275, 1650)


def font(size, bold=False):
    return ImageFont.truetype(FONTB if bold else FONT, size)


def wrap(draw, text, fnt, width):
    words = text.split()
    lines, cur = [], ""
    for word in words:
        trial = word if not cur else cur + " " + word
        if draw.textbbox((0, 0), trial, font=fnt)[2] <= width:
            cur = trial
        else:
            if cur:
                lines.append(cur)
            cur = word
    if cur:
        lines.append(cur)
    return lines


def page(title, paragraphs, picture=None):
    im = Image.new("RGB", PAGE, (255, 255, 255))
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, PAGE[0], 90), fill=(12, 28, 48))
    d.text((48, 28), title, fill=(255, 210, 70), font=font(32, True))
    y = 120
    body = font(24)
    for para in paragraphs:
        for line in wrap(d, para, body, PAGE[0] - 96):
            d.text((48, y), line, fill=(20, 24, 30), font=body)
            y += 34
        y += 14
    if picture and (PIC / picture).exists():
        pic = Image.open(PIC / picture).convert("RGB")
        pic.thumbnail((1100, 620))
        im.paste(pic, ((PAGE[0] - pic.width) // 2, min(y + 8, PAGE[1] - pic.height - 70)))
    d.text((48, PAGE[1] - 48), "Statewide Weather Station", fill=(90, 90, 90), font=font(16))
    return im


def main():
    pages = [
        page("Statewide Weather Station", [
            "This is a 4.3 inch touch screen for local weather, the state map, and a few sky pages.",
            "It starts on Hartford, Connecticut. You can choose any US state and a city in that state.",
            "Plug it in with USB-C. It needs 2.4 GHz Wi-Fi. There is no account to create.",
            "The pictures in this manual are drawings of the screens.",
        ], "01-state-storm.png"),
        page("Join Wi-Fi", [
            "Plug in the station. If it does not know a network yet, the Wi-Fi page opens.",
            "Tap SCAN. Wait for the list.",
            "Tap your network.",
            "Tap PASS. Type the password. DEL removes the last letter. ABC changes capital letters. !# opens numbers and symbols. SPACE adds a space.",
            "Tap SAVE. The station restarts and joins that network.",
            "To change networks later, tap MORE, then WIFI, and do the same steps again.",
        ], "16-wifi-password.png"),
        page("Pick a place", [
            "Tap MORE, then PLACE. Type a city or ZIP code, then tap FIND. Tap the match.",
            "Tap MORE, then STATE, to pick a state from the list. Then set a city in that state so the weather and clock follow that city.",
            "The clock, sunrise, sunset, alerts, and weather use the city you saved.",
        ], "18-more.png"),
        page("Map", [
            "MAP is the picture the station opens after setup.",
            "SAT shows the overhead picture. STORM adds radar. LIVE holds the newest radar. SLOW and FAST play the recent frames. PAUSE stops on one frame. PLAY starts them again.",
            "Plus zooms in. Minus zooms out. State zoom and town zoom are kept separately.",
            "Tap SET to show the whole state, this town, or America. MAP NAME lets you type your own name for the saved place.",
        ], "03-state-satellite.png"),
        page("Weather", [
            "WX shows the city, wind, direction, temperature, humidity, dew, UV, air, pressure, and rain.",
            "Tap TODAY for the next hours. Tap FORECAST for the next days. Tap SKY for sunrise, sunset, and the moon.",
            "The sun page shows the path of the sun from rise to set. Those times change from day to day.",
            "SKY also opens the clock, launches, moon, space station, quakes, night sky, rocks, and satellites.",
        ], "04-weather-home.png"),
        page("Settings", [
            "SET chooses the map view, Fahrenheit or Celsius, and the lamp: dim, mid, or bright.",
            "TIDES ON or TIDES OFF controls the tide page. CHANGE STATE and CHANGE TOWN open those lists.",
            "FACTORY RESET clears the saved Wi-Fi and place, then starts again.",
        ], "06-settings.png"),
        page("If something looks wrong", [
            "If the screen goes black, or the picture breaks up, try a different USB-C cable. Then plug the station in again.",
            "If the picture shifts, or the left and right sides do not line up, press the reset button on the back. You can also unplug it and plug it back in.",
            "If Wi-Fi will not join, check that the network is 2.4 GHz, scan again, and type the password carefully. Then tap SAVE.",
            "If the weather still says waiting, leave the station on and give it a minute. Check that Wi-Fi joined.",
            "If a tap misses, tap the middle of the button. A stylus helps on this screen.",
            "If the city is wrong, open MORE, then PLACE or STATE, and save the right one.",
        ], "17-wifi-scan.png"),
    ]
    pages[0].save(TMP, save_all=True, append_images=pages[1:], resolution=120)
    try:
        TMP.replace(OUT)
        print(OUT)
    except OSError:
        print(TMP)


if __name__ == "__main__":
    main()
