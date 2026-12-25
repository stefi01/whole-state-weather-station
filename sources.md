# Sources for the 4.3 inch Connecticut weather desk

No existing sketch was edited. `baseball.ino` was left as it was.

## Screen, touch, and keyboard

Catchup files and a fixes file were searched on disk under `/agent`, `/cursor/stores`, `/home/ubuntu`, and `/tmp`, and on GitHub for stefi01, including code search for `catchup` and `filename:fixes`, and repository search for catchup and fixes. None were found. The trees checked included the 4.3 radar desk, Ultimate Weather 4.3, sky weather 4.3, the quake desk, and the 4.3 plane weather desk. Hits named catch or fix were ArduinoJson test folders, not product catchup files.

The pinout and touch map come from the working 4.3 sketches that were read.

From Ultimate Weather 4.3 (`ultimate_weather.ino`) and the uploaded `weather.ino`, and from the 4.3 radar `radar_app.h`:

- Glass 480x272, drawing 800x480
- GFX_BL 2, DE 40, VSYNC 41, HSYNC 39, PCLK 42
- Touch SCK 12, MISO 13, MOSI 11, CS 38, IRQ 18
- RGB panel clock 9000000, bounce 272 * 20, rotation 2
- Touch: average two points, map x 3800..170 and y 250..3800 onto the glass, invert both axes, then scale to 800x480
- Panel restart after Wi-Fi and after downloads. The working sketches call `restartPanel()`. GFX Library for Arduino 1.7.0 does not have that method. This sketch still calls it when the installed library has it.

Keyboard: the Ultimate Weather 4.3 keyboard draws DEL apart from the letter rows, and the uploaded weather keyboard shifts hit boxes on the right for Wi-Fi. This desk draws each key in a box and hits that same box. Letters, digits, space, comma, period, hyphen, and apostrophe are on the keys.

## Maps

The stored maps are Esri World Imagery downloads, saved as JPEG hex in `sketch/ct_weather/maps/`. One file per state, plus `dc.h` and `usa.h`. They fit, so the country was not split into regions.

Alaska uses west -170 rather than the full western islands. The America map is the lower 48 box, 24 to 50 north and -125 to -66 west. Towns are in `sketch/ct_weather/towns.h`.

## Weather features packed in

From the 4.3 weather sketches and the quake desk: current weather, hours, week, rain, alerts, sun, moon, night sky, air, tides, lightning, earthquakes with a map, launches, ISS, Wi-Fi, place search, F/C, and lamp.

Night sky uses `stars.h` from the 4.3 plane weather sketch. Rocks and satellites use the catalogs in `rocks.h` and `sats.h`. Planes use the same adsb.lol address as the uploaded `weather.ino`.

Radar and satellite use the same sources as the working radar sketches: Esri World Imagery and Iowa State NEXRAD n0q. The cloud page is left out, as asked. Past radar frames use the Iowa State layer names `nexrad-n0q-m05m` through `nexrad-n0q-m25m`. If a past layer fails, that frame falls back to current `nexrad-n0q`.

## Etsy pages

- https://www.etsy.com/listing/4591547606/live-earthquake-world-map-weather-and could not be opened. Fetch timed out. curl returned HTTP 403.
- https://www.etsy.com/your/shops/me/listing-editor/edit/4589511679 needs an Etsy sign-in and could not be opened.
- Public search text for listing 4589511679 described weather, radar with satellite and storm, sun, clock, moon, alerts, launches, night sky, and ISS. That text was used. The matching GitHub sketches were used for the rest.

## Pictures

The screen pictures are drawings. Connecticut, town, and America map pixels come from the same Esri imagery as the hex files. The Connecticut storm pictures add one Iowa State radar download for the Connecticut box. Town-box radar and America radar downloads timed out. The town storm picture places the Connecticut radar onto the town satellite where the two boxes overlap.

## Compile

arduino-cli compiled the sketch for ESP32S3 Dev Module, OPI PSRAM, 16MB flash, USB CDC on boot, and the 3MB app partition. The sketch used 2219303 bytes, 70 percent of program storage. It was not flashed.
