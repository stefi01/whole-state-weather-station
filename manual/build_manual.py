#!/usr/bin/env python3
"""Build the Statewide Weather Station manual."""

from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
PIC = ROOT / "pictures"
HERE = Path(__file__).resolve().parent
OUT = HERE / "Statewide-Weather-Station-Manual.pdf"
TMP = HERE / "Statewide-Weather-Station-Manual-new.pdf"
PREVIEW = HERE / "preview"
FONT = r"C:\Windows\Fonts\arial.ttf"
FONTB = r"C:\Windows\Fonts\arialbd.ttf"
PAGE = (1275, 1650)
LINE = 32
BOTTOM = 1568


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
    return lines or [""]


class Book:
    def __init__(self):
        self.pages = []
        self.title = ""
        self.base = ""
        self.im = None
        self.d = None
        self.y = 120
        self.body = font(22)

    def start(self, title):
        self.title = title
        self.im = Image.new("RGB", PAGE, (255, 255, 255))
        self.d = ImageDraw.Draw(self.im)
        self.d.rectangle((0, 0, PAGE[0], 90), fill=(12, 28, 48))
        self.d.text((48, 28), title, fill=(255, 210, 70), font=font(30, True))
        self.y = 118

    def finish(self):
        if self.im is None:
            return
        self.d.text((48, PAGE[1] - 48), "Statewide Weather Station", fill=(90, 90, 90), font=font(16))
        n = len(self.pages) + 1
        label = str(n)
        box = self.d.textbbox((0, 0), label, font=font(16))
        self.d.text((PAGE[0] - 48 - (box[2] - box[0]), PAGE[1] - 48), label, fill=(90, 90, 90), font=font(16))
        self.pages.append(self.im)
        self.im = None

    def need(self, height):
        if self.y + height <= BOTTOM:
            return
        self.finish()
        cont = self.base if self.base.endswith("continued") else self.base + " continued"
        self.start(cont)

    def section(self, title, paragraphs, picture=None):
        self.finish()
        self.base = title
        self.start(title)
        for para in paragraphs:
            lines = wrap(self.d, para, self.body, PAGE[0] - 96)
            self.need(len(lines) * LINE + 16)
            for line in lines:
                self.d.text((48, self.y), line, fill=(20, 24, 30), font=self.body)
                self.y += LINE
            self.y += 14
        if picture and (PIC / picture).exists():
            pic = Image.open(PIC / picture).convert("RGB")
            pic.thumbnail((1100, 520))
            self.need(pic.height + 12)
            self.im.paste(pic, ((PAGE[0] - pic.width) // 2, self.y))
            self.y += pic.height + 12


def main():
    book = Book()
    book.section("Statewide Weather Station", [
        "This is a 4.3 inch touch screen for weather, maps, alerts, and sky pages.",
        "It starts on Hartford, Connecticut. You can choose any US state and a city in that state. The clock, weather, sunrise, sunset, and alerts follow the city you save.",
        "Plug it in with a USB-C cable. It needs a 2.4 GHz Wi-Fi network. There is no account to create.",
        "The pictures in this manual are drawings of the screens. A drawing can leave out a small label. The words in this manual follow the buttons on the station.",
        "Tap the middle of a button. A stylus helps on this screen.",
    ])
    book.section("What to do first", [
        "If the station does not know a Wi-Fi network yet, the Wi-Fi page opens. Join Wi-Fi with the steps on the next pages.",
        "If a network is already saved, the station shows linking, then opens the weather screen.",
        "Give it a minute after Wi-Fi joins. Weather, the map, and the other pages fill in as they arrive. Until then a page can say waiting.",
        "The time in the top right corner uses the saved city. Tap that time to open the clock page.",
    ], "04-weather-home.png")
    book.section("Buttons along the bottom", [
        "Six buttons stay at the bottom of most pages.",
        "MAP opens the map.",
        "WX opens the weather screen.",
        "RAIN opens the rain chance for the next 12 hours.",
        "SKY opens the sky menu: clock, sun, launches, moon, space station, quakes, night sky, rocks, and satellites.",
        "SET opens settings.",
        "MORE opens place, Wi-Fi, state, tides, lightning, hours, week, alerts, and planes.",
        "BACK, on pages that have it, returns to the page you came from.",
    ])
    book.section("Join Wi-Fi", [
        "Plug in the station. If it does not know a network yet, the Wi-Fi page opens.",
        "Tap SCAN. Wait for the list. The page says scanning, then tap a network.",
        "If the list is longer than the screen, tap UP or DOWN.",
        "Tap your network. The station saves that name and asks for the password.",
        "Tap PASS if the password keys are not already showing. Type the password.",
        "DEL removes the last letter. The letter keys start as small letters. ABC changes them to capitals. After that the button says abc, and the next tap returns to small letters. !# opens numbers and symbols. On that keyboard the same button says ABC and returns to letters. SPACE adds a space.",
        "CLEAR empties the line you are typing.",
        "Tap SAVE. The station restarts and joins that network.",
        "If the password page is not needed, you can still type the network name yourself. Tap NAME, type the name, tap PASS, type the password, then tap SAVE.",
        "SAVE needs a network name. If the name is empty, the page says type a network name.",
        "To change networks later, tap MORE, then WIFI, and do the same steps again.",
        "The network must be 2.4 GHz. If the join fails, the page says join failed. Scan again and type the password carefully.",
    ], "16-wifi-password.png")
    book.section("Wi-Fi list", [
        "After SCAN, the page lists the networks it found. Tap the name you want.",
        "If no network is found, the page says no network found. Move the station closer to the router if you can, then tap SCAN again.",
    ], "17-wifi-scan.png")
    book.section("Choose a place", [
        "Tap MORE, then PLACE. The current city is already in the line. CLEAR empties it.",
        "Type a city name. While you type, the station can show cities it already knows in the saved state. Tap a city in that list to save it.",
        "If the city is not in that short list, tap FIND. Wait for the matches, then tap the match you want.",
        "You can type a ZIP code, or a city and a comma, then FIND.",
        "After you tap a match, the station saves that city and opens the map. Weather, clock, sunrise, sunset, and alerts then use that city.",
        "Tap MORE, then STATE, or tap SET, then CHANGE STATE. UP and DOWN move through the state list. Tap a state. The station saves that state and the first city it has stored for that state, then returns to settings.",
        "If that first city is not the city you want, tap CHANGE TOWN, or MORE and then PLACE, and save the right city.",
        "On the map, tap a town name to save that town. The pink dot and the name beside it show the saved place.",
    ], "18-more.png")
    book.section("Map name", [
        "Tap SET, then MAP NAME. Type the name you want beside the pink dot, then tap FIND.",
        "That name is only a label on the map. It does not change the city used for weather.",
        "If the map name is empty, the map shows the city name.",
        "CLEAR empties the typed name. BACK leaves the page without using FIND.",
    ], "12-town-map-name.png")
    book.section("Weather screen", [
        "Tap WX for the weather screen. The city and state are at the top left. The time is at the top right.",
        "If there is a weather alert, or a quake within 75 miles, a red banner shows it. Tap the banner to read it. Tap CLEAR on the banner to take that alert off the banner. The alert can still be read from MORE, then ALERTS.",
        "If there is no alert, the top line shows the current sky, such as clear, or weather waiting.",
        "WIND shows the wind speed and the gust. DIRECTION shows the compass direction and the degrees.",
        "TEMP shows the temperature, with today's high and low. HUMIDITY shows the humidity and the feels-like temperature.",
        "Tap the wind side of that row to open the next 24 hours. Tap the temperature side to open the next 7 days.",
        "The small row shows dew, UV, air, pressure, rain so far today in inches, and today's high and low.",
        "Tap UV to open the sun page. Tap AIR to open the air page. Tap RAIN in that row to open the rain page. Tap TODAY in that row to open the week page. DEW and pressure do not open another page.",
        "The TODAY card shows today's sky, high, low, and rain chance. Tap it for the next 24 hours.",
        "The FORECAST card shows the next few days. Tap it for the full week.",
        "The SKY card shows sunrise, sunset, the rain chance for the next hour, and the moon. Tap the card, other than the moon, for the sun page. Tap the moon for the moon page.",
    ], "04-weather-home.png")
    book.section("Hours, week, and rain", [
        "NEXT 24 HOURS shows a bar for each hour. The low and high under the bars are the lowest and highest of those hours. Open this page from TODAY, from the wind side of the weather screen, or from MORE, then HOURS.",
        "NEXT 7 DAYS lists each day with the high, the low, the rain chance, and the sky. Open it from FORECAST, or from MORE, then WEEK.",
        "RAIN NEXT 12 HOURS shows one bar for each of the next 12 hours. The number under a bar is the rain chance for that hour. A taller bar means a higher chance. Open it with the RAIN button at the bottom.",
        "If a page says waiting, leave the station on Wi-Fi and wait a minute.",
    ], "22-hours.png")
    book.section("Rain page", [
        "Each bar is one hour. Read the number under the bar as the chance of rain for that hour.",
    ], "10-rain.png")
    book.section("Week page", [
        "MORE, then WEEK, opens the same 7 day list as FORECAST.",
    ])
    book.section("Alerts", [
        "Open alerts from the red banner, or from MORE, then ALERTS.",
        "A weather alert shows the name, severity, urgency, certainty, start, end, who sent it, the area, and the facts.",
        "A nearby quake shows the size, the place, the distance from your city, the time, the depth, and the position. Nearby means within 75 miles.",
        "If more than one alert is waiting, tap NEXT to see the next one.",
        "Tap CLEAR to take the alert off the banner. The page then says CLEARED, and Cleared from the alert banner. Tapping the alert text also clears it from the banner.",
        "If nothing is waiting, the page says no weather alert and no quake within 75 miles.",
        "If the page says alerts waiting, give the station a minute on Wi-Fi.",
    ])
    book.section("Map", [
        "Tap MAP. BACK returns to the page you came from. The time at the top right opens the clock.",
        "SAT shows the overhead picture. STORM shows the radar on that picture.",
        "The minus button zooms out. The plus button zooms in. The map does not slide when you drag a finger. Use plus and minus.",
        "The zoom number is on the map. State zoom and town zoom are kept separately. America uses the state zoom.",
        "PLAY starts the recent radar frames. PAUSE stops on the frame you are looking at. The button name changes with the current choice.",
        "On STORM, LIVE holds the newest radar. SLOW plays the frames slowly. FAST plays them faster. The frame count shows which frame is on the screen.",
        "Town names are on the map. When a town temperature is known, the map can show that number beside the town. Tap a town to save it as your place.",
        "The pink dot is the saved place. Tap the dot or the name to open the weather screen.",
        "The banner at the bottom of the map shows alerts. Tap it to read the alert. Tap CLEAR on the banner to take it off the banner.",
        "If the map says loading map or map waiting, leave the station on and wait.",
        "Tap SET to choose STATE, THIS TOWN, or AMERICA as the main map.",
    ], "01-state-storm.png")
    book.section("State map and town map", [
        "STATE shows the whole saved state. THIS TOWN shows the area around the saved city. AMERICA shows the country.",
        "Plus and minus still zoom. The zoom you leave on the state map is kept when you come back to the state map. The town map keeps its own zoom.",
    ], "03-state-satellite.png")
    book.section("Town map", [
        "THIS TOWN is the closer map. Town names and the pink place dot are still on it.",
    ], "02-town-storm.png")
    book.section("America map", [
        "AMERICA is the country map. Tap a town on it to save that town, including a town in another state.",
    ], "13-america-satellite.png")
    book.section("Settings", [
        "Tap SET.",
        "STATE, THIS TOWN, and AMERICA choose the main map. The chosen one is highlighted.",
        "MAP NAME opens the keyboard for the map label.",
        "F shows Fahrenheit. C shows Celsius. C also shows wind in kilometers per hour.",
        "DIM, MID, and BRIGHT set the lamp.",
        "TIDES ON or TIDES OFF turns the tide page on or off. Tides start on. Tap the button to change it.",
        "CHANGE STATE opens the state list. CHANGE TOWN opens the place keyboard.",
        "The city and state under those buttons are the saved place.",
        "UPDATE opens the update page.",
        "FACTORY RESET clears the saved Wi-Fi, place, and settings, then restarts. One tap does this. There is no second ask. Use it only when you want the station to start over.",
    ], "06-settings.png")
    book.section("State list", [
        "UP and DOWN move the list. Tap the state name to save it.",
        "After a state is saved, check the city. Save the city you want if the first stored city is not right.",
    ])
    book.section("Update", [
        "Most people do not need this page for daily use. It is for putting a newer program on the station.",
        "The file name is CTWX.BIN.",
        "For a card update, copy CTWX.BIN onto the card, put the card in the station, then tap SD UPDATE.",
        "For a computer update, tap USB UPDATE, then send CTWX.BIN from the computer.",
        "The page shows a message and, while it works, a progress bar. Leave the station plugged in until it finishes.",
        "BACK leaves the update page.",
    ])
    book.section("Sky menu", [
        "Tap SKY. Then tap a page.",
        "CLOCK shows the time, the date, sunrise, and sunset.",
        "SUN shows sunrise, sunset, and the path of the sun.",
        "LAUNCHES lists upcoming launches.",
        "MOON shows the moon and its phase name.",
        "ISS shows the space station on a world map, and viewing times for your city.",
        "QUAKES lists recent earthquakes.",
        "NIGHT SKY shows stars above your city.",
        "ROCKS lists a few asteroids and comets.",
        "SATELLITES lists the space station, Tiangong, and Hubble.",
    ], "19-sky.png")
    book.section("Clock", [
        "The clock page shows the time, the date, sunrise, and sunset for the saved city.",
        "You can open it from SKY, from the time in the top right, or from the clock on the weather screen and the map.",
        "If the time is not known yet, the page shows --:--. Wi-Fi has to join before the clock can set itself.",
    ], "21-clock.png")
    book.section("Sun", [
        "The sun page shows sunrise and sunset for today at the saved city. Those times change from day to day.",
        "The mark follows the sun along the arch from rise to set. Before sunrise the mark waits at the start. At the printed sunset time the mark is hidden.",
        "If the sun stays down, the page says so and shows the next rise and set. If the sun stays up, the page says that and shows the next rise and set.",
    ], "05-sun-tracking.png")
    book.section("Moon", [
        "The moon page draws the moon and names the phase, such as waxing crescent, first quarter, full, or waning crescent.",
        "Open it from SKY, then MOON, or by tapping the moon on the weather screen.",
    ], "20-moon.png")
    book.section("Launches", [
        "LAUNCHES lists upcoming launches, with the time and the site when those are known.",
        "If the page says launches waiting, leave Wi-Fi on and wait.",
    ])
    book.section("Space station", [
        "ISS shows a world map. The mark is the space station. The line is its path. A small dot is your saved city.",
        "Under the map, the page shows the station position and height.",
        "VIEWING lists times when the station can be seen from your city. If it cannot be seen from there, the page says not viewable from this location. If no view is coming in the next days, the page says so.",
        "If the page says waiting for ISS, leave Wi-Fi on and wait.",
    ], "09-iss.png")
    book.section("Quakes", [
        "QUAKES lists recent earthquakes. USA and WORLD change the list. Larger quakes are marked in a warmer color.",
        "MAP opens the quake map. Dots show the quakes. Tap a dot to read that quake under the map. The page says tap a dot until you pick one.",
        "If the list says loading, wait. If it says none in this list, that list has no quakes right now.",
    ], "08-quakes.png")
    book.section("Quake map", [
        "Tap a dot to see the quake size and place. The pink dot is your saved city.",
    ], "14-quake-map.png")
    book.section("Night sky", [
        "NIGHT SKY draws the stars that are above your city at the current time. The circle is the sky overhead. Some bright stars are named. The moon is drawn on the page.",
        "The sky needs the clock. If the page says waiting for the clock, let Wi-Fi set the time.",
    ], "11-night-sky.png")
    book.section("Rocks and satellites", [
        "ROCKS lists Ceres, Vesta, Pallas, Juno, Encke, and Hartley-IRAS, each with a short note.",
        "SATELLITES lists ISS, Tiangong, and Hubble. For each one the page shows the position and height when the clock is set, whether it is up now or below the horizon, and the next viewing time for your city.",
        "If the clock is not set, a satellite line can show its catalog number instead of a position, and the viewing time waits for the clock.",
    ])
    book.section("More pages", [
        "MORE has PLACE, WIFI, STATE, TIDES, LIGHTNING, HOURS, WEEK, ALERTS, and PLANES.",
        "PLACE, WIFI, STATE, HOURS, WEEK, and ALERTS are the same pages reached from the other buttons.",
    ], "18-more.png")
    book.section("Tides", [
        "MORE, then TIDES, opens the tide page.",
        "If tides are off, the page says tides are off in SET. Turn them on from SET.",
        "If tides are on, the page shows the tide station name and the coming tide times, when a station is found within 100 miles.",
        "If no station is within 100 miles, the page says so. If the times are not in yet, the page says tide times waiting.",
    ])
    book.section("Lightning", [
        "MORE, then LIGHTNING, shows how many strikes were counted within 25 miles, and the distance of the nearest strike when one is known.",
        "If the page says lightning waiting, leave Wi-Fi on and wait.",
    ])
    book.section("Air", [
        "Tap AIR on the weather screen. The page shows the air number. If it is not in yet, the page says waiting.",
    ])
    book.section("Planes", [
        "MORE, then PLANES, lists nearby planes. Each line shows the flight name, the height in feet, the speed, and the distance in miles.",
        "If no plane is nearby, the page says quiet sky. If Wi-Fi is not joined, the page says join wifi. If the list is not in yet, the page says planes waiting.",
    ], "15-planes.png")
    book.section("If something looks wrong", [
        "If the screen goes black, or the picture breaks up, try a different USB-C cable. Then plug the station in again.",
        "If the picture shifts, or the left and right sides do not line up, press the reset button on the back. You can also unplug it and plug it back in.",
        "If Wi-Fi will not join, check that the network is 2.4 GHz, scan again, and type the password carefully. Then tap SAVE.",
        "If a page says waiting, leave the station on and give it a minute. Check that Wi-Fi joined.",
        "If the clock shows --:--, Wi-Fi has not set the time yet.",
        "If a tap misses, tap the middle of the button. A stylus helps on this screen.",
        "If the city is wrong, open MORE, then PLACE or STATE, and save the right city.",
        "If the map is too close or too far, use plus and minus. The map does not move by dragging.",
        "If tides say they are off, open SET and tap TIDES OFF so it changes to TIDES ON.",
        "FACTORY RESET is only for starting over. It clears the saved Wi-Fi and place.",
    ])
    book.finish()

    PREVIEW.mkdir(exist_ok=True)
    for old in PREVIEW.glob("page-*.png"):
        old.unlink()
    for i, im in enumerate(book.pages, 1):
        im.save(PREVIEW / f"page-{i}.png")
    book.pages[0].save(TMP, save_all=True, append_images=book.pages[1:], resolution=120)
    try:
        TMP.replace(OUT)
        print(OUT)
    except OSError:
        print(TMP)
    print("pages", len(book.pages))


if __name__ == "__main__":
    main()
