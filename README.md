# Statewide Weather Station

4.3 inch touch screen for local weather and a whole-state map. Any US state can be chosen. The default place is Hartford, Connecticut.

The sketch is `sketch/ct_weather/ct_weather.ino`.

## Use

Plug in USB-C. Tap SCAN, tap the network, tap PASS, type the password, then tap SAVE. The network must be 2.4 GHz.

MAP shows the state, the town, or America. SAT is the overhead picture. STORM adds radar. WX shows the weather. SKY opens the sun, moon, clock, and the other sky pages. MORE opens place, Wi-Fi, and state.

The manual is `manual/Statewide-Weather-Station-Manual.pdf`.

## Board

Freenove FNK0115B, 480x272. Board settings are in `ARDUINO-IDE.txt`.

Libraries: GFX Library for Arduino, and TJpg_Decoder. Copies are in `libraries/`.

## Flash files

`bin files/` holds the four flash files and `flash addresses.txt`.
