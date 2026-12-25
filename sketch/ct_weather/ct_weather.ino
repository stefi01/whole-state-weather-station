/*
  Connecticut weather desk — Freenove FNK0115B, 4.3 inch TN, 480x272.
  Drawing stays 800x480. SkyGfx scales it onto this glass.
  Touch is XPT2046. The map matches the working 4.3 weather and radar sketches.
  Default place is Hartford, Connecticut. Any US state can be chosen.
  Settings choose the whole state, or just that town, as the main map.
  Each of those views has its own zoom.
  Radar chips are SAT and STORM. There is no cloud page.
  Storm keeps the last radar frames and plays them so a storm can be watched moving.
  Prefs name ctwx43. This desk does not clear sky weather, ultimate weather, or the quake desk.
  Screen clock 9000000. Bounce buffer 272 * 20. Leave OPI PSRAM on.
*/

#include <Arduino_GFX_Library.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <SD.h>
#include <esp_ota_ops.h>
#include <Preferences.h>
#include <SPI.h>
#include <TJpg_Decoder.h>
#include <esp_heap_caps.h>
#include <math.h>
#include <time.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <ctype.h>
#include "XPT2046_Touchscreen.h"
#include "stars.h"
#include "rocks.h"
#include "sats.h"
#include "towns.h"
#include "maps/map_pack.h"

SET_LOOP_TASK_STACK_SIZE(40960);

#define PW 800
#define PH 480
#define LCD_W 480
#define LCD_H 272
#define GFX_BL 2
#define PIN_DE 40
#define PIN_VSYNC 41
#define PIN_HSYNC 39
#define PIN_PCLK 42
#define TOUCH_SCK 12
#define TOUCH_MISO 13
#define TOUCH_MOSI 11
#define TOUCH_CS 38
#define TOUCH_IRQ 18
#define SD_CS 10
#define SD_SCK 12
#define SD_MISO 13
#define SD_MOSI 11
#define MAP_W 800
#define MAP_H 384
#define MAP_Y 48
#define NFRAME 6
#define DESK_VER "1.0"

XPT2046_Touchscreen ts(TOUCH_CS, TOUCH_IRQ);

enum {
  PG_MAIN, PG_HOME, PG_HOURS, PG_WEEK, PG_RAIN, PG_ALERT, PG_SUN, PG_MOON,
  PG_QUAKE, PG_QMAP, PG_ISS, PG_LAUNCH, PG_SKY, PG_TIDE, PG_AIR, PG_LIGHT,
  PG_PLACE, PG_WIFI, PG_SET, PG_STATE, PG_MORE, PG_NIGHT, PG_PLANES, PG_ROCKS, PG_SATS,
  PG_CLOCK, PG_UPDATE
};

struct StateBox {
  const char *name;
  const char *abbr;
  float south, west, north, east;
};

static const StateBox STATES[] = {
  {"Alabama", "AL", 30.14f, -88.47f, 35.01f, -84.89f},
  {"Alaska", "AK", 51.20f, -170.00f, 71.44f, -129.98f},
  {"Arizona", "AZ", 31.33f, -114.82f, 37.00f, -109.04f},
  {"Arkansas", "AR", 33.00f, -94.62f, 36.50f, -89.64f},
  {"California", "CA", 32.53f, -124.41f, 42.01f, -114.13f},
  {"Colorado", "CO", 36.99f, -109.06f, 41.00f, -102.04f},
  {"Connecticut", "CT", 40.98f, -73.73f, 42.05f, -71.79f},
  {"Delaware", "DE", 38.45f, -75.79f, 39.84f, -75.05f},
  {"District of Columbia", "DC", 38.79f, -77.12f, 38.995f, -76.91f},
  {"Florida", "FL", 24.52f, -87.63f, 31.00f, -80.03f},
  {"Georgia", "GA", 30.36f, -85.61f, 35.00f, -80.84f},
  {"Hawaii", "HI", 18.91f, -160.25f, 22.24f, -154.81f},
  {"Idaho", "ID", 41.99f, -117.24f, 49.00f, -111.04f},
  {"Illinois", "IL", 36.97f, -91.51f, 42.51f, -87.02f},
  {"Indiana", "IN", 37.77f, -88.10f, 41.76f, -84.78f},
  {"Iowa", "IA", 40.38f, -96.64f, 43.50f, -90.14f},
  {"Kansas", "KS", 36.99f, -102.05f, 40.00f, -94.59f},
  {"Kentucky", "KY", 36.50f, -89.57f, 39.15f, -81.96f},
  {"Louisiana", "LA", 28.93f, -94.04f, 33.02f, -88.82f},
  {"Maine", "ME", 43.06f, -71.08f, 47.46f, -66.95f},
  {"Maryland", "MD", 37.91f, -79.49f, 39.72f, -75.05f},
  {"Massachusetts", "MA", 41.24f, -73.51f, 42.89f, -69.93f},
  {"Michigan", "MI", 41.70f, -90.42f, 48.31f, -82.41f},
  {"Minnesota", "MN", 43.50f, -97.24f, 49.38f, -89.49f},
  {"Mississippi", "MS", 30.17f, -91.66f, 35.00f, -88.10f},
  {"Missouri", "MO", 35.995f, -95.77f, 40.61f, -89.10f},
  {"Montana", "MT", 44.36f, -116.05f, 49.00f, -104.04f},
  {"Nebraska", "NE", 40.00f, -104.05f, 43.00f, -95.31f},
  {"Nevada", "NV", 35.00f, -120.01f, 42.00f, -114.04f},
  {"New Hampshire", "NH", 42.70f, -72.56f, 45.31f, -70.70f},
  {"New Jersey", "NJ", 38.93f, -75.56f, 41.36f, -73.89f},
  {"New Mexico", "NM", 31.33f, -109.05f, 37.00f, -103.00f},
  {"New York", "NY", 40.50f, -79.76f, 45.02f, -71.86f},
  {"North Carolina", "NC", 33.84f, -84.32f, 36.59f, -75.46f},
  {"North Dakota", "ND", 45.94f, -104.05f, 49.00f, -96.55f},
  {"Ohio", "OH", 38.40f, -84.82f, 42.33f, -80.52f},
  {"Oklahoma", "OK", 33.62f, -103.00f, 37.00f, -94.43f},
  {"Oregon", "OR", 41.99f, -124.57f, 46.29f, -116.46f},
  {"Pennsylvania", "PA", 39.72f, -80.52f, 42.27f, -74.69f},
  {"Rhode Island", "RI", 41.15f, -71.86f, 42.02f, -71.12f},
  {"South Carolina", "SC", 32.03f, -83.35f, 35.22f, -78.54f},
  {"South Dakota", "SD", 42.48f, -104.06f, 45.95f, -96.44f},
  {"Tennessee", "TN", 34.98f, -90.31f, 36.68f, -81.65f},
  {"Texas", "TX", 25.84f, -106.65f, 36.50f, -93.51f},
  {"Utah", "UT", 36.998f, -114.05f, 42.00f, -109.04f},
  {"Vermont", "VT", 42.73f, -73.44f, 45.02f, -71.46f},
  {"Virginia", "VA", 36.54f, -83.68f, 39.47f, -75.24f},
  {"Washington", "WA", 45.54f, -124.85f, 49.00f, -116.92f},
  {"West Virginia", "WV", 37.20f, -82.64f, 40.64f, -77.72f},
  {"Wisconsin", "WI", 42.49f, -92.89f, 47.31f, -86.25f},
  {"Wyoming", "WY", 40.99f, -111.06f, 45.01f, -104.05f},
};
static const int NSTATE = (int)(sizeof(STATES) / sizeof(STATES[0]));

Arduino_ESP32RGBPanel *rgbBus = nullptr;
Arduino_RGB_Display *panel = nullptr;

struct SkyGfx {
  int sx(int v) const { return (int)((int32_t)v * LCD_W / PW); }
  int sy(int v) const { return (int)((int32_t)v * LCD_H / PH); }
  int sw(int v) const {
    int n = sx(v);
    return v > 0 && n < 1 ? 1 : n;
  }
  int sh(int v) const {
    int n = sy(v);
    return v > 0 && n < 1 ? 1 : n;
  }
  void fillScreen(uint16_t c) { if (panel) panel->fillScreen(c); }
  void fillRect(int x, int y, int w, int h, uint16_t c) {
    if (panel) panel->fillRect(sx(x), sy(y), sw(w), sh(h), c);
  }
  void fillRoundRect(int x, int y, int w, int h, int r, uint16_t c) {
    if (panel) panel->fillRoundRect(sx(x), sy(y), sw(w), sh(h), sh(r), c);
  }
  void drawRoundRect(int x, int y, int w, int h, int r, uint16_t c) {
    if (panel) panel->drawRoundRect(sx(x), sy(y), sw(w), sh(h), sh(r), c);
  }
  void fillCircle(int x, int y, int r, uint16_t c) {
    if (panel) panel->fillCircle(sx(x), sy(y), sh(r), c);
  }
  void drawCircle(int x, int y, int r, uint16_t c) {
    if (panel) panel->drawCircle(sx(x), sy(y), sh(r), c);
  }
  void drawFastHLine(int x, int y, int w, uint16_t c) {
    if (panel) panel->drawFastHLine(sx(x), sy(y), sw(w), c);
  }
  void drawFastVLine(int x, int y, int h, uint16_t c) {
    if (panel) panel->drawFastVLine(sx(x), sy(y), sh(h), c);
  }
  void drawLine(int x0, int y0, int x1, int y1, uint16_t c) {
    if (panel) panel->drawLine(sx(x0), sy(y0), sx(x1), sy(y1), c);
  }
  void drawPixel(int x, int y, uint16_t c) {
    if (panel) panel->drawPixel(sx(x), sy(y), c);
  }
  void drawRect(int x, int y, int w, int h, uint16_t c) {
    if (panel) panel->drawRect(sx(x), sy(y), sw(w), sh(h), c);
  }
  void setCursor(int x, int y) { if (panel) panel->setCursor(sx(x), sy(y)); }
  void setTextColor(uint16_t c) { if (panel) panel->setTextColor(c); }
  void setTextColor(uint16_t c, uint16_t bg) { if (panel) panel->setTextColor(c, bg); }
  void setTextSize(uint8_t n) {
    if (!panel) return;
    int s = ((int)n * LCD_H + (PH / 2)) / PH;
    if (s < 1) s = 1;
    panel->setTextSize((uint8_t)s);
  }
  void setTextWrap(bool wrap) { if (panel) panel->setTextWrap(wrap); }
  template <typename T>
  size_t print(T v) { return panel ? panel->print(v) : 0; }
  void drawMapBitmap(int x, int y, int w, int h, uint16_t *src, int srcW, int srcH) {
    if (!panel || !src || w <= 0 || h <= 0 || srcW <= 0 || srcH <= 0) return;
    int x0 = sx(x);
    int y0 = sy(y);
    int dw = sx(x + w) - x0;
    int dh = sy(y + h) - y0;
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > LCD_W) dw = LCD_W;
    static uint16_t line[LCD_W];
    for (int row = 0; row < dh; row++) {
      int srcY = (int)((int32_t)row * srcH / dh);
      if (srcY >= srcH) srcY = srcH - 1;
      const uint16_t *srow = src + (size_t)srcY * (size_t)srcW;
      for (int col = 0; col < dw; col++) {
        int srcX = (int)((int32_t)col * srcW / dw);
        if (srcX >= srcW) srcX = srcW - 1;
        line[col] = srow[srcX];
      }
      int dy = y0 + row;
      if (dy < 0 || dy >= LCD_H) continue;
      int dx = x0;
      int copy = dw;
      uint16_t *p = line;
      if (dx < 0) {
        p += -dx;
        copy += dx;
        dx = 0;
      }
      if (dx + copy > LCD_W) copy = LCD_W - dx;
      if (copy > 0) panel->draw16bitRGBBitmap(dx, dy, p, copy, 1);
    }
  }
  void draw16bitRGBBitmap(int x, int y, uint16_t *src, int w, int h) {
    if (!panel || !src || w <= 0 || h <= 0) return;
    int x0 = sx(x);
    int y0 = sy(y);
    int dw = sx(x + w) - x0;
    int dh = sy(y + h) - y0;
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > LCD_W) dw = LCD_W;
    static uint16_t line[LCD_W];
    for (int row = 0; row < dh; row++) {
      int srcY = (int)((int32_t)row * h / dh);
      if (srcY >= h) srcY = h - 1;
      const uint16_t *srow = src + (size_t)srcY * (size_t)w;
      for (int col = 0; col < dw; col++) {
        int srcX = (int)((int32_t)col * w / dw);
        if (srcX >= w) srcX = w - 1;
        line[col] = srow[srcX];
      }
      int dy = y0 + row;
      if (dy < 0 || dy >= LCD_H) continue;
      int dx = x0;
      int copy = dw;
      uint16_t *p = line;
      if (dx < 0) {
        p += -dx;
        copy += dx;
        dx = 0;
      }
      if (dx + copy > LCD_W) copy = LCD_W - dx;
      if (copy > 0) panel->draw16bitRGBBitmap(dx, dy, p, copy, 1);
    }
  }
  void drawFbPart(int x, int y, uint16_t *src, int stride, int w, int h) {
    if (!panel || !src || stride <= 0 || w <= 0 || h <= 0) return;
    int x0 = sx(x);
    int y0 = sy(y);
    int dw = sx(x + w) - x0;
    int dh = sy(y + h) - y0;
    if (dw < 1) dw = 1;
    if (dh < 1) dh = 1;
    if (dw > LCD_W) dw = LCD_W;
    static uint16_t line[LCD_W];
    for (int row = 0; row < dh; row++) {
      int srcY = (int)((int32_t)row * h / dh);
      if (srcY >= h) srcY = h - 1;
      const uint16_t *srow = src + (size_t)srcY * (size_t)stride;
      for (int col = 0; col < dw; col++) {
        int srcX = (int)((int32_t)col * w / dw);
        if (srcX >= w) srcX = w - 1;
        line[col] = srow[srcX];
      }
      int dy = y0 + row;
      if (dy < 0 || dy >= LCD_H) continue;
      int dx = x0;
      int copy = dw;
      uint16_t *p = line;
      if (dx < 0) {
        p += -dx;
        copy += dx;
        dx = 0;
      }
      if (dx + copy > LCD_W) copy = LCD_W - dx;
      if (copy > 0) panel->draw16bitRGBBitmap(dx, dy, p, copy, 1);
    }
  }
};

SkyGfx skyGfx;
SkyGfx *gfx = nullptr;
Preferences prefs;

static uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

uint16_t COL_BG, COL_CARD, COL_RIM, COL_HOT, COL_TXT, COL_MUTE, COL_UP, COL_DN, COL_AMB;

void cols() {
  COL_BG = rgb(6, 10, 18);
  COL_CARD = rgb(14, 24, 40);
  COL_RIM = rgb(40, 78, 110);
  COL_HOT = rgb(255, 196, 48);
  COL_TXT = rgb(230, 236, 242);
  COL_MUTE = rgb(140, 160, 180);
  COL_UP = rgb(80, 210, 140);
  COL_DN = rgb(240, 80, 80);
  COL_AMB = rgb(255, 160, 60);
}

int page = PG_HOME;
int cameFrom = PG_HOME;
int blLevel = 2;
bool useC = false;
bool wifiOk = false;
bool wifiJoining = false;
uint32_t wifiJoinAt = 0;
bool placeSet = true;
bool viewState = true;
bool viewUsa = false;
char locName[24] = "";
int jpgW = MAP_W;
int jpgH = MAP_H;
int stateZoom = 0;
int townZoom = 2;
int mapKind = 1;
int stateIndex = 6;
int stateTop = 0;
char placeName[40] = "Hartford";
char placeState[28] = "Connecticut";
char placeQuery[48] = "";
char wifiSsid[33] = "";
char wifiPass[65] = "";
char wifiMsg[40] = "";
char wifiNet[16][33];
int wifiRssi[16];
int nWifiNet = 0;
int wifiListTop = 0;
bool wifiListOn = false;
bool wifiScanBusy = false;
char placeMsg[40] = "";
float placeLat = 41.7658f;
float placeLon = -72.6734f;
char placeTz[40] = "EST5EDT,M3.2.0,M11.1.0";
char ianaTz[40] = "America/New_York";

int tempF = 0, feelsF = 0, hiF = 0, loF = 0, humid = 0, windMph = 0, gustMph = 0, windDir = 0;
int dewF = 0, uv = 0, rainPct = 0, weatherCode = 0, aqi = -1;
float rainToday = 0;
float pressHpa = 0;
char skyWord[20] = "waiting";
char sunUp[8] = "";
char sunDown[8] = "";
char sunUpShow[20] = "";
char sunDownShow[20] = "";
int sunPolar = 0;
bool wxOk = false;
int hourT[24], hourP[24], hourCode[24], nHour = 0;
int dayHi[7], dayLo[7], dayP[7], dayCode[7], nDay = 0;
char dayName[7][8];
char alertEvent[48] = "";
char alertEnds[24] = "";
char alertDismissed[48] = "";
bool alertOk = false;
#define NALERT 3
struct WxAlert {
  char key[72];
  char event[48];
  char severity[18];
  char urgency[18];
  char certainty[18];
  char area[80];
  char onset[22];
  char ends[22];
  char sender[36];
  char desc[420];
  bool cleared;
};
WxAlert wxAlerts[NALERT];
int nWxAlert = 0;
struct NearQuake {
  char key[48];
  float mag, lat, lon, depth, miles;
  char place[48];
  char when[24];
  bool cleared;
};
NearQuake nearQuake[NALERT];
int nNearQuake = 0;
bool nearOk = false;
uint32_t alertTry = 0;
uint32_t nearTry = 0;
char clearedKeys[NALERT * 2][72];
int nClearedKeys = 0;
int alertShow = 0;
bool alertShowQuake = false;

struct Quake {
  float mag, lat, lon, depth;
  char place[48];
  char when[20];
};
Quake quakes[20];
int nQuake = 0;
int quakePick = -1;
bool quakeOk = false;
bool quakeWorld = false;

float issLat = 0, issLon = 0, issAlt = 0;
bool issOk = false;
char launchName[4][40];
char launchWhen[4][28];
char launchSite[4][36];
int nLaunch = 0;
bool launchOk = false;

struct TideHit {
  char line[40];
};
TideHit tides[4];
int nTides = 0;
char tideName[32] = "";
char tideId[12] = "";
bool tideOn = true;
bool tideOk = false;

int strikeCnt = 0;
int strikeNearMi = -1;
bool strikeOk = false;

uint16_t *satFb = nullptr;
uint16_t *stormFb[NFRAME];
int nStorm = 0;
int stormShow = 0;
bool stormPlay = true;
bool stormLive = false;
int stormPace = 700;
uint32_t lastLiveStorm = 0;
bool mapOk = false;
volatile uint32_t mapGen = 0;
volatile bool zoomPending = false;
bool mapBusy = false;
float mapWest, mapEast, mapSouth, mapNorth;
int mapStamp = 0;
uint16_t *jpgDest = nullptr;

int keyX[48], keyY[48], keyW[48], keyH[48], keyCode[48];
char keyCh[48];
int nKeys = 0;
bool caps = false;
bool symbols = false;
int keyFocus = 0;
struct PlaneHit {
  char call[12];
  char hex[8];
  int alt, gs;
  float lat, lon, dist;
};
PlaneHit planes[16];
int nPlane = 0;
bool planesOk = false;
char hitName[4][48];
float hitLat[4], hitLon[4];
char hitState[4][28];
int nHits = 0;
bool findFromNet = false;
static const int NTOWN = (int)(sizeof(TOWNS) / sizeof(TOWNS[0]));
int townTemp[120];
bool townWxOk[120];
bool wantTownWx = false;
int stormNext = 0;
bool stormHave[NFRAME];
uint32_t lastStorm = 0;
uint32_t fetchHold = 0;

uint32_t lastWx = 0, lastMap = 0, lastFast = 0, lastAnim = 0, lastTouch = 0, lastIssDraw = 0;
uint32_t lastZoneApply = 0, lastZoneLook = 0;
int lastSunDay = -1;
int bootJob = 0;
bool needDraw = true;
bool fullPaint = true;
int shownPage = -1;
bool fingerDown = false;
volatile bool netBusy = false;
volatile bool jpgBusy = false;
bool storedTried = false;
volatile bool storedPainting = false;
uint16_t *qmapFb = nullptr;
int qmapW = 0, qmapH = 0;
#define QMAP_X 0
#define QMAP_Y 44
#define QMAP_W 800
#define QMAP_H 328
#define WORLD_W 480
#define WORLD_H 227
#define WORLD_LAT 85.0f
portMUX_TYPE jpgMux = portMUX_INITIALIZER_UNLOCKED;
bool wantFind = false;
bool wantQuake = false;
bool wantMap = false;
bool wantWx = false;
bool wantFast = false;
bool netSettled = true;
static char textBuf[24000];
uint16_t *worldFb = nullptr;
bool worldOk = false;
uint32_t worldTry = 0;
double satEp[3], satN[3], satEcc[3], satInc[3], satRaan[3], satArg[3], satM0[3];
bool satOrbOk[3];

void *psAlloc(size_t n) {
  void *p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!p) p = malloc(n);
  return p;
}

void applyBl() {
  pinMode(GFX_BL, OUTPUT);
  if (blLevel >= 2) {
    digitalWrite(GFX_BL, HIGH);
    return;
  }
  analogWrite(GFX_BL, blLevel == 0 ? 70 : 150);
}

int showDeg(int f) {
  if (!useC) return f;
  float c = (f - 32) * 5.0f / 9.0f;
  return (int)(c >= 0 ? c + 0.5f : c - 0.5f);
}

bool inRect(int x, int y, int rx, int ry, int w, int h) {
  return x >= rx && y >= ry && x < rx + w && y < ry + h;
}

void centre(const char *s, int cx, int y) {
  int n = (int)strlen(s);
  gfx->setCursor(cx - n * 6, y);
  gfx->print(s);
}

const char *codeWord(int code) {
  if (code == 0) return "clear";
  if (code <= 3) return "partly cloudy";
  if (code <= 48) return "cloudy";
  if (code <= 57) return "rain";
  if (code <= 67) return "rain";
  if (code <= 77) return "snow";
  if (code <= 82) return "rain";
  if (code <= 86) return "snow";
  if (code >= 95) return "thunder";
  return "cloudy";
}

int stateByName(const char *name) {
  if (!name || !name[0]) return -1;
  for (int i = 0; i < NSTATE; i++) {
    if (!strcasecmp(name, STATES[i].name) || !strcasecmp(name, STATES[i].abbr)) return i;
  }
  return -1;
}

void applyStateFromPlace() {
  int i = stateByName(placeState);
  if (i < 0) i = 6;
  stateIndex = i;
  strlcpy(placeState, STATES[i].name, sizeof(placeState));
}

void factoryReset() {
  prefs.begin("ctwx43", false);
  prefs.clear();
  prefs.end();
  ESP.restart();
}

void savePrefs() {
  prefs.begin("ctwx43", false);
  prefs.putString("ssid", wifiSsid);
  prefs.putString("pass", wifiPass);
  prefs.putString("city", placeName);
  prefs.putString("state", placeState);
  prefs.putFloat("lat", placeLat);
  prefs.putFloat("lon", placeLon);
  prefs.putBool("view", viewState);
  prefs.putBool("usa", viewUsa);
  prefs.putString("loc", locName);
  prefs.putInt("sz", stateZoom);
  prefs.putInt("tzm", townZoom);
  prefs.putBool("c", useC);
  prefs.putInt("bl", blLevel);
  prefs.putBool("tide", tideOn);
  prefs.putString("tz", placeTz);
  prefs.end();
}

void loadPrefs() {
  prefs.begin("ctwx43", true);
  String s = prefs.getString("ssid", "");
  strlcpy(wifiSsid, s.c_str(), sizeof(wifiSsid));
  s = prefs.getString("pass", "");
  strlcpy(wifiPass, s.c_str(), sizeof(wifiPass));
  s = prefs.getString("city", "Hartford");
  strlcpy(placeName, s.c_str(), sizeof(placeName));
  s = prefs.getString("state", "Connecticut");
  strlcpy(placeState, s.c_str(), sizeof(placeState));
  placeLat = prefs.getFloat("lat", 41.7658f);
  placeLon = prefs.getFloat("lon", -72.6734f);
  viewState = prefs.getBool("view", true);
  viewUsa = prefs.getBool("usa", false);
  s = prefs.getString("loc", "");
  strlcpy(locName, s.c_str(), sizeof(locName));
  stateZoom = prefs.getInt("sz", 0);
  townZoom = prefs.getInt("tzm", 2);
  useC = prefs.getBool("c", false);
  blLevel = prefs.getInt("bl", 2);
  tideOn = prefs.getBool("tide", true);
  s = prefs.getString("tz", "EST5EDT,M3.2.0,M11.1.0");
  strlcpy(placeTz, s.c_str(), sizeof(placeTz));
  prefs.end();
  if (stateZoom < -1) stateZoom = -1;
  if (stateZoom > 5) stateZoom = 5;
  if (townZoom < -1) townZoom = -1;
  if (townZoom > 5) townZoom = 5;
  applyStateFromPlace();
  placeSet = placeName[0] != 0;
  setenv("TZ", placeTz, 1);
  tzset();
}

bool liveClock(time_t *out) {
  time_t now = time(nullptr);
  if (now < 1700000000) return false;
  if (out) *out = now;
  return true;
}

int readTouch(int *x, int *y) {
  if (!ts.touched()) return 0;
  TS_Point a = ts.getPoint();
  delay(4);
  if (!ts.touched()) return 0;
  TS_Point b = ts.getPoint();
  if (abs(a.x - b.x) > 20 || abs(a.y - b.y) > 20) return 0;
  int px = map(((int)a.x + (int)b.x) / 2, 3800, 170, 0, LCD_W - 1);
  int py = map(((int)a.y + (int)b.y) / 2, 250, 3800, 0, LCD_H - 1);
  px = LCD_W - 1 - px;
  py = LCD_H - 1 - py;
  *x = constrain((int)((int32_t)px * PW / LCD_W), 0, PW - 1);
  *y = constrain((int)((int32_t)py * PH / LCD_H), 0, PH - 1);
  return 1;
}

void pollTouch();

template <typename T>
auto restartRgb(T *bus, int) -> decltype(bus->restartPanel(), void()) {
  bus->restartPanel();
}
template <typename T>
void restartRgb(T *, long) {}

void settlePanel() {
  if (!rgbBus) return;
  restartRgb(rgbBus, 0);
  restartRgb(rgbBus, 0);
}

void addKey(int x, int y, int w, int h, int code, char ch) {
  if (nKeys >= 48) return;
  keyX[nKeys] = x;
  keyY[nKeys] = y;
  keyW[nKeys] = w;
  keyH[nKeys] = h;
  keyCode[nKeys] = code;
  keyCh[nKeys] = ch;
  nKeys++;
}

void buildKeys() {
  nKeys = 0;
  const char *rows[4];
  rows[0] = "1234567890";
  if (!symbols) {
    rows[1] = caps ? "QWERTYUIOP" : "qwertyuiop";
    rows[2] = caps ? "ASDFGHJKL" : "asdfghjkl";
    rows[3] = caps ? "ZXCVBNM" : "zxcvbnm";
  } else {
    rows[1] = "!@#$%^&*()";
    rows[2] = "-_=+[]{};'";
    rows[3] = ",.<>/?\\|~";
  }
  const int kh = 36;
  const int gap = 4;
  for (int r = 0; r < 4; r++) {
    int len = (int)strlen(rows[r]);
    int kw = 72;
    int span = len * kw + (len - 1) * gap;
    int x = (PW - span) / 2;
    int y = 232 + r * 40;
    for (int i = 0; i < len; i++) addKey(x + i * (kw + gap), y, kw, kh, 0, rows[r][i]);
  }
  addKey(8, 394, 100, 38, 3, 0);
  addKey(116, 394, 100, 38, 4, 0);
  addKey(224, 394, 280, 38, 2, 0);
  addKey(512, 394, 120, 38, 1, 0);
  addKey(640, 394, 152, 38, 5, 0);
}

void drawKeys() {
  if (!fullPaint) return;
  buildKeys();
  for (int i = 0; i < nKeys; i++) {
    const char *lab = nullptr;
    char one[2] = {keyCh[i], 0};
    if (keyCode[i] == 0) lab = one;
    else if (keyCode[i] == 1) lab = "DEL";
    else if (keyCode[i] == 2) lab = "SPACE";
    else if (keyCode[i] == 3) lab = caps ? "abc" : "ABC";
    else if (keyCode[i] == 4) lab = symbols ? "ABC" : "!#";
    else lab = (page == PG_WIFI) ? "SAVE" : "FIND";
    gfx->fillRoundRect(keyX[i], keyY[i], keyW[i], keyH[i], 6, COL_CARD);
    gfx->drawRoundRect(keyX[i], keyY[i], keyW[i], keyH[i], 6, COL_RIM);
    gfx->setTextColor(COL_TXT, COL_CARD);
    gfx->setTextSize(2);
    int tw = (int)strlen(lab) * 12;
    gfx->setCursor(keyX[i] + (keyW[i] - tw) / 2, keyY[i] + 10);
    gfx->print(lab);
  }
}

int hitKey(int x, int y) {
  buildKeys();
  for (int i = 0; i < nKeys; i++) {
    if (inRect(x, y, keyX[i], keyY[i], keyW[i], keyH[i])) return i;
  }
  return -1;
}

void typeChar(char *dest, int cap, char ch) {
  int n = (int)strlen(dest);
  if (n < cap - 1) {
    dest[n] = ch;
    dest[n + 1] = 0;
  }
}

void typeDel(char *dest) {
  int n = (int)strlen(dest);
  if (n) dest[n - 1] = 0;
}

void clearPage() {
  if (fullPaint) gfx->fillScreen(COL_BG);
}

void stormChip(int x, int y, int w, int h, const char *lab, bool on) {
  gfx->fillRoundRect(x, y, w, h, 8, on ? COL_HOT : COL_CARD);
  gfx->drawRoundRect(x, y, w, h, 8, COL_RIM);
  gfx->setTextColor(on ? COL_BG : COL_TXT, on ? COL_HOT : COL_CARD);
  gfx->setTextSize(2);
  int tw = (int)strlen(lab) * 12;
  gfx->setCursor(x + (w - tw) / 2, y + (h - 16) / 2);
  gfx->print(lab);
}

void chip(int x, int y, int w, int h, const char *lab, bool on) {
  if (!fullPaint) return;
  gfx->fillRoundRect(x, y, w, h, 8, on ? COL_HOT : COL_CARD);
  gfx->drawRoundRect(x, y, w, h, 8, COL_RIM);
  gfx->setTextColor(on ? COL_BG : COL_TXT, on ? COL_HOT : COL_CARD);
  gfx->setTextSize(2);
  int tw = (int)strlen(lab) * 12;
  gfx->setCursor(x + (w - tw) / 2, y + (h - 16) / 2);
  gfx->print(lab);
}

void drawFoot() {
  const char *labs[] = {"MAP", "WX", "RAIN", "SKY", "SET", "MORE"};
  const int dest[] = {PG_MAIN, PG_HOME, PG_RAIN, PG_SKY, PG_SET, PG_MORE};
  for (int i = 0; i < 6; i++) chip(8 + i * 132, 436, 124, 36, labs[i], page == dest[i] || (i == 1 && page == PG_HOME));
}

bool innerPage() {
  return page == PG_MAIN || page == PG_HOURS || page == PG_WEEK || page == PG_ALERT || page == PG_SUN || page == PG_MOON ||
         page == PG_AIR || page == PG_QUAKE || page == PG_QMAP || page == PG_ISS || page == PG_LAUNCH ||
         page == PG_NIGHT || page == PG_PLANES || page == PG_ROCKS || page == PG_SATS || page == PG_TIDE ||
         page == PG_LIGHT || page == PG_PLACE || page == PG_WIFI || page == PG_STATE || page == PG_MORE ||
         page == PG_CLOCK || page == PG_UPDATE;
}

void drawBack() {
  chip(8, 8, 120, 32, "BACK", false);
}

void openPage(int dest) {
  if (page != dest) cameFrom = page;
  page = dest;
}

void drawClock() {
  time_t now;
  char buf[20] = "--:--";
  if (liveClock(&now)) {
    struct tm t;
    localtime_r(&now, &t);
    snprintf(buf, sizeof(buf), "%d:%02d", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min);
  }
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  gfx->setCursor(700, 12);
  gfx->print(buf);
}

bool httpBegin(HTTPClient &http, WiFiClient &plain, WiFiClientSecure &sec, const char *url) {
  http.setTimeout(8000);
  http.setReuse(false);
  http.setUserAgent("CTWeather/1.0");
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  static const char *keys[] = {"Transfer-Encoding"};
  http.collectHeaders(keys, 1);
  if (!strncmp(url, "https://", 8)) {
    sec.setInsecure();
    return http.begin(sec, url);
  }
  return http.begin(plain, url);
}

struct NetIn {
  Stream *st;
  HTTPClient *http;
  uint8_t buf[1024];
  int at;
  int n;
  NetIn(Stream &s, HTTPClient &h) : st(&s), http(&h), at(0), n(0) {}
  bool fill() {
    uint32_t t0 = millis();
    for (;;) {
      int a = st->available();
      if (a > 0) {
        if (a > (int)sizeof(buf)) a = (int)sizeof(buf);
        int r = (int)st->readBytes(buf, a);
        if (r <= 0) return false;
        at = 0;
        n = r;
        return true;
      }
      if (!http->connected() && st->available() <= 0) return false;
      if (millis() - t0 > 4000) return false;
      delay(1);
    }
  }
  int get() {
    if (at >= n && !fill()) return -1;
    return buf[at++];
  }
  int take(uint8_t *dst, int want) {
    if (want <= 0) return 0;
    if (at >= n && !fill()) return 0;
    int have = n - at;
    if (have > want) have = want;
    memcpy(dst, buf + at, have);
    at += have;
    return have;
  }
};

int httpBody(HTTPClient &http, uint8_t *out, int cap) {
  if (!out || cap <= 0) return 0;
  NetIn in(http.getStream(), http);
  String te = http.header("Transfer-Encoding");
  te.toLowerCase();
  bool chunked = te.indexOf("chunked") >= 0;
  int got = 0;
  uint32_t t0 = millis();
  if (chunked) {
    while (got < cap && millis() - t0 < 12000) {
      char line[32];
      int ln = 0;
      bool ended = false;
      for (;;) {
        int c = in.get();
        if (c < 0) {
          ended = true;
          break;
        }
        if (c == '\n') break;
        if (c != '\r' && ln < (int)sizeof(line) - 1) line[ln++] = (char)c;
      }
      if (ended) break;
      line[ln] = 0;
      long sz = strtol(line, nullptr, 16);
      if (sz <= 0) break;
      while (sz > 0 && got < cap) {
        int want = sz > (cap - got) ? (cap - got) : (int)sz;
        int r = in.take(out + got, want);
        if (r <= 0) return got;
        got += r;
        sz -= r;
      }
      if (got >= cap) break;
      int c1 = in.get();
      int c2 = in.get();
      if (c1 < 0 || c2 < 0) break;
    }
    return got;
  }
  int want = http.getSize();
  while (got < cap && millis() - t0 < 12000) {
    if (want > 0 && got >= want) break;
    int n = cap - got;
    if (want > 0 && n > want - got) n = want - got;
    int r = in.take(out + got, n);
    if (r <= 0) break;
    got += r;
  }
  return got;
}

bool httpGetBuf(const char *url, char *out, int cap, const char *accept) {
  out[0] = 0;
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClient plain;
  WiFiClientSecure sec;
  HTTPClient http;
  if (!httpBegin(http, plain, sec, url)) {
    return false;
  }
  if (accept) http.addHeader("Accept", accept);
  int code = http.GET();
  if (code != 200) {
    http.end();
    return false;
  }
  int got = httpBody(http, (uint8_t *)out, cap - 1);
  out[got] = 0;
  http.end();
  return got > 0;
}

bool httpGetBin(const char *url, uint8_t **out, int *outLen) {
  *out = nullptr;
  *outLen = 0;
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClient plain;
  WiFiClientSecure sec;
  HTTPClient http;
  if (!httpBegin(http, plain, sec, url)) {
    return false;
  }
  http.addHeader("Accept", "image/jpeg,*/*");
  if (http.GET() != 200) {
    http.end();
    return false;
  }
  const int CAP = 180000;
  uint8_t *buf = (uint8_t *)psAlloc(CAP);
  if (!buf) {
    http.end();
    return false;
  }
  int got = httpBody(http, buf, CAP);
  http.end();
  if (got < 400) {
    free(buf);
    return false;
  }
  *out = buf;
  *outLen = got;
  return true;
}

bool jsonNum(const char *body, const char *key, float *out) {
  const char *p = strstr(body, key);
  if (!p) return false;
  p += strlen(key);
  while (*p == ' ' || *p == '"') p++;
  *out = (float)atof(p);
  return true;
}

bool jsonStr(const char *body, const char *key, char *out, int cap) {
  const char *p = strstr(body, key);
  if (!p) return false;
  p += strlen(key);
  while (*p && *p != '"') p++;
  if (*p != '"') return false;
  p++;
  int n = 0;
  while (*p && *p != '"' && n < cap - 1) out[n++] = *p++;
  out[n] = 0;
  return n > 0;
}

void urlEncode(const char *in, char *out, int n) {
  int j = 0;
  for (int i = 0; in[i] && j < n - 4; i++) {
    unsigned char c = (unsigned char)in[i];
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') out[j++] = (char)c;
    else if (c == ' ') out[j++] = '+';
    else {
      snprintf(out + j, 4, "%%%02X", c);
      j += 3;
    }
  }
  out[j] = 0;
}

const char *posixFor(const char *iana) {
  if (!iana) return "EST5EDT,M3.2.0,M11.1.0";
  if (!strcmp(iana, "America/Chicago") || !strcmp(iana, "America/Indiana/Knox") ||
      !strcmp(iana, "America/Menominee"))
    return "CST6CDT,M3.2.0,M11.1.0";
  if (!strcmp(iana, "America/Denver") || !strcmp(iana, "America/Boise"))
    return "MST7MDT,M3.2.0,M11.1.0";
  if (!strcmp(iana, "America/Phoenix")) return "MST7";
  if (!strcmp(iana, "America/Los_Angeles")) return "PST8PDT,M3.2.0,M11.1.0";
  if (!strcmp(iana, "America/Anchorage") || !strcmp(iana, "America/Juneau"))
    return "AKST9AKDT,M3.2.0,M11.1.0";
  if (!strcmp(iana, "Pacific/Honolulu")) return "HST10";
  if (!strcmp(iana, "America/Puerto_Rico")) return "AST4";
  return "EST5EDT,M3.2.0,M11.1.0";
}

void takeClock(const char *iso, char *out, int cap) {
  out[0] = 0;
  const char *t = strchr(iso, 'T');
  if (!t || strlen(t) < 6) return;
  int hh = atoi(t + 1);
  int mm = atoi(t + 4);
  int h12 = hh % 12;
  if (!h12) h12 = 12;
  snprintf(out, cap, "%d:%02d%s", h12, mm, hh >= 12 ? "p" : "a");
}

bool pullWeather() {
  char url[900];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%.4f&longitude=%.4f"
           "&current=temperature_2m,apparent_temperature,relative_humidity_2m,dew_point_2m,weather_code,"
           "wind_speed_10m,wind_gusts_10m,wind_direction_10m,uv_index,pressure_msl"
           "&hourly=precipitation_probability,temperature_2m,weather_code"
           "&daily=temperature_2m_max,temperature_2m_min,sunrise,sunset,weather_code,"
           "precipitation_probability_max,precipitation_sum,uv_index_max"
           "&temperature_unit=fahrenheit&wind_speed_unit=mph&precipitation_unit=inch"
           "&timezone=auto&forecast_days=7&forecast_hours=24",
           placeLat, placeLon);
  char *body = textBuf;
  bool ok = httpGetBuf(url, body, 24000, "application/json");
  if (!ok) return false;
  float v = 0;
  const char *cur = strstr(body, "\"current\":");
  if (!cur) return false;
  if (jsonNum(cur, "\"temperature_2m\":", &v)) tempF = (int)(v + (v >= 0 ? 0.5f : -0.5f));
  if (jsonNum(cur, "\"apparent_temperature\":", &v)) feelsF = (int)(v + (v >= 0 ? 0.5f : -0.5f));
  if (jsonNum(cur, "\"relative_humidity_2m\":", &v)) humid = (int)(v + 0.5f);
  if (jsonNum(cur, "\"dew_point_2m\":", &v)) dewF = (int)(v + (v >= 0 ? 0.5f : -0.5f));
  if (jsonNum(cur, "\"weather_code\":", &v)) weatherCode = (int)v;
  if (jsonNum(cur, "\"wind_speed_10m\":", &v)) windMph = (int)(v + 0.5f);
  if (jsonNum(cur, "\"wind_gusts_10m\":", &v)) gustMph = (int)(v + 0.5f);
  if (jsonNum(cur, "\"wind_direction_10m\":", &v)) windDir = (int)(v + 0.5f);
  if (jsonNum(cur, "\"uv_index\":", &v)) uv = (int)(v + 0.5f);
  if (jsonNum(cur, "\"pressure_msl\":", &v)) pressHpa = v;
  strlcpy(skyWord, codeWord(weatherCode), sizeof(skyWord));
  jsonStr(body, "\"timezone\":", ianaTz, sizeof(ianaTz));
  strlcpy(placeTz, posixFor(ianaTz), sizeof(placeTz));
  setenv("TZ", placeTz, 1);
  tzset();

  const char *daily = strstr(body, "\"daily\":");
  nDay = 0;
  if (daily) {
    const char *tmax = strstr(daily, "\"temperature_2m_max\":[");
    const char *tmin = strstr(daily, "\"temperature_2m_min\":[");
    const char *psum = strstr(daily, "\"precipitation_sum\":[");
    if (psum) {
      psum = strchr(psum, '[');
      if (psum) rainToday = (float)atof(psum + 1);
    }
    const char *pop = strstr(daily, "\"precipitation_probability_max\":[");
    const char *dc = strstr(daily, "\"weather_code\":[");
    const char *rise = strstr(daily, "\"sunrise\":[\"");
    const char *set = strstr(daily, "\"sunset\":[\"");
    if (rise) takeClock(rise + 11, sunUp, sizeof(sunUp));
    if (set) takeClock(set + 10, sunDown, sizeof(sunDown));
    if (tmax && tmin) {
      tmax = strchr(tmax, '[');
      tmin = strchr(tmin, '[');
      if (pop) pop = strchr(pop, '[');
      if (dc) dc = strchr(dc, '[');
      for (int i = 0; i < 7 && tmax && tmin; i++) {
        tmax++;
        tmin++;
        dayHi[i] = (int)(atof(tmax) + 0.5f);
        dayLo[i] = (int)(atof(tmin) + 0.5f);
        if (pop) {
          pop++;
          dayP[i] = atoi(pop);
          pop = strchr(pop, ',');
          if (!pop) pop = strchr(daily, ']');
        }
        if (dc) {
          dc++;
          dayCode[i] = atoi(dc);
          dc = strchr(dc, ',');
        }
        time_t now;
        if (liveClock(&now)) {
          time_t d = now + (time_t)i * 86400;
          struct tm t;
          localtime_r(&d, &t);
          static const char *wd[] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
          strlcpy(dayName[i], wd[t.tm_wday], sizeof(dayName[i]));
        } else {
          snprintf(dayName[i], sizeof(dayName[i]), "D%d", i + 1);
        }
        nDay++;
        tmax = strchr(tmax, ',');
        tmin = strchr(tmin, ',');
        if (!tmax || !tmin) break;
      }
      if (nDay) {
        hiF = dayHi[0];
        loF = dayLo[0];
        rainPct = dayP[0];
      }
    }
  }
  const char *hourly = strstr(body, "\"hourly\":");
  nHour = 0;
  if (hourly) {
    const char *ht = strstr(hourly, "\"temperature_2m\":[");
    const char *hp = strstr(hourly, "\"precipitation_probability\":[");
    const char *hc = strstr(hourly, "\"weather_code\":[");
    if (ht) ht = strchr(ht, '[');
    if (hp) hp = strchr(hp, '[');
    if (hc) hc = strchr(hc, '[');
    for (int i = 0; i < 24 && ht; i++) {
      ht++;
      hourT[i] = (int)(atof(ht) + 0.5f);
      if (hp) {
        hp++;
        hourP[i] = atoi(hp);
        hp = strchr(hp, ',');
      }
      if (hc) {
        hc++;
        hourCode[i] = atoi(hc);
        hc = strchr(hc, ',');
      }
      nHour++;
      ht = strchr(ht, ',');
      if (!ht) break;
    }
  }
  wxOk = true;
  return true;
}

bool alertClearedKey(const char *key) {
  for (int i = 0; i < nClearedKeys; i++)
    if (!strcmp(clearedKeys[i], key)) return true;
  return false;
}

void alertClearKey(const char *key) {
  if (!key[0] || alertClearedKey(key)) return;
  if (nClearedKeys >= NALERT * 2) {
    memmove(clearedKeys[0], clearedKeys[1], sizeof(clearedKeys[0]) * (NALERT * 2 - 1));
    nClearedKeys = NALERT * 2 - 1;
  }
  strlcpy(clearedKeys[nClearedKeys++], key, sizeof(clearedKeys[0]));
}

bool alertField(const char *from, const char *end, const char *key, char *out, int cap) {
  out[0] = 0;
  const char *p = strstr(from, key);
  if (!p || p >= end) return false;
  p += strlen(key);
  while (p < end && *p == ' ') p++;
  if (p >= end || *p != '"') return false;
  p++;
  int n = 0;
  while (p < end && *p && *p != '"' && n < cap - 1) {
    char c = *p++;
    if (c == '\\' && p < end && *p) {
      char e = *p++;
      if (e == 'n' || e == 'r') c = '\n';
      else if (e == 't') c = ' ';
      else if (e == 'u') {
        for (int k = 0; k < 4 && p < end && *p; k++) p++;
        c = ' ';
      } else c = e;
    }
    if ((unsigned char)c < 32 && c != '\n') c = ' ';
    out[n++] = c;
  }
  out[n] = 0;
  return n > 0;
}

void alertStamp(const char *iso, char *out, int cap) {
  out[0] = 0;
  if (!iso[0] || strlen(iso) < 16 || iso[10] != 'T') return;
  int mon = atoi(iso + 5);
  int day = atoi(iso + 8);
  int hh = atoi(iso + 11);
  int mm = atoi(iso + 14);
  int h12 = hh % 12;
  if (!h12) h12 = 12;
  snprintf(out, cap, "%d/%d %d:%02d%s", mon, day, h12, mm, hh >= 12 ? "p" : "a");
}

bool pullAlerts() {
  char url[160];
  snprintf(url, sizeof(url), "https://api.weather.gov/alerts/active?point=%.4f,%.4f", placeLat, placeLon);
  char *body = textBuf;
  alertTry = millis();
  bool ok = httpGetBuf(url, body, 16000, "application/geo+json");
  if (!ok) return false;
  nWxAlert = 0;
  alertEvent[0] = 0;
  alertEnds[0] = 0;
  const char *p = strstr(body, "\"features\"");
  const char *bodyEnd = body + strlen(body);
  while (p && nWxAlert < NALERT) {
    const char *ev = strstr(p, "\"event\":");
    if (!ev) break;
    const char *next = strstr(ev + 8, "\"event\":");
    const char *end = next ? next : bodyEnd;
    const char *feat = p;
    WxAlert &a = wxAlerts[nWxAlert];
    memset(&a, 0, sizeof(a));
    if (!alertField(ev, end, "\"event\":", a.event, sizeof(a.event))) {
      p = ev + 8;
      continue;
    }
    const char *start = feat;
    for (const char *back = feat; back < ev; back++) {
      if (!strncmp(back, "\"properties\"", 12)) start = back;
    }
    alertField(start, end, "\"severity\":", a.severity, sizeof(a.severity));
    alertField(start, end, "\"urgency\":", a.urgency, sizeof(a.urgency));
    alertField(start, end, "\"certainty\":", a.certainty, sizeof(a.certainty));
    alertField(start, end, "\"areaDesc\":", a.area, sizeof(a.area));
    alertField(start, end, "\"senderName\":", a.sender, sizeof(a.sender));
    alertField(start, end, "\"description\":", a.desc, sizeof(a.desc));
    char iso[40] = "";
    if (!alertField(start, end, "\"onset\":", iso, sizeof(iso))) alertField(start, end, "\"effective\":", iso, sizeof(iso));
    alertStamp(iso, a.onset, sizeof(a.onset));
    iso[0] = 0;
    if (!alertField(start, end, "\"ends\":", iso, sizeof(iso))) alertField(start, end, "\"expires\":", iso, sizeof(iso));
    alertStamp(iso, a.ends, sizeof(a.ends));
    snprintf(a.key, sizeof(a.key), "%s|%s", a.event, a.onset);
    a.cleared = alertClearedKey(a.key);
    if (!a.cleared && !alertEvent[0]) {
      strlcpy(alertEvent, a.event, sizeof(alertEvent));
      strlcpy(alertEnds, a.ends, sizeof(alertEnds));
    }
    nWxAlert++;
    p = ev + 8;
  }
  alertOk = true;
  if (!alertEvent[0]) alertDismissed[0] = 0;
  else if (strcmp(alertDismissed, alertEvent)) alertDismissed[0] = 0;
  return true;
}

bool pullNearQuakes() {
  char url[260];
  time_t now;
  nearTry = millis();
  if (liveClock(&now)) {
    time_t from = now - 86400;
    struct tm u;
    gmtime_r(&from, &u);
    snprintf(url, sizeof(url),
             "https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson&latitude=%.4f&longitude=%.4f"
             "&maxradiuskm=121&orderby=time&limit=8&starttime=%04d-%02d-%02dT%02d:%02d:%02d",
             placeLat, placeLon, u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, u.tm_hour, u.tm_min, u.tm_sec);
  } else {
    snprintf(url, sizeof(url),
             "https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson&latitude=%.4f&longitude=%.4f"
             "&maxradiuskm=121&orderby=time&limit=8",
             placeLat, placeLon);
  }
  if (WiFi.status() != WL_CONNECTED) return false;
  WiFiClient plain;
  WiFiClientSecure sec;
  HTTPClient http;
  if (!httpBegin(http, plain, sec, url)) return false;
  http.addHeader("Accept", "application/json");
  int code = http.GET();
  char *body = textBuf;
  body[0] = 0;
  if (code == 204) {
    http.end();
    nNearQuake = 0;
    nearOk = true;
    return true;
  }
  if (code != 200) {
    http.end();
    return false;
  }
  int got = httpBody(http, (uint8_t *)body, 16000);
  body[got > 0 ? got : 0] = 0;
  http.end();
  if (got <= 0) return false;
  nNearQuake = 0;
  const char *p = body;
  while (nNearQuake < NALERT) {
    const char *mag = strstr(p, "\"mag\":");
    if (!mag) break;
    const char *nextMag = strstr(mag + 6, "\"mag\":");
    const char *end = nextMag ? nextMag : body + strlen(body);
    const char *coord = strstr(mag, "\"coordinates\":[");
    if (!coord || coord >= end) break;
    const char *mp = mag + 6;
    while (*mp == ' ') mp++;
    if (*mp == 'n') {
      p = coord + 15;
      continue;
    }
    NearQuake &q = nearQuake[nNearQuake];
    memset(&q, 0, sizeof(q));
    q.mag = (float)atof(mp);
    q.lon = (float)atof(coord + 15);
    const char *c2 = strchr(coord + 15, ',');
    q.lat = c2 ? (float)atof(c2 + 1) : 0;
    const char *c3 = c2 ? strchr(c2 + 1, ',') : nullptr;
    q.depth = c3 ? (float)atof(c3 + 1) : 0;
    q.miles = milesBetween(placeLat, placeLon, q.lat, q.lon);
    alertField(mag, end, "\"place\":", q.place, sizeof(q.place));
    const char *tm = strstr(mag, "\"time\":");
    time_t sec = 0;
    if (tm && tm < end) {
      const char *tp = tm + 7;
      while (*tp == ' ') tp++;
      sec = (time_t)(atof(tp) / 1000.0);
      struct tm t;
      localtime_r(&sec, &t);
      snprintf(q.when, sizeof(q.when), "%d/%d %d:%02d%s", t.tm_mon + 1, t.tm_mday,
               t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min, t.tm_hour >= 12 ? "p" : "a");
    }
    p = coord + 15;
    if (q.miles > 75.0f) continue;
    if (liveClock(&now) && sec && now - sec > 86400) continue;
    snprintf(q.key, sizeof(q.key), "q%.2f|%.3f|%.3f|%ld", q.mag, q.lat, q.lon, (long)sec);
    q.cleared = alertClearedKey(q.key);
    nNearQuake++;
  }
  nearOk = true;
  return true;
}

bool pullAir() {
  char url[200];
  snprintf(url, sizeof(url),
           "https://air-quality-api.open-meteo.com/v1/air-quality?latitude=%.4f&longitude=%.4f&current=us_aqi",
           placeLat, placeLon);
  char body[800];
  if (!httpGetBuf(url, body, sizeof(body), "application/json")) return false;
  float v = 0;
  const char *cur = strstr(body, "\"current\":");
  if (cur && jsonNum(cur, "\"us_aqi\":", &v)) aqi = (int)(v + 0.5f);
  return true;
}

bool pullQuakes() {
  char url[280];
  if (quakeWorld) {
    snprintf(url, sizeof(url),
             "https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson&orderby=time&limit=20&minmagnitude=2.5");
  } else {
    snprintf(url, sizeof(url),
             "https://earthquake.usgs.gov/fdsnws/event/1/query?format=geojson&minlatitude=18&maxlatitude=72"
             "&minlongitude=-180&maxlongitude=-65&minmagnitude=2.5&orderby=time&limit=20");
  }
  char *body = textBuf;
  bool ok = httpGetBuf(url, body, 16000, "application/json");
  nQuake = 0;
  if (ok) {
    const char *p = body;
    while (nQuake < 20) {
      const char *mag = strstr(p, "\"mag\":");
      if (!mag) break;
      const char *pl = strstr(mag, "\"place\":\"");
      const char *tm = strstr(mag, "\"time\":");
      const char *coord = strstr(mag, "\"coordinates\":[");
      const char *nextMag = strstr(mag + 6, "\"mag\":");
      if (!pl || !coord || (nextMag && (pl > nextMag || coord > nextMag))) break;
      Quake &q = quakes[nQuake];
      q.mag = (float)atof(mag + 6);
      jsonStr(mag, "\"place\":", q.place, sizeof(q.place));
      q.lon = (float)atof(coord + 15);
      const char *c2 = strchr(coord + 15, ',');
      q.lat = c2 ? (float)atof(c2 + 1) : 0;
      const char *c3 = c2 ? strchr(c2 + 1, ',') : nullptr;
      q.depth = c3 ? (float)atof(c3 + 1) : 0;
      q.when[0] = 0;
      if (tm) {
        time_t sec = (time_t)(atof(tm + 7) / 1000.0);
        struct tm t;
        localtime_r(&sec, &t);
        snprintf(q.when, sizeof(q.when), "%d/%d %d:%02d", t.tm_mon + 1, t.tm_mday,
                 t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min);
      }
      nQuake++;
      p = coord + 15;
    }
    quakeOk = true;
  }
  return ok;
}

bool pullIss() {
  char body[700];
  if (!httpGetBuf("https://api.wheretheiss.at/v1/satellites/25544", body, sizeof(body), "application/json"))
    return false;
  float la = issLat, lo = issLon, al = issAlt;
  if (!jsonNum(body, "\"latitude\":", &la) || !jsonNum(body, "\"longitude\":", &lo)) return false;
  jsonNum(body, "\"altitude\":", &al);
  issLat = la;
  issLon = lo;
  issAlt = al;
  issOk = true;
  return true;
}

bool pullLaunch() {
  char *body = textBuf;
  bool ok = httpGetBuf("https://ll.thespacedevs.com/2.2.0/launch/upcoming/?limit=4&mode=list", body, 20000,
                       "application/json");
  nLaunch = 0;
  if (ok) {
    const char *p = body;
    while (nLaunch < 4) {
      const char *nm = strstr(p, "\"name\":\"");
      if (!nm) break;
      jsonStr(nm, "\"name\":", launchName[nLaunch], sizeof(launchName[nLaunch]));
      char net[40] = "";
      jsonStr(nm, "\"net\":", net, sizeof(net));
      strlcpy(launchWhen[nLaunch], net, sizeof(launchWhen[nLaunch]));
      launchSite[nLaunch][0] = 0;
      const char *loc = strstr(nm, "\"location\":");
      if (loc) {
        const char *q = loc + 11;
        while (*q == ' ') q++;
        if (*q == '"') jsonStr(loc, "\"location\":", launchSite[nLaunch], sizeof(launchSite[nLaunch]));
        else if (*q == '\x7b') jsonStr(q, "\"name\":", launchSite[nLaunch], sizeof(launchSite[nLaunch]));
      }
      nLaunch++;
      p = nm + 8;
    }
    launchOk = true;
  }
  return ok;
}

float milesBetween(float lat1, float lon1, float lat2, float lon2) {
  float dlat = (lat2 - lat1) * 69.0f;
  float dlon = (lon2 - lon1) * 69.0f * cosf(lat1 * 0.0174533f);
  return sqrtf(dlat * dlat + dlon * dlon);
}

bool pullTide() {
  if (!tideOn) return false;
  char *body = textBuf;
  bool ok = httpGetBuf("https://api.tidesandcurrents.noaa.gov/mdapi/prod/webapi/stations.json?type=tidepredictions",
                       body, 24000, "application/json");
  tideId[0] = 0;
  tideName[0] = 0;
  float best = 9999;
  if (ok) {
    const char *p = body;
    while ((p = strstr(p, "\"id\":\""))) {
      char id[12], name[32];
      jsonStr(p, "\"id\":", id, sizeof(id));
      name[0] = 0;
      jsonStr(p, "\"name\":", name, sizeof(name));
      float la = 0, lo = 0;
      jsonNum(p, "\"lat\":", &la);
      jsonNum(p, "\"lng\":", &lo);
      float mi = milesBetween(placeLat, placeLon, la, lo);
      if (mi < best && mi <= 100) {
        best = mi;
        strlcpy(tideId, id, sizeof(tideId));
        strlcpy(tideName, name, sizeof(tideName));
      }
      p += 6;
    }
  }
  nTides = 0;
  tideOk = false;
  if (!tideId[0]) return false;
  time_t now;
  if (!liveClock(&now)) return false;
  struct tm t;
  localtime_r(&now, &t);
  char url[260];
  snprintf(url, sizeof(url),
           "https://api.tidesandcurrents.noaa.gov/api/prod/datagetter?begin_date=%04d%02d%02d&range=48"
           "&station=%s&product=predictions&datum=MLLW&time_zone=lst_ldt&interval=hilo&units=english&format=json",
           t.tm_year + 1900, t.tm_mon + 1, t.tm_mday, tideId);
  char pred[4000];
  if (!httpGetBuf(url, pred, sizeof(pred), "application/json")) return false;
  const char *p = pred;
  while (nTides < 4 && (p = strstr(p, "\"t\":\""))) {
    char when[24], kind[4], val[12];
    jsonStr(p, "\"t\":", when, sizeof(when));
    jsonStr(p, "\"type\":", kind, sizeof(kind));
    jsonStr(p, "\"v\":", val, sizeof(val));
    snprintf(tides[nTides].line, sizeof(tides[nTides].line), "%s  %s  %s ft",
             kind[0] == 'H' ? "High" : "Low", when + 11, val);
    nTides++;
    p += 5;
  }
  tideOk = nTides > 0;
  return tideOk;
}

bool pullLightning() {
  char *body = textBuf;
  bool ok = httpGetBuf("https://pocketworld.org/api/lightning", body, 8000, "application/json");
  strikeCnt = 0;
  strikeNearMi = -1;
  if (ok) {
    const char *p = body;
    while ((p = strstr(p, "\"lat\":"))) {
      float la = (float)atof(p + 6);
      const char *lo = strstr(p, "\"lon\":");
      if (!lo) break;
      float ln = (float)atof(lo + 6);
      float mi = milesBetween(placeLat, placeLon, la, ln);
      if (mi <= 25) {
        strikeCnt++;
        int m = (int)(mi + 0.5f);
        if (strikeNearMi < 0 || m < strikeNearMi) strikeNearMi = m;
      }
      p = lo + 6;
    }
    strikeOk = true;
  }
  return ok;
}

void fillLocalHits() {
  nHits = 0;
  if (keyFocus == 3 || !placeQuery[0]) {
    placeMsg[0] = 0;
    return;
  }
  for (int i = 0; i < NTOWN && nHits < 4; i++) {
    if (strcasecmp(TOWNS[i].st, STATES[stateIndex].abbr)) continue;
    if (!strcasestr(TOWNS[i].name, placeQuery)) continue;
    strlcpy(hitName[nHits], TOWNS[i].name, sizeof(hitName[nHits]));
    hitLat[nHits] = TOWNS[i].lat;
    hitLon[nHits] = TOWNS[i].lon;
    strlcpy(hitState[nHits], placeState, sizeof(hitState[nHits]));
    nHits++;
  }
  strlcpy(placeMsg, nHits ? "tap a city" : "tap FIND for more", sizeof(placeMsg));
}

bool pullFind() {
  char q[80];
  if (strchr(placeQuery, ',')) snprintf(q, sizeof(q), "%s", placeQuery);
  else snprintf(q, sizeof(q), "%s, %s", placeQuery, placeState);
  char enc[160];
  urlEncode(q, enc, sizeof(enc));
  char url[280];
  snprintf(url, sizeof(url),
           "https://nominatim.openstreetmap.org/search?q=%s&format=json&limit=4&countrycodes=us&addressdetails=1",
           enc);
  char body[4000];
  nHits = 0;
  if (!httpGetBuf(url, body, sizeof(body), "application/json")) {
    fillLocalHits();
    if (!nHits) strlcpy(placeMsg, "search failed", sizeof(placeMsg));
    return nHits > 0;
  }
  const char *p = body;
  while (nHits < 4 && (p = strstr(p, "\"lat\":\""))) {
    hitLat[nHits] = (float)atof(p + 7);
    const char *lon = strstr(p, "\"lon\":\"");
    hitLon[nHits] = lon ? (float)atof(lon + 7) : 0;
    hitName[nHits][0] = 0;
    jsonStr(p, "\"display_name\":", hitName[nHits], sizeof(hitName[nHits]));
    strlcpy(hitState[nHits], placeState, sizeof(hitState[nHits]));
    const char *st = strstr(p, "\"state\":\"");
    if (st) jsonStr(st, "\"state\":", hitState[nHits], sizeof(hitState[nHits]));
    nHits++;
    p += 7;
  }
  if (!nHits) fillLocalHits();
  else strlcpy(placeMsg, "tap a match", sizeof(placeMsg));
  return nHits > 0;
}

bool townOnMap(int i) {
  if (i < 0 || i >= NTOWN) return false;
  float lon = TOWNS[i].lon, lat = TOWNS[i].lat;
  return lon >= mapWest && lon <= mapEast && lat >= mapSouth && lat <= mapNorth;
}

bool pullTownWx() {
  int idx[12];
  int n = 0;
  for (int pass = 0; pass < 2 && n < 12; pass++) {
    for (int i = 0; i < NTOWN && n < 12; i++) {
      bool mine = !strcmp(TOWNS[i].st, STATES[stateIndex].abbr);
      if (!viewUsa && pass == 0 && !mine) continue;
      if (!viewUsa && pass == 1 && mine) continue;
      if (viewUsa && pass == 1) continue;
      if (!townOnMap(i)) continue;
      idx[n++] = i;
    }
    if (viewUsa) break;
  }
  if (!n) return false;
  char lats[160];
  char lons[160];
  lats[0] = 0;
  lons[0] = 0;
  for (int i = 0; i < n; i++) {
    char bit[20];
    snprintf(bit, sizeof(bit), "%s%.2f", i ? "," : "", TOWNS[idx[i]].lat);
    strlcat(lats, bit, sizeof(lats));
    snprintf(bit, sizeof(bit), "%s%.2f", i ? "," : "", TOWNS[idx[i]].lon);
    strlcat(lons, bit, sizeof(lons));
  }
  char url[520];
  snprintf(url, sizeof(url),
           "https://api.open-meteo.com/v1/forecast?latitude=%s&longitude=%s"
           "&current=temperature_2m&temperature_unit=fahrenheit",
           lats, lons);
  char *body = textBuf;
  if (!httpGetBuf(url, body, 24000, "application/json")) return false;
  const char *p = body;
  int got = 0;
  while (got < n) {
    const char *cur = strstr(p, "\"current\":");
    if (!cur) break;
    float v = 0;
    if (!jsonNum(cur, "\"temperature_2m\":", &v)) break;
    int t = idx[got];
    if (t >= 0 && t < NTOWN && t < 120) {
      townTemp[t] = (int)(v + (v >= 0 ? 0.5f : -0.5f));
      townWxOk[t] = true;
    }
    got++;
    p = cur + 10;
  }
  return got > 0;
}

void mapBox(float *west, float *south, float *east, float *north) {
  if (viewUsa) {
    float cx = -95.5f, cy = 37.0f;
    float halfLon = 29.5f, halfLat = 13.0f;
    float scale = 1.0f;
    if (stateZoom > 0) {
      for (int i = 0; i < stateZoom; i++) scale *= 0.62f;
    } else if (stateZoom < 0) {
      for (int i = 0; i > stateZoom; i--) scale /= 0.62f;
    }
    *west = cx - halfLon * scale;
    *east = cx + halfLon * scale;
    *south = cy - halfLat * scale;
    *north = cy + halfLat * scale;
    if (*south < -85.0f) *south = -85.0f;
    if (*north > 85.0f) *north = 85.0f;
    return;
  }
  const StateBox &st = STATES[stateIndex];
  if (viewState) {
    float cx = (st.west + st.east) * 0.5f;
    float cy = (st.south + st.north) * 0.5f;
    float halfLon = (st.east - st.west) * 0.5f * 1.12f;
    float halfLat = (st.north - st.south) * 0.5f * 1.12f;
    float needLon = halfLat * ((float)MAP_W / (float)MAP_H) * cosf(cy * 0.0174533f);
    if (needLon > halfLon) halfLon = needLon / cosf(cy * 0.0174533f);
    float scale = 1.0f;
    if (stateZoom > 0) {
      for (int i = 0; i < stateZoom; i++) scale *= 0.62f;
    } else if (stateZoom < 0) {
      for (int i = 0; i > stateZoom; i--) scale /= 0.62f;
    }
    halfLon *= scale;
    halfLat *= scale;
    *west = cx - halfLon;
    *east = cx + halfLon;
    *south = cy - halfLat;
    *north = cy + halfLat;
    if (*south < -85.0f) *south = -85.0f;
    if (*north > 85.0f) *north = 85.0f;
  } else {
    float c = cosf(placeLat * 0.0174533f);
    if (c < 0.3f) c = 0.3f;
    float dLon = 0.85f / 1.0f;
    float dLat = 0.55f;
    if (townZoom <= -1) {
      dLon = 3.40f;
      dLat = 2.26f;
    } else if (townZoom <= 0) {
      dLon = 2.20f;
      dLat = 1.40f;
    } else if (townZoom == 1) {
      dLon = 1.40f;
      dLat = 0.90f;
    } else if (townZoom == 2) {
      dLon = 0.85f;
      dLat = 0.55f;
    } else if (townZoom == 3) {
      dLon = 0.42f;
      dLat = 0.28f;
    } else if (townZoom == 4) {
      dLon = 0.22f;
      dLat = 0.14f;
    } else {
      dLon = 0.14f;
      dLat = 0.09f;
    }
    dLon = dLat * ((float)MAP_W / (float)MAP_H) / c;
    *west = placeLon - dLon;
    *east = placeLon + dLon;
    *south = placeLat - dLat;
    *north = placeLat + dLat;
    if (*south < -85.0f) *south = -85.0f;
    if (*north > 85.0f) *north = 85.0f;
  }
}

static const uint8_t RADAR_RGB[256][3] = {
  {0,0,0}, {133,113,143}, {133,114,143}, {134,115,141}, {135,117,139}, {135,118,139}, {136,119,137}, {137,121,135},
  {137,122,135}, {138,123,133}, {139,125,132}, {139,126,132}, {140,127,130}, {141,129,128}, {141,130,128}, {142,131,126},
  {143,132,124}, {143,133,124}, {144,135,123}, {145,136,121}, {145,137,121}, {146,139,119}, {147,141,117}, {150,145,83},
  {152,148,87}, {155,151,91}, {157,154,96}, {160,157,100}, {163,160,104}, {165,163,109}, {168,166,113}, {170,169,118},
  {173,172,122}, {176,175,126}, {178,178,131}, {183,184,140}, {186,187,144}, {189,190,148}, {191,193,153}, {194,196,157},
  {196,199,162}, {199,202,166}, {202,205,170}, {204,208,175}, {210,212,180}, {207,210,180}, {201,204,180}, {198,201,180},
  {195,199,180}, {192,196,180}, {189,193,180}, {185,190,180}, {182,187,180}, {179,185,180}, {176,182,180}, {173,179,180},
  {170,176,180}, {164,171,180}, {160,168,180}, {157,165,180}, {154,162,180}, {151,160,180}, {148,157,180}, {145,154,180},
  {148,155,181}, {144,152,180}, {140,149,179}, {136,146,178}, {128,140,176}, {124,137,175}, {120,134,174}, {116,131,172},
  {112,128,171}, {108,125,170}, {103,121,169}, {99,118,168}, {95,115,167}, {91,112,166}, {87,109,164}, {79,103,162},
  {75,100,161}, {71,97,160}, {67,94,159}, {65,91,158}, {67,97,162}, {69,104,166}, {72,111,170}, {74,118,174},
  {77,125,178}, {79,132,182}, {81,139,187}, {86,153,195}, {89,159,199}, {91,166,203}, {94,173,207}, {96,180,212},
  {98,187,216}, {101,194,220}, {103,201,224}, {106,208,228}, {111,214,232}, {104,214,215}, {89,214,179}, {82,214,162},
  {75,214,144}, {67,214,126}, {60,214,109}, {53,214,91}, {17,213,24}, {17,209,23}, {16,205,23}, {16,200,22},
  {16,196,22}, {15,188,21}, {15,183,20}, {14,179,20}, {14,175,19}, {14,171,19}, {13,166,18}, {13,162,18},
  {13,158,17}, {12,153,17}, {12,149,16}, {12,145,16}, {11,136,15}, {11,132,14}, {10,128,14}, {10,124,13},
  {10,119,13}, {9,115,12}, {9,111,12}, {9,107,11}, {8,102,11}, {8,98,10}, {9,94,9}, {50,115,8},
  {70,125,8}, {91,136,7}, {111,146,7}, {132,157,6}, {152,168,6}, {173,178,5}, {193,189,5}, {214,199,4},
  {234,210,4}, {255,226,0}, {255,216,0}, {255,211,0}, {255,206,0}, {255,201,0}, {255,196,0}, {255,192,0},
  {255,187,0}, {255,182,0}, {255,177,0}, {255,172,0}, {255,167,0}, {255,162,0}, {255,153,0}, {255,148,0},
  {255,143,0}, {255,138,0}, {255,133,0}, {255,128,0}, {255,0,0}, {248,0,0}, {241,0,0}, {234,0,0},
  {227,0,0}, {213,0,0}, {205,0,0}, {198,0,0}, {191,0,0}, {184,0,0}, {177,0,0}, {170,0,0},
  {163,0,0}, {155,0,0}, {148,0,0}, {141,0,0}, {127,0,0}, {120,0,0}, {113,0,0}, {255,255,255},
  {255,245,255}, {255,234,255}, {255,223,255}, {255,212,255}, {255,201,255}, {255,190,255}, {255,179,255}, {255,157,255},
  {255,146,255}, {255,117,255}, {252,107,253}, {249,96,250}, {246,86,247}, {243,75,244}, {240,64,241}, {237,54,239},
  {234,43,236}, {231,32,233}, {225,11,227}, {178,0,255}, {172,0,252}, {164,0,247}, {155,0,244}, {147,0,239},
  {136,0,234}, {131,0,232}, {121,0,226}, {114,0,221}, {105,0,219}, {5,236,240}, {5,235,240}, {5,234,240},
  {5,221,224}, {5,220,224}, {5,219,224}, {5,205,208}, {5,204,208}, {4,189,192}, {4,188,192}, {4,187,192},
  {4,174,176}, {4,173,176}, {4,158,160}, {4,157,160}, {4,156,160}, {3,142,144}, {3,141,144}, {3,140,144},
  {3,126,128}, {3,125,128}, {3,111,112}, {3,110,112}, {3,109,112}, {2,95,96}, {2,94,96}, {2,79,80},
  {2,78,80}, {2,77,80}, {2,63,64}, {2,62,64}, {2,61,64}, {1,48,48}, {1,47,48}, {1,32,32},
  {1,31,32}, {1,30,32}, {58,103,181}, {58,102,181}, {58,101,181}, {58,100,181}, {58,99,181}, {58,98,181}
};

extern "C" {
size_t tinfl_decompress_mem_to_mem(void *pOut_buf, size_t out_buf_len, const void *pSrc_buf,
                                   size_t src_buf_len, int flags);
}

static uint32_t be32(const uint8_t *p) {
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static uint8_t paeth(uint8_t a, uint8_t b, uint8_t c) {
  int p = (int)a + (int)b - (int)c;
  int pa = abs(p - (int)a), pb = abs(p - (int)b), pc = abs(p - (int)c);
  if (pa <= pb && pa <= pc) return a;
  if (pb <= pc) return b;
  return c;
}

static bool pngRgba(const uint8_t *png, int len, uint8_t **pix, int *w, int *h) {
  *pix = nullptr;
  *w = *h = 0;
  if (!png || len < 32) return false;
  static const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
  if (memcmp(png, sig, 8) != 0) return false;
  int width = 0, height = 0, bpp = 0;
  uint8_t *idat = nullptr;
  int idn = 0, idCap = 0;
  int p = 8;
  while (p + 12 <= len) {
    uint32_t n = be32(png + p);
    if (n > 200000 || p + 12 + (int)n > len) break;
    const uint8_t *typ = png + p + 4;
    const uint8_t *data = png + p + 8;
    if (!memcmp(typ, "IHDR", 4) && n >= 13) {
      width = (int)be32(data);
      height = (int)be32(data + 4);
      if (data[8] != 8 || data[12] != 0) break;
      if (data[9] == 6) bpp = 4;
      else if (data[9] == 2) bpp = 3;
      else break;
    } else if (!memcmp(typ, "IDAT", 4) && n > 0) {
      if (idn + (int)n > 180000) break;
      if (idn + (int)n > idCap) {
        int nc = idn + (int)n + 1024;
        uint8_t *grow = (uint8_t *)psAlloc(nc);
        if (!grow) break;
        if (idat && idn) memcpy(grow, idat, idn);
        if (idat) free(idat);
        idat = grow;
        idCap = nc;
      }
      memcpy(idat + idn, data, n);
      idn += (int)n;
    } else if (!memcmp(typ, "IEND", 4))
      break;
    p += 12 + (int)n;
  }
  bool ok = false;
  uint8_t *raw = nullptr;
  uint8_t *out = nullptr;
  if (idat && bpp && width > 0 && height > 0 && width <= MAP_W && height <= MAP_H) {
    size_t rawLen = (size_t)height * (width * bpp + 1);
    raw = (uint8_t *)psAlloc(rawLen);
    size_t got = raw ? tinfl_decompress_mem_to_mem(raw, rawLen, idat, (size_t)idn, 1 | 4) : (size_t)-1;
    if (raw && got != (size_t)-1 && got >= rawLen) {
      out = (uint8_t *)psAlloc((size_t)width * height * 4);
      if (out) {
        int stride = width * bpp;
        uint8_t *prev = (uint8_t *)calloc(stride, 1);
        uint8_t *row = (uint8_t *)malloc(stride);
        if (prev && row) {
          for (int y = 0; y < height; y++) {
            const uint8_t *src = raw + y * (stride + 1);
            uint8_t ft = src[0];
            src++;
            for (int x = 0; x < stride; x++) {
              int left = x >= bpp ? row[x - bpp] : 0;
              int up = prev[x];
              int ul = x >= bpp ? prev[x - bpp] : 0;
              int v = src[x];
              if (ft == 1) v += left;
              else if (ft == 2) v += up;
              else if (ft == 3) v += (left + up) / 2;
              else if (ft == 4) v += paeth(left, up, ul);
              row[x] = (uint8_t)v;
            }
            memcpy(prev, row, stride);
            uint8_t *dst = out + y * width * 4;
            for (int x = 0; x < width; x++) {
              const uint8_t *s = row + x * bpp;
              dst[x * 4] = s[0];
              dst[x * 4 + 1] = s[1];
              dst[x * 4 + 2] = s[2];
              dst[x * 4 + 3] = bpp == 4 ? s[3] : 255;
            }
          }
          *pix = out;
          *w = width;
          *h = height;
          ok = true;
          out = nullptr;
        }
        if (prev) free(prev);
        if (row) free(row);
      }
    }
  }
  if (out) free(out);
  if (raw) free(raw);
  if (idat) free(idat);
  return ok;
}

uint16_t stormPaint(uint8_t r, uint8_t g, uint8_t b) {
  static uint32_t lastKey = 0xFFFFFFFF;
  static uint16_t lastCol = 0;
  uint32_t key = ((uint32_t)r << 16) | ((uint32_t)g << 8) | b;
  if (key == lastKey) return lastCol;
  int idx = -1;
  for (int i = 1; i < 256; i++) {
    if (RADAR_RGB[i][0] == r && RADAR_RGB[i][1] == g && RADAR_RGB[i][2] == b) {
      idx = i;
      break;
    }
  }
  uint16_t col = 0;
  if (idx < 75) col = 0;
  else if (idx < 95) col = rgb(80, 190, 255);
  else if (idx < 105) col = rgb(30, 110, 255);
  else if (idx < 135) col = rgb(20, 190, 40);
  else if (idx < 165) col = rgb(255, 210, 20);
  else if (idx < 183) col = rgb(230, 30, 30);
  else col = rgb(230, 40, 220);
  lastKey = key;
  lastCol = col;
  return col;
}

bool radarColor(uint16_t p) {
  int r = (p >> 11) & 31;
  int g = (p >> 5) & 63;
  int b = p & 31;
  if (r > 24 && g > 48 && b > 22) return false;
  int mx = r, mn = r;
  if (g > mx) mx = g;
  if (b > mx) mx = b;
  if (g < mn) mn = g;
  if (b < mn) mn = b;
  if (mx - mn < 10) return false;
  bool green = g > 30 && g > r + 8 && g > b + 6;
  bool yellow = r > 16 && g > 30 && b < 14 && g + 4 > r;
  bool red = r > 20 && r > g + 4 && b < 16;
  return green || yellow || red;
}

void takeJpg() {
  for (;;) {
    portENTER_CRITICAL(&jpgMux);
    if (!jpgBusy) {
      jpgBusy = true;
      portEXIT_CRITICAL(&jpgMux);
      return;
    }
    portEXIT_CRITICAL(&jpgMux);
    delay(1);
  }
}

bool jpgPlot(int16_t x, int16_t y, uint16_t w, uint16_t h, uint16_t *bitmap) {
  if (!jpgDest) return 0;
  for (uint16_t j = 0; j < h; j++) {
    int yy = y + j;
    if (yy < 0 || yy >= jpgH) continue;
    for (uint16_t i = 0; i < w; i++) {
      int xx = x + i;
      if (xx < 0 || xx >= jpgW) continue;
      uint16_t p = bitmap[j * w + i];
      if (mapStamp == 1 && !radarColor(p)) continue;
      jpgDest[yy * jpgW + xx] = p;
    }
    if ((yy & 31) == 0) delay(0);
  }
  return 1;
}

bool decodeJpgHeld(uint8_t *jpg, int len, uint16_t *dest, int stamp) {
  jpgDest = dest;
  mapStamp = stamp;
  TJpgDec.setJpgScale(1);
  TJpgDec.setCallback(jpgPlot);
  TJpgDec.setSwapBytes(false);
  int rc = TJpgDec.drawJpg(0, 0, jpg, (uint32_t)len);
  if (rc != 0) {
    TJpgDec.setSwapBytes(true);
    rc = TJpgDec.drawJpg(0, 0, jpg, (uint32_t)len);
    TJpgDec.setSwapBytes(false);
  }
  jpgDest = nullptr;
  mapStamp = 0;
  jpgBusy = false;
  return rc == 0;
}

bool decodeJpg(uint8_t *jpg, int len, uint16_t *dest, int stamp, int w, int h) {
  takeJpg();
  jpgW = w;
  jpgH = h;
  return decodeJpgHeld(jpg, len, dest, stamp);
}

void fillFb(uint16_t *fb, uint16_t c) {
  if (!fb) return;
  for (int i = 0; i < MAP_W * MAP_H; i++) fb[i] = c;
}

bool pullJpgTo(const char *url, uint16_t *dest, int stamp) {
  uint8_t *buf = nullptr;
  int len = 0;
  if (!httpGetBin(url, &buf, &len)) return false;
  bool ok = decodeJpg(buf, len, dest, stamp, MAP_W, MAP_H);
  free(buf);
  return ok;
}

void ensureMaps() {
  if (!satFb) satFb = (uint16_t *)psAlloc((size_t)MAP_W * MAP_H * 2);
}

void ensureStorm() {
  ensureMaps();
  for (int i = 0; i < NFRAME; i++) {
    if (!stormFb[i]) stormFb[i] = (uint16_t *)psAlloc((size_t)MAP_W * MAP_H * 2);
  }
}

bool pullStormPng(const char *url, uint16_t *dest) {
  uint8_t *buf = nullptr;
  int len = 0;
  if (!httpGetBin(url, &buf, &len)) return false;
  uint8_t *pix = nullptr;
  int w = 0, h = 0;
  bool ok = pngRgba(buf, len, &pix, &w, &h);
  free(buf);
  if (!ok || !pix || w < 1 || h < 1) {
    if (pix) free(pix);
    return false;
  }
  if (satFb && dest != satFb) memcpy(dest, satFb, (size_t)MAP_W * MAP_H * 2);
  for (int y = 0; y < MAP_H; y++) {
    int sy = y * h / MAP_H;
    const uint8_t *row = pix + (size_t)sy * (size_t)w * 4;
    uint16_t *out = dest + (size_t)y * MAP_W;
    for (int x = 0; x < MAP_W; x++) {
      int sx = x * w / MAP_W;
      const uint8_t *s = row + sx * 4;
      if (s[3] < 24) continue;
      out[x] = rgb(s[0], s[1], s[2]);
    }
  }
  free(pix);
  return true;
}

#define LIVE_W 480
#define LIVE_H 230

void scaleIntoMap(uint16_t *dst, const uint16_t *src, int sw, int sh) {
  for (int y = 0; y < MAP_H; y++) {
    const uint16_t *row = src + (size_t)(y * sh / MAP_H) * (size_t)sw;
    uint16_t *out = dst + (size_t)y * MAP_W;
    for (int x = 0; x < MAP_W; x++) out[x] = row[x * sw / MAP_W];
  }
}

bool pullMap() {
  if (!placeSet || WiFi.status() != WL_CONNECTED) return false;
  ensureMaps();
  if (!satFb) return false;
  bool had = mapOk;
  uint32_t gen = mapGen;
  mapBusy = true;
  if (storedPainting) {
    mapBusy = false;
    return false;
  }
  mapBox(&mapWest, &mapSouth, &mapEast, &mapNorth);
  char url[420];
  snprintf(url, sizeof(url),
           "https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/export?"
           "bbox=%.4f,%.4f,%.4f,%.4f&bboxSR=4326&imageSR=4326&size=%d,%d&format=jpg&f=image",
           mapWest, mapSouth, mapEast, mapNorth, LIVE_W, LIVE_H);
  bool base = false;
  uint16_t *small = (uint16_t *)psAlloc((size_t)LIVE_W * LIVE_H * 2);
  if (small) {
    uint8_t *buf = nullptr;
    int len = 0;
    if (httpGetBin(url, &buf, &len)) {
      base = decodeJpg(buf, len, small, 2, LIVE_W, LIVE_H);
      free(buf);
      if (base && gen != mapGen) base = false;
      if (base) scaleIntoMap(satFb, small, LIVE_W, LIVE_H);
    }
    free(small);
  } else {
    snprintf(url, sizeof(url),
             "https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/export?"
             "bbox=%.4f,%.4f,%.4f,%.4f&bboxSR=4326&imageSR=4326&size=%d,%d&format=jpg&f=image",
             mapWest, mapSouth, mapEast, mapNorth, MAP_W, MAP_H);
    base = pullJpgTo(url, satFb, 0);
    if (base && gen != mapGen) {
      base = false;
      zoomPending = true;
      mapOk = false;
    }
  }
  if (gen != mapGen) {
    zoomPending = true;
    mapBusy = false;
    return false;
  }
  if (base) {
    mapOk = true;
    nStorm = 0;
    stormNext = 0;
    stormShow = 0;
    for (int i = 0; i < NFRAME; i++) stormHave[i] = false;
    wantTownWx = true;
  } else if (!had) {
    mapOk = false;
  }
  mapBusy = false;
  return mapOk;
}

bool pullOneStorm() {
  if (page != PG_MAIN || mapKind != 1 || !mapOk || !satFb || stormNext >= NFRAME) return false;
  ensureStorm();
  if (!stormFb[stormNext]) {
    stormNext++;
    return false;
  }
  static const char *layers[] = {
    "nexrad-n0q-m25m", "nexrad-n0q-m20m", "nexrad-n0q-m15m",
    "nexrad-n0q-m10m", "nexrad-n0q-m05m", "nexrad-n0q"
  };
  char url[420];
  snprintf(url, sizeof(url),
           "https://mesonet.agron.iastate.edu/cgi-bin/wms/nexrad/n0q.cgi?SERVICE=WMS&VERSION=1.1.1"
           "&REQUEST=GetMap&LAYERS=%s&FORMAT=image/png&TRANSPARENT=TRUE&SRS=EPSG:4326"
           "&BBOX=%.4f,%.4f,%.4f,%.4f&WIDTH=%d&HEIGHT=%d",
           layers[stormNext], mapWest, mapSouth, mapEast, mapNorth, LIVE_W, LIVE_H);
  bool ok = pullStormPng(url, stormFb[stormNext]);
  if (!ok) {
    snprintf(url, sizeof(url),
             "https://mesonet.agron.iastate.edu/cgi-bin/wms/nexrad/n0q.cgi?SERVICE=WMS&VERSION=1.1.1"
             "&REQUEST=GetMap&LAYERS=nexrad-n0q&FORMAT=image/png&TRANSPARENT=TRUE&SRS=EPSG:4326"
             "&BBOX=%.4f,%.4f,%.4f,%.4f&WIDTH=%d&HEIGHT=%d",
             mapWest, mapSouth, mapEast, mapNorth, LIVE_W, LIVE_H);
    ok = pullStormPng(url, stormFb[stormNext]);
  }
  if (ok) {
    if (!stormHave[stormNext]) {
      stormHave[stormNext] = true;
      nStorm++;
    }
    if (nStorm == 1) stormShow = stormNext;
    if (stormLive && stormHave[NFRAME - 1]) stormShow = NFRAME - 1;
  }
  stormNext++;
  if (stormNext >= NFRAME) lastStorm = millis();
  return ok;
}

bool pullLiveStorm() {
  if (page != PG_MAIN || mapKind != 1 || !stormLive || !mapOk || !satFb) return false;
  ensureStorm();
  if (!stormFb[NFRAME - 1]) return false;
  char url[420];
  snprintf(url, sizeof(url),
           "https://mesonet.agron.iastate.edu/cgi-bin/wms/nexrad/n0q.cgi?SERVICE=WMS&VERSION=1.1.1"
           "&REQUEST=GetMap&LAYERS=nexrad-n0q&FORMAT=image/png&TRANSPARENT=TRUE&SRS=EPSG:4326"
           "&BBOX=%.4f,%.4f,%.4f,%.4f&WIDTH=%d&HEIGHT=%d",
           mapWest, mapSouth, mapEast, mapNorth, LIVE_W, LIVE_H);
  bool ok = pullStormPng(url, stormFb[NFRAME - 1]);
  lastLiveStorm = millis();
  if (!ok) return false;
  if (!stormHave[NFRAME - 1]) {
    stormHave[NFRAME - 1] = true;
    nStorm++;
  }
  if (stormPlay) stormShow = NFRAME - 1;
  return true;
}

void placeDataStale() {
  wxOk = false;
  mapOk = false;
  alertOk = false;
  nWxAlert = 0;
  nearOk = false;
  nNearQuake = 0;
  alertTry = 0;
  nearTry = 0;
  nClearedKeys = 0;
  alertEvent[0] = 0;
  alertEnds[0] = 0;
  alertDismissed[0] = 0;
  aqi = -1;
  tideOk = false;
  strikeOk = false;
  planesOk = false;
  lastWx = 0;
  lastMap = 0;
  nStorm = 0;
  stormNext = 0;
  for (int i = 0; i < NFRAME; i++) stormHave[i] = false;
  wantTownWx = false;
  storedTried = false;
  fetchHold = 0;
  for (int i = 0; i < 120; i++) townWxOk[i] = false;
}

bool decodeSlot(const MapSlot *slot, uint16_t **small, int *jwOut, int *jhOut) {
  *small = nullptr;
  *jwOut = 0;
  *jhOut = 0;
  if (!slot || !slot->jpg) return false;
  uint8_t *jpg = (uint8_t *)psAlloc(slot->len);
  if (!jpg) return false;
  memcpy(jpg, slot->jpg, slot->len);
  uint16_t jw = 0, jh = 0;
  takeJpg();
  if (TJpgDec.getJpgSize(&jw, &jh, jpg, slot->len) != 0 || jw < 8 || jh < 8) {
    jpgBusy = false;
    free(jpg);
    return false;
  }
  uint16_t *buf = (uint16_t *)psAlloc((size_t)jw * jh * 2);
  if (!buf) {
    jpgBusy = false;
    free(jpg);
    return false;
  }
  for (int i = 0; i < (int)jw * (int)jh; i++) buf[i] = rgb(10, 42, 72);
  jpgW = jw;
  jpgH = jh;
  jpgDest = buf;
  mapStamp = 0;
  TJpgDec.setJpgScale(1);
  TJpgDec.setCallback(jpgPlot);
  TJpgDec.setSwapBytes(false);
  int rc = TJpgDec.drawJpg(0, 0, jpg, slot->len);
  if (rc != 0) {
    TJpgDec.setSwapBytes(true);
    TJpgDec.drawJpg(0, 0, jpg, slot->len);
    TJpgDec.setSwapBytes(false);
  }
  jpgDest = nullptr;
  jpgBusy = false;
  free(jpg);
  *small = buf;
  *jwOut = jw;
  *jhOut = jh;
  return true;
}

void blitSlot(const MapSlot *slot, uint16_t *small, int jw, int jh) {
  if (!slot || !small || !satFb) return;
  for (int y = 0; y < MAP_H; y++) {
    float lat = mapNorth - ((float)y + 0.5f) / (float)MAP_H * (mapNorth - mapSouth);
    int sy = (int)((slot->north - lat) / (slot->north - slot->south) * (float)jh);
    if (sy < 0 || sy >= jh) continue;
    for (int x = 0; x < MAP_W; x++) {
      float lon = mapWest + ((float)x + 0.5f) / (float)MAP_W * (mapEast - mapWest);
      int sx = (int)((lon - slot->west) / (slot->east - slot->west) * (float)jw);
      if (sx < 0 || sx >= jw) continue;
      satFb[y * MAP_W + x] = small[sy * jw + sx];
    }
    if ((y & 31) == 0) delay(0);
  }
}

bool slotOnView(const MapSlot *slot) {
  if (!slot) return false;
  return slot->east >= mapWest && slot->west <= mapEast && slot->north >= mapSouth && slot->south <= mapNorth;
}

bool paintOneSlot(const MapSlot *slot) {
  uint16_t *small = nullptr;
  int jw = 0, jh = 0;
  if (!decodeSlot(slot, &small, &jw, &jh)) return false;
  blitSlot(slot, small, jw, jh);
  free(small);
  return true;
}

bool usaCovers(const MapSlot *usa, const MapSlot *near) {
  if (!usa || !near) return false;
  float west = near->west > mapWest ? near->west : mapWest;
  float east = near->east < mapEast ? near->east : mapEast;
  float south = near->south > mapSouth ? near->south : mapSouth;
  float north = near->north < mapNorth ? near->north : mapNorth;
  return west >= usa->west && east <= usa->east && south >= usa->south && north <= usa->north;
}

void paintStored() {
  const MapSlot *slot = viewUsa ? storedBy("USA") : storedBy(STATES[stateIndex].abbr);
  if (!slot || !slot->jpg) return;
  if (mapBusy || storedPainting) return;
  ensureMaps();
  if (!satFb) return;
  storedPainting = true;
  if (mapBusy) {
    storedPainting = false;
    return;
  }
  mapBox(&mapWest, &mapSouth, &mapEast, &mapNorth);
  if (viewUsa) {
    uint16_t *small = nullptr;
    int jw = 0, jh = 0;
    if (!decodeSlot(slot, &small, &jw, &jh)) {
      storedPainting = false;
      storedTried = true;
      return;
    }
    for (int y = 0; y < MAP_H; y++) {
      float lat = mapNorth - ((float)y + 0.5f) / (float)MAP_H * (mapNorth - mapSouth);
      int sy = (int)((slot->north - lat) / (slot->north - slot->south) * (float)jh);
      for (int x = 0; x < MAP_W; x++) {
        float lon = mapWest + ((float)x + 0.5f) / (float)MAP_W * (mapEast - mapWest);
        int sx = (int)((lon - slot->west) / (slot->east - slot->west) * (float)jw);
        uint16_t c = rgb(10, 42, 72);
        if (sx >= 0 && sx < jw && sy >= 0 && sy < jh) c = small[sy * jw + sx];
        satFb[y * MAP_W + x] = c;
      }
    }
    free(small);
    mapOk = true;
    wantTownWx = true;
    storedPainting = false;
    storedTried = true;
    return;
  }
  fillFb(satFb, rgb(10, 42, 72));
  const MapSlot *usa = storedBy("USA");
  bool usaOn = usa && slotOnView(usa) && paintOneSlot(usa);
  for (int i = 0; i < NSTORED; i++) {
    const MapSlot *near = &STORED_MAPS[i];
    if (!strcasecmp(near->abbr, "USA")) continue;
    if (!strcasecmp(near->abbr, STATES[stateIndex].abbr)) continue;
    if (!slotOnView(near)) continue;
    if (usaOn && usaCovers(usa, near)) continue;
    paintOneSlot(near);
  }
  paintOneSlot(slot);
  mapOk = true;
  wantTownWx = true;
  storedPainting = false;
  storedTried = true;
}

int mapX(float lon) {
  if (mapEast == mapWest) return MAP_W / 2;
  return (int)((lon - mapWest) / (mapEast - mapWest) * MAP_W);
}
int mapY(float lat) {
  if (mapNorth == mapSouth) return MAP_H / 2;
  return (int)((mapNorth - lat) / (mapNorth - mapSouth) * MAP_H);
}

int sunDayEvents(time_t day, int *riseMin, int *setMin) {
  struct tm t;
  localtime_r(&day, &t);
  t.tm_hour = 12;
  t.tm_min = 0;
  t.tm_sec = 0;
  t.tm_isdst = -1;
  time_t noon = mktime(&t);
  struct tm loc, utc;
  localtime_r(&noon, &loc);
  gmtime_r(&noon, &utc);
  int tzMin = (loc.tm_hour * 60 + loc.tm_min) - (utc.tm_hour * 60 + utc.tm_min);
  if (loc.tm_yday != utc.tm_yday) {
    int diff = loc.tm_yday - utc.tm_yday;
    if (diff == 1 || diff < -300) tzMin += 1440;
    else if (diff == -1 || diff > 300) tzMin -= 1440;
  }
  double g = 2.0 * M_PI / 365.0 * (loc.tm_yday);
  double eq = 229.18 * (0.000075 + 0.001868 * cos(g) - 0.032077 * sin(g) - 0.014615 * cos(2 * g) - 0.040849 * sin(2 * g));
  double decl = 0.006918 - 0.399912 * cos(g) + 0.070257 * sin(g) - 0.006758 * cos(2 * g) + 0.000907 * sin(2 * g) -
                0.002697 * cos(3 * g) + 0.00148 * sin(3 * g);
  double lat = placeLat * 0.01745329252;
  double cosH = cos(90.833 * 0.01745329252) / (cos(lat) * cos(decl)) - tan(lat) * tan(decl);
  if (cosH > 1.0) return 1;
  if (cosH < -1.0) return 2;
  double ha = acos(cosH) * 57.2957795;
  double rise = 720.0 - 4.0 * (placeLon + ha) - eq + tzMin;
  double setm = 720.0 - 4.0 * (placeLon - ha) - eq + tzMin;
  *riseMin = (int)(rise + 0.5);
  *setMin = (int)(setm + 0.5);
  return 0;
}

void sunClockText(int mins, char *out, int cap) {
  mins %= 1440;
  if (mins < 0) mins += 1440;
  int hh = mins / 60;
  int mm = mins % 60;
  int h12 = hh % 12;
  if (!h12) h12 = 12;
  snprintf(out, cap, "%d:%02d%s", h12, mm, hh < 12 ? "a" : "p");
}

void sunNextEvent(bool riseWanted, char *out, int cap) {
  out[0] = 0;
  time_t now;
  if (!liveClock(&now)) return;
  for (int d = 1; d <= 200; d++) {
    time_t day = now + (time_t)d * 86400;
    int r = 0, s = 0;
    if (sunDayEvents(day, &r, &s) != 0) continue;
    struct tm t;
    localtime_r(&day, &t);
    char clk[10];
    sunClockText(riseWanted ? r : s, clk, sizeof(clk));
    snprintf(out, cap, "%d/%d %s", t.tm_mon + 1, t.tm_mday, clk);
    return;
  }
}

void sunLabels() {
  strlcpy(sunUpShow, sunUp[0] ? sunUp : "--", sizeof(sunUpShow));
  strlcpy(sunDownShow, sunDown[0] ? sunDown : "--", sizeof(sunDownShow));
  sunPolar = 0;
  time_t now;
  if (!liveClock(&now)) return;
  int r = 0, s = 0;
  int kind = sunDayEvents(now, &r, &s);
  if (kind == 0) return;
  sunPolar = kind;
  sunNextEvent(true, sunUpShow, sizeof(sunUpShow));
  sunNextEvent(false, sunDownShow, sizeof(sunDownShow));
  if (!sunUpShow[0]) strlcpy(sunUpShow, "--", sizeof(sunUpShow));
  if (!sunDownShow[0]) strlcpy(sunDownShow, "--", sizeof(sunDownShow));
}

void drawSunArc(int x, int y, int w, int h) {
  int cx = x + w / 2;
  int base = y + h - 18;
  int rad = w / 2 - 12;
  if (rad > h - 30) rad = h - 30;
  for (int deg = 0; deg <= 180; deg += 8) {
    float a = (180 - deg) * (float)M_PI / 180.0f;
    gfx->fillCircle(cx + (int)(cosf(a) * rad), base - (int)(sinf(a) * rad), 3, COL_HOT);
  }
  auto clockMin = [](const char *s) -> int {
    if (!s || !s[0]) return -1;
    int hh = atoi(s);
    const char *c = strchr(s, ':');
    int mm = c ? atoi(c + 1) : 0;
    bool pm = strchr(s, 'p') != nullptr;
    if (pm && hh < 12) hh += 12;
    if (!pm && hh == 12) hh = 0;
    return hh * 60 + mm;
  };
  int rise = clockMin(sunUp);
  int setm = clockMin(sunDown);
  int nowMin = 12 * 60;
  time_t now;
  if (liveClock(&now)) {
    struct tm t;
    localtime_r(&now, &t);
    nowMin = t.tm_hour * 60 + t.tm_min;
  }
  float frac = 0.5f;
  if (rise >= 0 && setm > rise) {
    if (nowMin <= rise) frac = 0;
    else if (nowMin >= setm) frac = 1;
    else frac = (float)(nowMin - rise) / (float)(setm - rise);
  }
  sunLabels();
  bool onArc = rise < 0 || setm <= rise || (nowMin >= rise && nowMin < setm);
  if (sunPolar == 1) onArc = false;
  if (sunPolar == 2) onArc = true;
  if (onArc) {
    float sa = (180.0f - frac * 180.0f) * (float)M_PI / 180.0f;
    gfx->fillCircle(cx + (int)(cosf(sa) * rad), base - (int)(sinf(sa) * rad), 9, COL_HOT);
  }
  gfx->setTextColor(COL_MUTE, COL_BG);
  gfx->setTextSize(2);
  gfx->setCursor(x + 4, base + 4);
  gfx->print(sunUpShow);
  int dw = (int)strlen(sunDownShow) * 12;
  gfx->setCursor(x + w - dw - 4, base + 4);
  gfx->print(sunDownShow);
}

float moonPhase() {
  time_t now;
  if (!liveClock(&now)) return 0.5f;
  const double syn = 29.530588;
  double days = (double)now / 86400.0 - 10962.0;
  double p = days / syn;
  p = p - floor(p);
  return (float)p;
}

void drawMoon(int cx, int cy, int r) {
  float p = moonPhase();
  float k = cosf(p * 2.0f * (float)M_PI);
  uint16_t lit = rgb(230, 230, 210);
  uint16_t dark = rgb(36, 40, 48);
  for (int dy = -r; dy <= r; dy++) {
    float half = sqrtf((float)(r * r - dy * dy));
    int edge = (int)(half + 0.5f);
    int term = (int)(k * half + (k >= 0 ? 0.5f : -0.5f));
    int y = cy + dy;
    gfx->drawFastHLine(cx - edge, y, edge * 2 + 1, dark);
    int x0, x1;
    if (p <= 0.5f) {
      x0 = cx + term;
      x1 = cx + edge;
    } else {
      x0 = cx - edge;
      x1 = cx - term;
    }
    if (x1 >= x0) gfx->drawFastHLine(x0, y, x1 - x0 + 1, lit);
  }
}

bool pullPlanes() {
  char url[120];
  snprintf(url, sizeof(url), "https://api.adsb.lol/v2/lat/%.4f/lon/%.4f/dist/80", placeLat, placeLon);
  char *body = textBuf;
  bool ok = httpGetBuf(url, body, 16000, "application/json");
  nPlane = 0;
  if (ok) {
    const char *p = strstr(body, "\"ac\"");
    if (p) p = strchr(p, '[');
    while (p && nPlane < 16) {
      const char *obj = strchr(p, '{');
      if (!obj) break;
      PlaneHit &pl = planes[nPlane];
      memset(&pl, 0, sizeof(pl));
      jsonStr(obj, "\"flight\":", pl.call, sizeof(pl.call));
      jsonStr(obj, "\"hex\":", pl.hex, sizeof(pl.hex));
      float v = 0;
      if (jsonNum(obj, "\"lat\":", &v)) pl.lat = v;
      if (jsonNum(obj, "\"lon\":", &v)) pl.lon = v;
      if (jsonNum(obj, "\"alt_baro\":", &v)) pl.alt = (int)v;
      if (jsonNum(obj, "\"gs\":", &v)) pl.gs = (int)(v + 0.5f);
      pl.dist = milesBetween(placeLat, placeLon, pl.lat, pl.lon);
      if (pl.call[0] || pl.hex[0]) nPlane++;
      p = strchr(obj + 1, '{');
    }
    planesOk = true;
  }
  return ok;
}

void drawPlanes() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("PLANES");
  gfx->setTextSize(2);
  gfx->fillRect(240, 192, 320, 28, COL_BG);
  if (!planesOk) centre(wifiOk ? "planes waiting" : "join wifi", 400, 200);
  else if (!nPlane) centre("quiet sky", 400, 200);
  for (int i = 0; i < nPlane && i < 8; i++) {
    char line[64];
    snprintf(line, sizeof(line), "%s  %d ft  %d kt  %.0f mi",
             planes[i].call[0] ? planes[i].call : planes[i].hex, planes[i].alt, planes[i].gs, planes[i].dist);
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setCursor(16, 64 + i * 40);
    gfx->print(line);
  }
  drawFoot();
}

void drawRocks() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("ROCKS");
  gfx->setTextSize(2);
  for (unsigned i = 0; i < sizeof(ROCKS) / sizeof(ROCKS[0]); i++) {
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setCursor(16, 64 + (int)i * 52);
    gfx->print(ROCKS[i].name);
    gfx->setTextColor(COL_MUTE, COL_BG);
    gfx->setCursor(200, 64 + (int)i * 52);
    gfx->print(ROCKS[i].note);
  }
  drawFoot();
}

void loadCraft(int which) {
  if (which < 0 || which > 2) return;
  const char *l1 = SATS[which].l1;
  const char *l2 = SATS[which].l2;
  int yy = atoi(l1 + 18);
  double doy = atof(l1 + 20);
  int year = yy < 57 ? 2000 + yy : 1900 + yy;
  char ecc[12];
  memcpy(ecc, "0.", 2);
  memcpy(ecc + 2, l2 + 26, 7);
  ecc[9] = 0;
  int y = year, m = 1;
  if (m <= 2) {
    y -= 1;
    m += 12;
  }
  int A = y / 100;
  int B = 2 - A + A / 4;
  satEp[which] = floor(365.25 * (y + 4716)) + floor(30.6001 * (m + 1)) + 1 + B - 1524.5 + (doy - 1.0);
  satN[which] = atof(l2 + 52);
  satEcc[which] = atof(ecc);
  satInc[which] = atof(l2 + 8);
  satRaan[which] = atof(l2 + 17);
  satArg[which] = atof(l2 + 34);
  satM0[which] = atof(l2 + 43);
  satOrbOk[which] = satN[which] > 1;
}

bool craftPosAt(int which, time_t t, float *lat, float *lon, float *altKm) {
  if (which < 0 || which > 2 || !satOrbOk[which]) return false;
  double jd = 2440587.5 + (double)t / 86400.0;
  double dt = jd - satEp[which];
  double n = satN[which] * 2.0 * M_PI;
  double M = satM0[which] * 0.01745329252 + n * dt;
  double E = M;
  for (int i = 0; i < 7; i++) E = M + satEcc[which] * sin(E);
  double nu = 2 * atan2(sqrt(1 + satEcc[which]) * sin(E / 2), sqrt(1 - satEcc[which]) * cos(E / 2));
  double ns = satN[which] * 2.0 * M_PI / 86400.0;
  double a = pow(398600.4418 / (ns * ns), 1.0 / 3.0);
  double r = a * (1 - satEcc[which] * cos(E));
  double inc = satInc[which] * 0.01745329252;
  double cosi = cos(inc);
  double raanDot = -1.5 * ns * 1.08263e-3 * pow(6378.137 / a, 2) * cosi / pow(1 - satEcc[which] * satEcc[which], 2);
  double raan = satRaan[which] * 0.01745329252 + raanDot * dt * 86400.0;
  double arg = satArg[which] * 0.01745329252 + nu;
  double x = r * cos(arg), yy = r * sin(arg);
  double ecix = x * cos(raan) - yy * cosi * sin(raan);
  double eciy = x * sin(raan) + yy * cosi * cos(raan);
  double eciz = yy * sin(inc);
  double gmst = 280.46061837 + 360.98564736629 * (jd - 2451545.0);
  gmst = gmst - 360.0 * floor(gmst / 360.0);
  double g = gmst * 0.01745329252;
  double ex = ecix * cos(g) + eciy * sin(g);
  double ey = -ecix * sin(g) + eciy * cos(g);
  *lon = (float)(atan2(ey, ex) * 57.2957795);
  *lat = (float)(atan2(eciz, sqrt(ex * ex + ey * ey)) * 57.2957795);
  *altKm = (float)(sqrt(ex * ex + ey * ey + eciz * eciz) - 6371.0);
  return true;
}

int craftElAt(int which, time_t t) {
  float la, lo, al;
  if (!craftPosAt(which, t, &la, &lo, &al)) return -90;
  double la1 = placeLat * 0.01745329252, lo1 = placeLon * 0.01745329252;
  double la2 = la * 0.01745329252, lo2 = lo * 0.01745329252, dlo = lo2 - lo1;
  double cosg = sin(la1) * sin(la2) + cos(la1) * cos(la2) * cos(dlo);
  if (cosg > 1) cosg = 1;
  if (cosg < -1) cosg = -1;
  double gamma = acos(cosg);
  double elr = atan2(cos(gamma) - 6371.0 / (6371.0 + al), sin(gamma));
  return (int)(elr * 57.2957795);
}

void nextPassLine(int which, char *out, int cap) {
  out[0] = 0;
  time_t now;
  if (!liveClock(&now) || !satOrbOk[which]) {
    strlcpy(out, "viewing time waiting for the clock", cap);
    return;
  }
  bool inPass = false;
  time_t start = 0;
  for (int s = 0; s < 24 * 30; s++) {
    time_t t = now + (time_t)s * 120;
    bool vis = craftElAt(which, t) >= 10;
    if (vis && !inPass) {
      inPass = true;
      start = t;
    } else if (!vis && inPass) {
      struct tm ti;
      localtime_r(&start, &ti);
      int h = ti.tm_hour % 12;
      if (!h) h = 12;
      snprintf(out, cap, "next view %d/%d %d:%02d%s  %d min", ti.tm_mon + 1, ti.tm_mday, h, ti.tm_min,
               ti.tm_hour < 12 ? "am" : "pm", (int)((t - start) / 60));
      return;
    }
  }
  strlcpy(out, "no view in the next day", cap);
}

void drawSats() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("SATELLITES");
  gfx->setTextSize(2);
  for (unsigned i = 0; i < sizeof(SATS) / sizeof(SATS[0]); i++) {
    if (!satOrbOk[i]) loadCraft((int)i);
    float la = 0, lo = 0, al = 0;
    time_t now = 0;
    char line[72];
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setCursor(16, 64 + (int)i * 110);
    if (liveClock(&now) && craftPosAt((int)i, now, &la, &lo, &al)) {
      snprintf(line, sizeof(line), "%s   %.1f  %.1f   %.0f km", SATS[i].name, la, lo, al);
    } else {
      snprintf(line, sizeof(line), "%s   catalog %d", SATS[i].name, SATS[i].cat);
    }
    gfx->print(line);
    int el = liveClock(&now) ? craftElAt((int)i, now) : -90;
    gfx->setTextColor(COL_MUTE, COL_BG);
    gfx->setCursor(16, 90 + (int)i * 110);
    if (el >= 10) snprintf(line, sizeof(line), "up now   %d degrees", el);
    else snprintf(line, sizeof(line), "below the horizon");
    gfx->print(line);
    nextPassLine((int)i, line, sizeof(line));
    gfx->setCursor(16, 116 + (int)i * 110);
    gfx->print(line);
  }
  drawFoot();
}

void townLabel(int i, char *out, int cap) {
  if (i >= 0 && i < NTOWN && i < 120 && townWxOk[i]) {
    snprintf(out, cap, "%s %d", TOWNS[i].name, showDeg(townTemp[i]));
  } else {
    strlcpy(out, TOWNS[i].name, cap);
  }
}

void drawTowns(int mx, int my) {
  int used = 0;
  gfx->setTextSize(1);
  for (int pass = 0; pass < 2; pass++) {
    if (viewUsa && pass) break;
    for (int i = 0; i < NTOWN; i++) {
      bool mine = !strcmp(TOWNS[i].st, STATES[stateIndex].abbr);
      if (!viewUsa && pass == 0 && !mine) continue;
      if (!viewUsa && pass == 1 && mine) continue;
      if (!townOnMap(i)) continue;
      int x = mx + mapX(TOWNS[i].lon);
      int y = my + mapY(TOWNS[i].lat);
      char lab[48];
      townLabel(i, lab, sizeof(lab));
      gfx->fillCircle(x, y, 3, COL_HOT);
      gfx->setTextColor(rgb(8, 16, 28));
      gfx->setCursor(x + 6, y - 5);
      gfx->print(lab);
      gfx->setTextColor(COL_TXT);
      gfx->setCursor(x + 5, y - 6);
      gfx->print(lab);
      if (++used >= (viewUsa ? 28 : 20)) return;
    }
  }
}

bool alertBannerPick(bool *quake, int *idx) {
  for (int i = 0; i < nWxAlert; i++) {
    if (!wxAlerts[i].cleared) {
      *quake = false;
      *idx = i;
      return true;
    }
  }
  for (int i = 0; i < nNearQuake; i++) {
    if (!nearQuake[i].cleared) {
      *quake = true;
      *idx = i;
      return true;
    }
  }
  return false;
}

void alertBannerLine(char *out, int cap, bool *on) {
  bool quake = false;
  int idx = 0;
  *on = alertBannerPick(&quake, &idx);
  if (!*on) {
    strlcpy(out, alertOk || nearOk ? "ALERTS  none for this place" : "ALERTS  checking", cap);
    return;
  }
  int more = 0;
  for (int i = 0; i < nWxAlert; i++) if (!wxAlerts[i].cleared) more++;
  for (int i = 0; i < nNearQuake; i++) if (!nearQuake[i].cleared) more++;
  more--;
  if (!quake) {
    if (more > 0) snprintf(out, cap, "ALERT  %s  +%d", wxAlerts[idx].event, more);
    else snprintf(out, cap, "ALERT  %s", wxAlerts[idx].event);
  } else if (more > 0) {
    snprintf(out, cap, "QUAKE  M%.1f  %.0f mi  +%d", nearQuake[idx].mag, nearQuake[idx].miles, more);
  } else {
    snprintf(out, cap, "QUAKE  M%.1f  %.0f mi", nearQuake[idx].mag, nearQuake[idx].miles);
  }
}

void openAlertFacts() {
  bool quake = false;
  int idx = 0;
  if (alertBannerPick(&quake, &idx)) {
    alertShowQuake = quake;
    alertShow = idx;
    if (quake) {
      alertClearKey(nearQuake[idx].key);
      nearQuake[idx].cleared = true;
    } else {
      alertClearKey(wxAlerts[idx].key);
      wxAlerts[idx].cleared = true;
      strlcpy(alertDismissed, wxAlerts[idx].event, sizeof(alertDismissed));
      alertEvent[0] = 0;
      for (int i = 0; i < nWxAlert; i++) {
        if (!wxAlerts[i].cleared) {
          strlcpy(alertEvent, wxAlerts[i].event, sizeof(alertEvent));
          strlcpy(alertEnds, wxAlerts[i].ends, sizeof(alertEnds));
          break;
        }
      }
    }
  } else {
    alertShowQuake = nWxAlert == 0 && nNearQuake > 0;
    alertShow = 0;
  }
  openPage(PG_ALERT);
}

void clearAlertBanner() {
  bool quake = false;
  int idx = 0;
  if (!alertBannerPick(&quake, &idx)) return;
  if (quake) {
    alertClearKey(nearQuake[idx].key);
    nearQuake[idx].cleared = true;
  } else {
    alertClearKey(wxAlerts[idx].key);
    wxAlerts[idx].cleared = true;
    strlcpy(alertDismissed, wxAlerts[idx].event, sizeof(alertDismissed));
    alertEvent[0] = 0;
    for (int i = 0; i < nWxAlert; i++) {
      if (!wxAlerts[i].cleared) {
        strlcpy(alertEvent, wxAlerts[i].event, sizeof(alertEvent));
        strlcpy(alertEnds, wxAlerts[i].ends, sizeof(alertEnds));
        break;
      }
    }
  }
}

void drawAlertBanner(int x, int y, int w, int h) {
  char line[64];
  bool on = false;
  alertBannerLine(line, sizeof(line), &on);
  uint16_t bg = on ? rgb(110, 28, 28) : rgb(8, 16, 28);
  gfx->fillRoundRect(x, y, w, h, 6, bg);
  gfx->drawRoundRect(x, y, w, h, 6, on ? COL_DN : COL_RIM);
  gfx->setTextSize(2);
  gfx->setTextColor(on ? COL_TXT : COL_MUTE, bg);
  int room = (w - (on ? 120 : 16)) / 10;
  if (room < 1) room = 1;
  if ((int)strlen(line) > room) line[room] = 0;
  gfx->setCursor(x + 10, y + (h - 16) / 2);
  gfx->print(line);
  if (on) {
    int cx = x + w - 108;
    gfx->fillRoundRect(cx, y + 4, 100, h - 8, 5, rgb(40, 16, 16));
    gfx->drawRoundRect(cx, y + 4, 100, h - 8, 5, COL_HOT);
    gfx->setTextColor(COL_HOT, rgb(40, 16, 16));
    gfx->setCursor(cx + 22, y + (h - 16) / 2);
    gfx->print("CLEAR");
  }
}

void drawMain() {
  if (zoomPending && !mapBusy && !storedPainting) {
    mapOk = false;
    storedTried = false;
    zoomPending = false;
  }
  if (!mapOk && !mapBusy) paintStored();
  clearPage();
  drawBack();
  drawClock();
  chip(140, 8, 80, 32, "SAT", mapKind == 0);
  chip(228, 8, 96, 32, "STORM", mapKind == 1);
  chip(332, 8, 44, 32, "-", false);
  chip(384, 8, 44, 32, "+", false);
  chip(436, 8, 88, 32, stormPlay ? "PAUSE" : "PLAY", stormPlay);
  int mx = 0, my = MAP_Y;
  uint16_t *fb = satFb;
  if (mapKind == 1 && nStorm > 0 && stormHave[stormShow] && stormFb[stormShow]) fb = stormFb[stormShow];
  if (fb && mapOk) {
    if (mapKind == 1 && !fullPaint) {
      gfx->drawFbPart(mx, my, fb, MAP_W, MAP_W, 8);
      gfx->drawFbPart(mx, my + 8, fb + 8 * MAP_W, MAP_W, 536, 32);
      gfx->drawFbPart(mx + 612, my + 8, fb + 8 * MAP_W + 612, MAP_W, 6, 32);
      gfx->drawFbPart(mx + 698, my + 8, fb + 8 * MAP_W + 698, MAP_W, 6, 32);
      gfx->drawFbPart(mx + 784, my + 8, fb + 8 * MAP_W + 784, MAP_W, 16, 32);
      gfx->drawFbPart(mx, my + 40, fb + 40 * MAP_W, MAP_W, MAP_W, MAP_H - 40);
    } else {
      gfx->draw16bitRGBBitmap(mx, my, fb, MAP_W, MAP_H);
    }
  }
  else {
    gfx->fillRect(mx, my, MAP_W, MAP_H, COL_CARD);
    gfx->setTextColor(COL_MUTE, COL_CARD);
    gfx->setTextSize(2);
    centre(mapBusy ? "loading map" : "map waiting", 400, 180);
  }
  if (mapOk) drawTowns(mx, my);
  int px = mx + mapX(placeLon);
  int py = my + mapY(placeLat);
  if (px >= mx && px < mx + MAP_W && py >= my && py < my + MAP_H) {
    gfx->fillCircle(px, py, 4, rgb(255, 70, 180));
    const char *nm = locName[0] ? locName : placeName;
    gfx->setTextSize(2);
    int nw = (int)strlen(nm) * 12;
    gfx->fillRect(px + 6, py - 12, nw + 6, 18, rgb(8, 16, 28));
    gfx->setTextColor(COL_TXT, rgb(8, 16, 28));
    gfx->setCursor(px + 8, py - 10);
    gfx->print(nm);
  }
  char line[48];
  snprintf(line, sizeof(line), "zoom %d", (viewUsa || viewState) ? stateZoom : townZoom);
  gfx->setTextColor(COL_TXT, rgb(8, 16, 28));
  gfx->setTextSize(2);
  gfx->fillRect(8, MAP_Y + 4, 110, 22, rgb(8, 16, 28));
  gfx->setCursor(12, MAP_Y + 6);
  gfx->print(line);
  if (mapKind == 1) {
    int shown = 0;
    for (int i = 0; i <= stormShow && i < NFRAME; i++)
      if (stormHave[i]) shown++;
    snprintf(line, sizeof(line), "frame %d/%d", shown, nStorm);
    gfx->fillRect(124, MAP_Y + 4, 150, 22, rgb(8, 16, 28));
    gfx->setCursor(128, MAP_Y + 6);
    gfx->print(line);
    if (fullPaint) {
      stormChip(536, MAP_Y + 8, 76, 32, "LIVE", stormLive);
      stormChip(618, MAP_Y + 8, 80, 32, "SLOW", stormPace > 700);
      stormChip(704, MAP_Y + 8, 80, 32, "FAST", stormPace < 700);
    }
  }
  drawAlertBanner(8, MAP_Y + MAP_H - 40, 784, 36);
  drawFoot();
}

const char *windWord(int deg) {
  static const char *d[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return d[((deg + 22) / 45) & 7];
}

void gaugeArc(int cx, int cy, int r, float frac, uint16_t on) {
  if (frac < 0) frac = 0;
  if (frac > 1) frac = 1;
  int lit = 135 + (int)(270.0f * frac);
  for (int a = 135; a <= 405; a += 6) {
    float rad = a * 0.0174532925f;
    gfx->fillCircle(cx + (int)(cosf(rad) * r), cy + (int)(sinf(rad) * r), 3, a <= lit ? on : COL_RIM);
  }
}

void drawDial(int x, int y, int w, int h, const char *label, const char *big, const char *sub,
              float frac, uint16_t accent, bool compass, int dir) {
  gfx->fillRoundRect(x, y, w, h, 8, COL_CARD);
  gfx->setTextColor(accent, COL_CARD);
  gfx->setTextSize(2);
  gfx->setCursor(x + 8, y + 6);
  gfx->print(label);
  int cx = x + w / 2;
  int cy = y + 78;
  if (compass) {
    gfx->drawCircle(cx, cy, 42, accent);
    gfx->setTextColor(accent, COL_CARD);
    gfx->setTextSize(2);
    centre("N", cx, cy - 38);
    float r = dir * 0.0174533f;
    gfx->drawLine(cx + (int)(sinf(r) * 22), cy - (int)(cosf(r) * 22),
                  cx + (int)(sinf(r) * 36), cy - (int)(cosf(r) * 36), COL_HOT);
    gfx->setTextColor(COL_TXT, COL_CARD);
    gfx->setTextSize(3);
    int bn = (int)strlen(big);
    gfx->setCursor(cx - bn * 9, cy - 12);
    gfx->print(big);
  } else {
    gaugeArc(cx, cy, 48, frac, accent);
    gfx->setTextColor(COL_TXT, COL_CARD);
    gfx->setTextSize(4);
    int n = (int)strlen(big);
    gfx->setCursor(cx - n * 12, cy - 16);
    gfx->print(big);
  }
  gfx->setTextColor(COL_TXT, COL_CARD);
  gfx->setTextSize(2);
  centre(sub, cx, y + h - 22);
}

void drawCastIcon(int cx, int cy, int code) {
  const char *w = codeWord(code);
  if (!strcmp(w, "rain") || !strcmp(w, "thunder") || !strcmp(w, "snow")) {
    gfx->fillCircle(cx - 6, cy - 2, 6, COL_MUTE);
    gfx->fillCircle(cx + 2, cy - 6, 7, COL_MUTE);
    gfx->fillCircle(cx + 10, cy - 1, 5, COL_MUTE);
    gfx->fillCircle(cx - 4, cy + 10, 2, !strcmp(w, "snow") ? COL_TXT : COL_UP);
    gfx->fillCircle(cx + 4, cy + 12, 2, !strcmp(w, "thunder") ? COL_HOT : COL_UP);
  } else if (!strcmp(w, "cloudy")) {
    gfx->fillCircle(cx - 6, cy, 6, COL_MUTE);
    gfx->fillCircle(cx + 2, cy - 4, 7, COL_MUTE);
    gfx->fillCircle(cx + 10, cy + 1, 5, COL_MUTE);
  } else if (!strcmp(w, "partly cloudy")) {
    gfx->fillCircle(cx - 8, cy - 4, 6, COL_HOT);
    gfx->fillCircle(cx + 2, cy + 2, 6, COL_MUTE);
    gfx->fillCircle(cx + 10, cy + 3, 4, COL_MUTE);
  } else {
    gfx->fillCircle(cx, cy, 6, COL_HOT);
    for (int a = 0; a < 8; a++) {
      float r = a * 0.785398f;
      gfx->drawLine(cx + (int)(cosf(r) * 9), cy + (int)(sinf(r) * 9),
                    cx + (int)(cosf(r) * 14), cy + (int)(sinf(r) * 14), COL_HOT);
    }
  }
}

void drawHome() {
  clearPage();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  gfx->setCursor(12, 10);
  gfx->print(placeName);
  gfx->setTextColor(COL_MUTE, COL_BG);
  gfx->setCursor(12, 30);
  gfx->print(placeState);
  drawClock();
  bool alertOn = false;
  char alertLine[64];
  alertBannerLine(alertLine, sizeof(alertLine), &alertOn);
  if (alertOn) {
    drawAlertBanner(214, 6, 470, 34);
  } else {
    gfx->fillRect(214, 6, 470, 34, COL_BG);
    gfx->setTextColor(COL_UP, COL_BG);
    gfx->setTextSize(2);
    gfx->setCursor(220, 14);
    gfx->print(wxOk ? skyWord : "weather waiting");
  }

  char big[16], sub[28];
  int windShow = windMph;
  int gustShow = gustMph;
  if (useC) {
    windShow = (int)(windMph * 1.609f + 0.5f);
    gustShow = (int)(gustMph * 1.609f + 0.5f);
  }
  if (wxOk) snprintf(big, sizeof(big), "%d", windShow);
  else strlcpy(big, "--", sizeof(big));
  if (wxOk) snprintf(sub, sizeof(sub), "gust %d %s", gustShow, useC ? "km/h" : "mph");
  else strlcpy(sub, "gust --", sizeof(sub));
  drawDial(8, 52, 192, 150, useC ? "WIND km/h" : "WIND mph", big, sub, windShow / 40.0f, COL_AMB, false, 0);

  if (wxOk) strlcpy(big, windWord(windDir), sizeof(big));
  else strlcpy(big, "--", sizeof(big));
  if (wxOk) snprintf(sub, sizeof(sub), "%d deg", windDir);
  else strlcpy(sub, "deg --", sizeof(sub));
  drawDial(206, 52, 192, 150, "DIRECTION", big, sub, 0, COL_UP, true, windDir);

  if (wxOk) snprintf(big, sizeof(big), "%d", showDeg(tempF));
  else strlcpy(big, "--", sizeof(big));
  drawDial(404, 52, 192, 150, useC ? "TEMP C" : "TEMP F", big, "", (showDeg(tempF) + 10) / 120.0f, COL_DN, false, 0);
  gfx->setTextColor(COL_DN, COL_CARD);
  gfx->setTextSize(2);
  if (wxOk) snprintf(sub, sizeof(sub), "hi %d", showDeg(hiF));
  else strlcpy(sub, "hi --", sizeof(sub));
  gfx->setCursor(416, 176);
  gfx->print(sub);
  gfx->setTextColor(COL_TXT, COL_CARD);
  if (wxOk) snprintf(sub, sizeof(sub), "lo %d", showDeg(loF));
  else strlcpy(sub, "lo --", sizeof(sub));
  gfx->setCursor(500, 176);
  gfx->print(sub);

  if (wxOk) snprintf(big, sizeof(big), "%d%%", humid);
  else strlcpy(big, "--", sizeof(big));
  if (wxOk) snprintf(sub, sizeof(sub), "feels %d", showDeg(feelsF));
  else strlcpy(sub, "feels --", sizeof(sub));
  drawDial(602, 52, 190, 150, "HUMIDITY", big, sub, humid / 100.0f, rgb(170, 90, 255), false, 0);

  const char *slab[] = {"DEW", "UV", "AIR", "PRESSURE", "RAIN", "TODAY"};
  char sval[6][16];
  if (wxOk) snprintf(sval[0], 16, "%d", showDeg(dewF));
  else strlcpy(sval[0], "--", 16);
  if (wxOk) snprintf(sval[1], 16, "%d", uv);
  else strlcpy(sval[1], "--", 16);
  if (aqi >= 0) snprintf(sval[2], 16, "%d", aqi);
  else strlcpy(sval[2], "--", 16);
  if (pressHpa > 0) snprintf(sval[3], 16, "%.2f", pressHpa / 33.8639f);
  else strlcpy(sval[3], "--", 16);
  if (wxOk) snprintf(sval[4], 16, "%.2f", rainToday);
  else strlcpy(sval[4], "--", 16);
  if (nDay) snprintf(sval[5], 16, "%d/%d", showDeg(dayHi[0]), showDeg(dayLo[0]));
  else strlcpy(sval[5], "--", 16);
  for (int i = 0; i < 6; i++) {
    int x = 8 + i * 132;
    gfx->fillRoundRect(x, 210, 126, 52, 6, COL_CARD);
    gfx->setTextColor(COL_MUTE, COL_CARD);
    gfx->setTextSize(2);
    gfx->setCursor(x + 8, 214);
    gfx->print(slab[i]);
    gfx->setTextColor(i == 1 && uv >= 8 ? COL_AMB : COL_TXT, COL_CARD);
    gfx->setCursor(x + 8, 234);
    gfx->print(sval[i]);
  }

  gfx->fillRoundRect(8, 270, 250, 158, 8, COL_CARD);
  gfx->fillRoundRect(266, 270, 268, 158, 8, COL_CARD);
  gfx->fillRoundRect(542, 270, 250, 158, 8, COL_CARD);
  gfx->setTextColor(COL_HOT, COL_CARD);
  gfx->setTextSize(2);
  gfx->setCursor(16, 278);
  gfx->print("TODAY");
  gfx->setCursor(274, 278);
  gfx->print("FORECAST");
  gfx->setCursor(550, 278);
  gfx->print("SKY");
  gfx->setTextColor(COL_TXT, COL_CARD);
  if (nDay) {
    snprintf(sub, sizeof(sub), "%s", codeWord(dayCode[0]));
    gfx->setCursor(16, 306);
    gfx->print(sub);
    snprintf(sub, sizeof(sub), "high %d", showDeg(dayHi[0]));
    gfx->setTextColor(COL_DN, COL_CARD);
    gfx->setCursor(16, 334);
    gfx->print(sub);
    snprintf(sub, sizeof(sub), "low %d", showDeg(dayLo[0]));
    gfx->setTextColor(COL_TXT, COL_CARD);
    gfx->setCursor(16, 360);
    gfx->print(sub);
    snprintf(sub, sizeof(sub), "rain %d%%", dayP[0]);
    gfx->setCursor(16, 386);
    gfx->print(sub);
    drawCastIcon(200, 340, dayCode[0]);
  } else {
    gfx->setCursor(16, 320);
    gfx->print("waiting");
  }
  int shown = nDay < 4 ? nDay : 4;
  for (int i = 0; i < shown; i++) {
    int cx = 306 + i * 64;
    gfx->setTextColor(COL_MUTE, COL_CARD);
    gfx->setTextSize(2);
    centre(dayName[i], cx, 302);
    drawCastIcon(cx, 336, dayCode[i]);
    char hl[8];
    gfx->setTextColor(COL_DN, COL_CARD);
    snprintf(hl, sizeof(hl), "%d", showDeg(dayHi[i]));
    centre(hl, cx, 362);
    gfx->setTextColor(COL_TXT, COL_CARD);
    snprintf(hl, sizeof(hl), "%d", showDeg(dayLo[i]));
    centre(hl, cx, 386);
  }
  gfx->setTextColor(COL_TXT, COL_CARD);
  sunLabels();
  snprintf(sub, sizeof(sub), "rise %s", sunUpShow);
  gfx->setCursor(550, 308);
  gfx->print(sub);
  snprintf(sub, sizeof(sub), "set %s", sunDownShow);
  gfx->setCursor(550, 334);
  gfx->print(sub);
  if (nHour) snprintf(sub, sizeof(sub), "next hr %d%%", hourP[0]);
  else strlcpy(sub, "rain --", sizeof(sub));
  gfx->setCursor(550, 360);
  gfx->print(sub);
  {
    int mx = 740, my = 372, mr = 22;
    gfx->fillCircle(mx, my, mr, rgb(230, 230, 210));
    float p = moonPhase();
    int shift = (int)(cosf(p * 2.0f * (float)M_PI) * mr);
    gfx->fillCircle(mx + shift, my, mr, COL_CARD);
  }
  drawFoot();
}

void drawHours() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("NEXT 24 HOURS");
  drawClock();
  if (nHour < 2) {
    gfx->setTextSize(2);
    centre(wxOk ? "hours waiting" : "weather waiting", 400, 200);
  } else {
    int minT = hourT[0], maxT = hourT[0];
    for (int i = 1; i < nHour; i++) {
      if (hourT[i] < minT) minT = hourT[i];
      if (hourT[i] > maxT) maxT = hourT[i];
    }
    if (maxT == minT) maxT = minT + 1;
    for (int i = 0; i < nHour; i++) {
      int x = 24 + i * 32;
      int h = 20 + (hourT[i] - minT) * 180 / (maxT - minT);
      gfx->fillRect(x, 360 - h, 22, h, COL_HOT);
    }
    gfx->setTextSize(2);
    gfx->setTextColor(COL_TXT, COL_BG);
    char line[40];
    snprintf(line, sizeof(line), "low %d  high %d", showDeg(minT), showDeg(maxT));
    gfx->setCursor(16, 380);
    gfx->print(line);
  }
  drawFoot();
}

void drawWeek() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("NEXT 7 DAYS");
  for (int i = 0; i < nDay; i++) {
    int y = 64 + i * 50;
    if (fullPaint) gfx->fillRoundRect(16, y, 768, 44, 8, COL_CARD);
    gfx->setTextColor(COL_TXT, COL_CARD);
    gfx->setTextSize(2);
    gfx->setCursor(28, y + 12);
    gfx->print(dayName[i]);
    char line[48];
    snprintf(line, sizeof(line), "%d / %d   rain %d%%   %s", showDeg(dayHi[i]), showDeg(dayLo[i]), dayP[i],
             codeWord(dayCode[i]));
    gfx->setCursor(120, y + 12);
    gfx->print(line);
  }
  if (!nDay) {
    gfx->setTextSize(2);
    centre("week waiting", 400, 200);
  }
  drawFoot();
}

void drawRain() {
  clearPage();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(16, 12);
  gfx->print("RAIN NEXT 12 HOURS");
  for (int i = 0; i < 12 && i < nHour; i++) {
    int x = 30 + i * 62;
    int h = hourP[i] * 2;
    gfx->fillRect(x, 360 - h, 40, h, hourP[i] >= 50 ? COL_AMB : COL_UP);
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setTextSize(2);
    char n[8];
    snprintf(n, sizeof(n), "%d", hourP[i]);
    gfx->setCursor(x, 370);
    gfx->print(n);
  }
  if (!nHour) {
    gfx->setTextSize(2);
    centre("rain waiting", 400, 200);
  }
  drawFoot();
}

int alertWrap(const char *s, int x, int y, int cols, int rows, int step) {
  char row[72];
  if (cols > 70) cols = 70;
  int used = 0;
  const char *p = s;
  while (*p && used < rows) {
    while (*p == ' ') p++;
    if (!*p) break;
    int n = 0;
    int cut = -1;
    while (p[n] && p[n] != '\n' && n < cols) {
      if (p[n] == ' ') cut = n;
      n++;
    }
    if (p[n] && p[n] != '\n' && cut > 0) n = cut;
    memcpy(row, p, n);
    row[n] = 0;
    gfx->setCursor(x, y + used * step);
    gfx->print(row);
    p += n;
    if (*p == '\n') p++;
    used++;
  }
  return y + used * step;
}

void drawAlert() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("ALERTS");
  int total = nWxAlert + nNearQuake;
  if (alertShowQuake && alertShow >= nNearQuake) {
    alertShowQuake = false;
    alertShow = 0;
  }
  if (!alertShowQuake && alertShow >= nWxAlert) {
    if (nNearQuake > 0) {
      alertShowQuake = true;
      alertShow = 0;
    } else alertShow = 0;
  }
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  if (!alertOk && !nearOk) {
    gfx->setCursor(16, 80);
    gfx->print("alerts waiting");
    drawFoot();
    return;
  }
  if (total == 0) {
    gfx->setCursor(16, 80);
    gfx->print("no weather alert and no quake within 75 miles");
    drawFoot();
    return;
  }
  bool cleared = alertShowQuake ? nearQuake[alertShow].cleared : wxAlerts[alertShow].cleared;
  gfx->fillRoundRect(560, 8, 110, 32, 8, cleared ? COL_CARD : COL_DN);
  gfx->drawRoundRect(560, 8, 110, 32, 8, COL_RIM);
  gfx->setTextColor(COL_TXT, cleared ? COL_CARD : COL_DN);
  gfx->setCursor(cleared ? 576 : 586, 16);
  gfx->print(cleared ? "CLEARED" : "CLEAR");
  if (total > 1) {
    gfx->fillRoundRect(680, 8, 104, 32, 8, COL_CARD);
    gfx->drawRoundRect(680, 8, 104, 32, 8, COL_RIM);
    gfx->setTextColor(COL_TXT, COL_CARD);
    gfx->setCursor(708, 16);
    gfx->print("NEXT");
  }
  char line[80];
  int y = 64;
  if (!alertShowQuake) {
    WxAlert &a = wxAlerts[alertShow];
    gfx->setTextColor(COL_DN, COL_BG);
    gfx->setTextSize(3);
    gfx->setCursor(16, y);
    strlcpy(line, a.event, 28);
    gfx->print(line);
    gfx->setTextSize(2);
    gfx->setTextColor(COL_TXT, COL_BG);
    y = 108;
    snprintf(line, sizeof(line), "Severity  %s", a.severity[0] ? a.severity : "not listed");
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 28;
    snprintf(line, sizeof(line), "Urgency  %s    Certainty  %s", a.urgency[0] ? a.urgency : "not listed",
             a.certainty[0] ? a.certainty : "not listed");
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 28;
    snprintf(line, sizeof(line), "Starts  %s    Ends  %s", a.onset[0] ? a.onset : "not listed",
             a.ends[0] ? a.ends : "not listed");
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 28;
    snprintf(line, sizeof(line), "From  %s", a.sender[0] ? a.sender : "National Weather Service");
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 28;
    gfx->setCursor(16, y);
    gfx->print("Area");
    y += 24;
    y = alertWrap(a.area[0] ? a.area : "not listed", 16, y, 64, 2, 22);
    y += 8;
    gfx->setTextColor(COL_HOT, COL_BG);
    gfx->setCursor(16, y);
    gfx->print("Facts");
    gfx->setTextColor(COL_TXT, COL_BG);
    y += 24;
    alertWrap(a.desc[0] ? a.desc : "no description listed", 16, y, 64, 6, 22);
  } else {
    NearQuake &q = nearQuake[alertShow];
    gfx->setTextColor(COL_DN, COL_BG);
    gfx->setTextSize(3);
    snprintf(line, sizeof(line), "Quake M%.1f", q.mag);
    gfx->setCursor(16, y);
    gfx->print(line);
    gfx->setTextSize(2);
    gfx->setTextColor(COL_TXT, COL_BG);
    y = 112;
    gfx->setCursor(16, y);
    gfx->print(q.place[0] ? q.place : "location not listed");
    y += 32;
    snprintf(line, sizeof(line), "Distance  %.0f miles from %s", q.miles, placeName);
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 28;
    snprintf(line, sizeof(line), "Time  %s", q.when[0] ? q.when : "not listed");
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 28;
    snprintf(line, sizeof(line), "Depth  %.1f miles", q.depth * 0.621371f);
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 28;
    snprintf(line, sizeof(line), "Position  %.3f, %.3f", q.lat, q.lon);
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 36;
    snprintf(line, sizeof(line), "Within 75 miles of %s", placeName);
    gfx->setTextColor(COL_AMB, COL_BG);
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 36;
    gfx->setTextColor(COL_TXT, COL_BG);
    snprintf(line, sizeof(line), "Nearby quakes  %d", nNearQuake);
    gfx->setCursor(16, y);
    gfx->print(line);
    y += 28;
    snprintf(line, sizeof(line), "Weather alerts  %d", nWxAlert);
    gfx->setCursor(16, y);
    gfx->print(line);
  }
  if (cleared) {
    gfx->setTextColor(COL_MUTE, COL_BG);
    gfx->setCursor(16, 408);
    gfx->print("Cleared from the alert banner");
  }
  drawFoot();
}

void drawSun() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("SUN");
  drawClock();
  drawSunArc(60, 70, 680, 300);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setCursor(16, 390);
  if (sunPolar == 1) gfx->print("The sun stays down now. These are the next rise and set.");
  else if (sunPolar == 2) gfx->print("The sun stays up now. These are the next rise and set.");
  else gfx->print("The mark follows the sun from rise to set at this place.");
  drawFoot();
}

void drawMoonPage() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("MOON");
  drawMoon(400, 200, 70);
  float p = moonPhase();
  const char *name = "new";
  if (p > 0.03f && p < 0.22f) name = "waxing crescent";
  else if (p < 0.28f) name = "first quarter";
  else if (p < 0.47f) name = "waxing gibbous";
  else if (p < 0.53f) name = "full";
  else if (p < 0.72f) name = "waning gibbous";
  else if (p < 0.78f) name = "last quarter";
  else if (p < 0.97f) name = "waning crescent";
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  centre(name, 400, 300);
  drawFoot();
}

void drawQuake() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("EARTHQUAKES");
  chip(520, 10, 120, 36, "USA", !quakeWorld);
  chip(652, 10, 130, 36, "WORLD", quakeWorld);
  chip(360, 10, 140, 36, "MAP", false);
  gfx->fillRect(0, 50, PW, 380, COL_BG);
  if (!quakeOk) {
    gfx->setTextSize(2);
    gfx->setTextColor(COL_MUTE, COL_BG);
    centre("loading usgs", 400, 200);
  } else if (!nQuake) {
    gfx->setTextSize(2);
    gfx->setTextColor(COL_MUTE, COL_BG);
    centre("none in this list", 400, 200);
  } else {
    for (int i = 0; i < nQuake && i < 8; i++) {
      int y = 60 + i * 44;
      gfx->setTextColor(quakes[i].mag >= 5 ? COL_AMB : COL_TXT, COL_BG);
      gfx->setTextSize(2);
      char line[72];
      snprintf(line, sizeof(line), "M%.1f  %s", quakes[i].mag, quakes[i].place);
      gfx->setCursor(16, y);
      gfx->print(line);
    }
  }
  drawFoot();
}

void pullWorld() {
  if (worldOk) return;
  if (!worldFb) worldFb = (uint16_t *)psAlloc((size_t)WORLD_W * WORLD_H * 2);
  if (!worldFb) return;
  uint8_t *buf = nullptr;
  int len = 0;
  if (!httpGetBin("https://server.arcgisonline.com/ArcGIS/rest/services/World_Imagery/MapServer/export?bbox=-180,-85,180,85&bboxSR=4326&imageSR=4326&size=480,227&format=jpg&f=image",
                  &buf, &len))
    return;
  worldOk = decodeJpg(buf, len, worldFb, 2, WORLD_W, WORLD_H);
  free(buf);
}

void drawStoredUsa(int x0, int y0, int w, int h) {
  if (qmapFb && qmapW > 0 && qmapH > 0) {
    gfx->drawMapBitmap(x0, y0, w, h, qmapFb, qmapW, qmapH);
    return;
  }
  const MapSlot *slot = storedBy("USA");
  if (!slot || !slot->jpg) return;
  uint8_t *jpg = (uint8_t *)psAlloc(slot->len);
  if (!jpg) return;
  memcpy(jpg, slot->jpg, slot->len);
  uint16_t jw = 0, jh = 0;
  takeJpg();
  if (TJpgDec.getJpgSize(&jw, &jh, jpg, slot->len) != 0 || jw < 8 || jh < 8) {
    jpgBusy = false;
    free(jpg);
    return;
  }
  int dw = (int)jw / 2;
  int dh = (int)jh / 2;
  if (dw < 4 || dh < 4) {
    dw = jw;
    dh = jh;
  }
  uint16_t *buf = (uint16_t *)psAlloc((size_t)dw * dh * 2);
  if (!buf) {
    jpgBusy = false;
    free(jpg);
    return;
  }
  for (int i = 0; i < dw * dh; i++) buf[i] = rgb(8, 20, 40);
  jpgW = dw;
  jpgH = dh;
  jpgDest = buf;
  mapStamp = 2;
  TJpgDec.setJpgScale(dw == (int)jw ? 1 : 2);
  TJpgDec.setCallback(jpgPlot);
  TJpgDec.setSwapBytes(false);
  if (TJpgDec.drawJpg(0, 0, jpg, slot->len) != 0) {
    TJpgDec.setSwapBytes(true);
    TJpgDec.drawJpg(0, 0, jpg, slot->len);
    TJpgDec.setSwapBytes(false);
  }
  TJpgDec.setJpgScale(1);
  jpgDest = nullptr;
  mapStamp = 0;
  jpgBusy = false;
  free(jpg);
  qmapFb = buf;
  qmapW = dw;
  qmapH = dh;
  gfx->drawMapBitmap(x0, y0, w, h, qmapFb, qmapW, qmapH);
}

void quakeDot(float lon, float lat, int *x, int *y) {
  if (quakeWorld) {
    *x = QMAP_X + (int)((lon + 180.0f) / 360.0f * QMAP_W);
    *y = QMAP_Y + (int)((WORLD_LAT - lat) / (2.0f * WORLD_LAT) * QMAP_H);
  } else {
    *x = QMAP_X + (int)((lon - MAP_USA_WEST) / (MAP_USA_EAST - MAP_USA_WEST) * QMAP_W);
    *y = QMAP_Y + (int)((MAP_USA_NORTH - lat) / (MAP_USA_NORTH - MAP_USA_SOUTH) * QMAP_H);
  }
}

bool quakeOnMap(float lon, float lat) {
  if (quakeWorld) return lon >= -180.0f && lon <= 180.0f && lat >= -WORLD_LAT && lat <= WORLD_LAT;
  return lon >= MAP_USA_WEST && lon <= MAP_USA_EAST && lat >= MAP_USA_SOUTH && lat <= MAP_USA_NORTH;
}

void restoreQuakePatch(int cx, int cy) {
  uint16_t *bg = quakeWorld ? worldFb : qmapFb;
  int bw = quakeWorld ? WORLD_W : qmapW;
  int bh = quakeWorld ? WORLD_H : qmapH;
  if (!bg || bw < 1 || bh < 1) return;
  static uint16_t patch[24 * 24];
  int left = cx - 12;
  int top = cy - 12;
  if (left < QMAP_X) left = QMAP_X;
  if (top < QMAP_Y) top = QMAP_Y;
  int pw = 24;
  int ph = 24;
  if (left + pw > QMAP_X + QMAP_W) pw = QMAP_X + QMAP_W - left;
  if (top + ph > QMAP_Y + QMAP_H) ph = QMAP_Y + QMAP_H - top;
  if (pw < 1 || ph < 1) return;
  for (int row = 0; row < ph; row++) {
    int sy = (top - QMAP_Y + row) * bh / QMAP_H;
    if (sy >= bh) sy = bh - 1;
    for (int col = 0; col < pw; col++) {
      int sx = (left - QMAP_X + col) * bw / QMAP_W;
      if (sx >= bw) sx = bw - 1;
      patch[row * pw + col] = bg[sy * bw + sx];
    }
  }
  gfx->draw16bitRGBBitmap(left, top, patch, pw, ph);
}

void drawQuakeDots() {
  for (int i = 0; i < nQuake; i++) {
    if (!quakeOnMap(quakes[i].lon, quakes[i].lat)) continue;
    int x, y;
    quakeDot(quakes[i].lon, quakes[i].lat, &x, &y);
    if (x >= QMAP_X + 4 && x < QMAP_X + QMAP_W - 4 && y >= QMAP_Y + 4 && y < QMAP_Y + QMAP_H - 4) {
      gfx->fillCircle(x, y, quakes[i].mag >= 5 ? 6 : 4, quakes[i].mag >= 5 ? COL_AMB : COL_HOT);
      if (i == quakePick) gfx->drawCircle(x, y, 10, COL_TXT);
    }
  }
  if (!quakeOnMap(placeLon, placeLat)) return;
  int px, py;
  quakeDot(placeLon, placeLat, &px, &py);
  gfx->fillCircle(px, py, 4, rgb(255, 70, 180));
}

void drawQuakeCaption() {
  gfx->fillRect(8, 372, 784, 28, COL_BG);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setCursor(16, 378);
  if (quakePick >= 0 && quakePick < nQuake) {
    char line[72];
    snprintf(line, sizeof(line), "M%.1f  %s", quakes[quakePick].mag, quakes[quakePick].place);
    gfx->print(line);
  } else {
    gfx->print("tap a dot");
  }
}

void showQuakePick() {
  for (int i = 0; i < nQuake; i++) {
    if (!quakeOnMap(quakes[i].lon, quakes[i].lat)) continue;
    int x, y;
    quakeDot(quakes[i].lon, quakes[i].lat, &x, &y);
    restoreQuakePatch(x, y);
  }
  if (quakeOnMap(placeLon, placeLat)) {
    int px, py;
    quakeDot(placeLon, placeLat, &px, &py);
    restoreQuakePatch(px, py);
  }
  drawQuakeDots();
  drawQuakeCaption();
}

void drawQMap() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print(quakeWorld ? "WORLD QUAKES" : "USA QUAKES");
  gfx->fillRect(QMAP_X, QMAP_Y, QMAP_W, QMAP_H, rgb(8, 20, 40));
  if (!quakeWorld) drawStoredUsa(QMAP_X, QMAP_Y, QMAP_W, QMAP_H);
  else if (worldOk && worldFb) gfx->drawMapBitmap(QMAP_X, QMAP_Y, QMAP_W, QMAP_H, worldFb, WORLD_W, WORLD_H);
  drawQuakeDots();
  drawQuakeCaption();
  drawFoot();
}

int issSkew = 0;
bool issSkewOk = false;
float issSkewLat = 0, issSkewLon = 0;
bool issSkewTried = false;
float issSkewTryLat = 0, issSkewTryLon = 0;
int issAlignPhase = 0;
int issAlignS = 0;
int issAlignBestS = 0;
double issAlignBest = 1e18;
time_t issAlignNow = 0;
float issAlignLat = 0, issAlignLon = 0;
time_t issPathAt = 0;
int issPathSkew = 0;
bool issPathSetOk = false;
char issView[3][48];
char issViewNext[3][48];
int nIssView = 0;
int issViewFound = 0;
time_t issViewAt = 0;
float issViewLat = 0, issViewLon = 0;
bool issViewBusy = false;
int issViewStep = 0;
bool issViewInPass = false;
time_t issViewStart = 0;
time_t issViewScanNow = 0;
time_t issViewFirstEnd = 0;
time_t issViewNextEnd = 0;

void issSun(time_t t, double *ra, double *dec) {
  double jd = 2440587.5 + (double)t / 86400.0;
  double T = (jd - 2451545.0) / 36525.0;
  double L = 280.460 + 36000.770 * T;
  double M = 357.528 + 35999.050 * T;
  double Mr = M * 0.01745329252;
  double lam = (L + 1.915 * sin(Mr) + 0.020 * sin(2 * Mr)) * 0.01745329252;
  double eps = (23.439 - 0.013 * T) * 0.01745329252;
  *ra = atan2(cos(eps) * sin(lam), cos(lam));
  *dec = asin(sin(eps) * sin(lam));
}

double issGmst(time_t t) {
  double jd = 2440587.5 + (double)t / 86400.0;
  double g = 280.46061837 + 360.98564736629 * (jd - 2451545.0);
  g = g - 360.0 * floor(g / 360.0);
  return g * 0.01745329252;
}

double issMiss(time_t when) {
  float la, lo, al;
  if (!craftPosAt(0, when, &la, &lo, &al)) return 1e18;
  double dlo = lo - issLon;
  while (dlo > 180) dlo -= 360;
  while (dlo < -180) dlo += 360;
  double dlat = la - issLat;
  return dlat * dlat + dlo * dlo;
}

void finishAlignIss() {
  if (issAlignBest > 4.0) {
    issSkewOk = false;
  } else {
    issSkew = issAlignBestS;
    issSkewLat = issAlignLat;
    issSkewLon = issAlignLon;
    issSkewOk = true;
  }
  issSkewTried = true;
  issSkewTryLat = issAlignLat;
  issSkewTryLon = issAlignLon;
  issAlignPhase = 0;
  needDraw = true;
}

void stepAlignIss() {
  if (!satOrbOk[0]) loadCraft(0);
  time_t now;
  if (!liveClock(&now) || !issOk || !satOrbOk[0]) return;
  if (issAlignPhase == 0) {
    if (issSkewOk && issSkewLat == issLat && issSkewLon == issLon) return;
    if (issSkewTried && issSkewTryLat == issLat && issSkewTryLon == issLon) return;
    issAlignNow = now;
    issAlignLat = issLat;
    issAlignLon = issLon;
    issAlignBest = 1e18;
    issAlignBestS = 0;
    issAlignS = -2800;
    issAlignPhase = 1;
  }
  if (issAlignLat != issLat || issAlignLon != issLon) {
    issAlignPhase = 0;
    return;
  }
  for (int n = 0; n < 12 && issAlignPhase; n++) {
    if (issAlignPhase == 1) {
      if (issAlignS > 2800) {
        issAlignPhase = issAlignBest > 4.0 ? 2 : 3;
        issAlignS = issAlignPhase == 2 ? -16 * 3600 : issAlignBestS - 20;
        continue;
      }
      double d = issMiss(issAlignNow + issAlignS);
      if (d < issAlignBest) {
        issAlignBest = d;
        issAlignBestS = issAlignS;
      }
      issAlignS += 15;
    } else if (issAlignPhase == 2) {
      if (issAlignS > 16 * 3600) {
        issAlignPhase = 3;
        issAlignS = issAlignBestS - 20;
        continue;
      }
      double d = issMiss(issAlignNow + issAlignS);
      if (d < issAlignBest) {
        issAlignBest = d;
        issAlignBestS = issAlignS;
      }
      issAlignS += 20;
    } else if (issAlignPhase == 3) {
      if (issAlignS > issAlignBestS + 20) {
        finishAlignIss();
        return;
      }
      double d = issMiss(issAlignNow + issAlignS);
      if (d < issAlignBest) {
        issAlignBest = d;
        issAlignBestS = issAlignS;
      }
      issAlignS += 1;
    }
  }
}

bool issViewNow(time_t t) {
  time_t at = t + issSkew;
  if (craftElAt(0, at) < 10) return false;
  double ra, dec;
  issSun(t, &ra, &dec);
  double gm = issGmst(t);
  double la1 = placeLat * 0.01745329252;
  double ha = gm + placeLon * 0.01745329252 - ra;
  double sunEl = asin(sin(la1) * sin(dec) + cos(la1) * cos(dec) * cos(ha)) * 57.2957795;
  if (sunEl > -6.0) return false;
  float la, lo, al;
  if (!craftPosAt(0, at, &la, &lo, &al)) return false;
  double slat = la * 0.01745329252;
  double sra = lo * 0.01745329252 + gm;
  double sx = cos(slat) * cos(sra);
  double sy = cos(slat) * sin(sra);
  double sz = sin(slat);
  double ux = cos(dec) * cos(ra);
  double uy = cos(dec) * sin(ra);
  double uz = sin(dec);
  double along = sx * ux + sy * uy + sz * uz;
  if (along >= 0) return true;
  double px = sx - along * ux, py = sy - along * uy, pz = sz - along * uz;
  double perp = sqrt(px * px + py * py + pz * pz) * (6371.0 + al);
  return perp > 6371.0;
}

void stepIssViews() {
  time_t now;
  if (!liveClock(&now) || !satOrbOk[0] || !issSkewOk) return;
  if (!issViewBusy) {
    bool samePlace = issViewLat == placeLat && issViewLon == placeLon;
    if (issViewAt && samePlace && nIssView > 0 && now < issViewFirstEnd) return;
    if (issViewAt && samePlace && nIssView == 0) return;
    if (!samePlace) nIssView = 0;
    issViewBusy = true;
    issViewStep = 0;
    issViewFound = 0;
    issViewInPass = false;
    issViewStart = 0;
    issViewScanNow = now;
    issViewNextEnd = 0;
    issViewLat = placeLat;
    issViewLon = placeLon;
  }
  for (int n = 0; n < 24 && issViewBusy && issViewStep < 5 * 24 * 60 && issViewFound < 3; n++) {
    time_t t = issViewScanNow + (time_t)issViewStep * 60;
    bool vis = issViewNow(t);
    if (vis && !issViewInPass) {
      issViewInPass = true;
      issViewStart = t;
    } else if (!vis && issViewInPass) {
      issViewInPass = false;
      int mins = (int)((t - issViewStart) / 60);
      if (mins >= 1) {
        struct tm ti;
        localtime_r(&issViewStart, &ti);
        int h = ti.tm_hour % 12;
        if (!h) h = 12;
        snprintf(issViewNext[issViewFound], sizeof(issViewNext[0]), "%d/%d  %d:%02d%s  %d min", ti.tm_mon + 1, ti.tm_mday, h, ti.tm_min,
                 ti.tm_hour < 12 ? "am" : "pm", mins);
        if (!issViewFound) issViewNextEnd = issViewStart + (time_t)mins * 60;
        issViewFound++;
      }
    }
    issViewStep++;
  }
  if (issViewBusy && (issViewStep >= 5 * 24 * 60 || issViewFound >= 3)) {
    nIssView = issViewFound;
    for (int i = 0; i < nIssView; i++) strlcpy(issView[i], issViewNext[i], sizeof(issView[0]));
    issViewFirstEnd = issViewNextEnd;
    issViewAt = issViewScanNow;
    issViewBusy = false;
    needDraw = true;
  }
}

bool issBeyondReach() {
  if (!satOrbOk[0]) return false;
  double alt = (issOk && issAlt > 200.0f) ? issAlt : 420.0;
  double radius = 6371.0 + alt;
  double elev = 10.0 * 0.01745329252;
  double reach = acos((6371.0 / radius) * cos(elev)) - elev;
  double limit = fabs(satInc[0]) + reach * 57.2957795;
  return fabs(placeLat) > limit;
}

void holdIssPath() {
  time_t now;
  if (!issOk || !liveClock(&now) || !satOrbOk[0] || satN[0] < 1) return;
  if (issAlignPhase) return;
  if (!issSkewTried && !issSkewOk) return;
  double period = 86400.0 / satN[0];
  time_t span = (time_t)period;
  if (span < 1) return;
  if (!issPathAt || now + issPathSkew < issPathAt) {
    issPathAt = now + issSkew;
    issPathSkew = issSkew;
    issPathSetOk = issSkewOk;
    return;
  }
  time_t orbitNow = now + issPathSkew;
  while (orbitNow >= issPathAt + span) {
    issPathAt += span;
    issPathSkew = issSkew;
    issPathSetOk = issSkewOk;
    orbitNow = now + issPathSkew;
  }
}

void drawIssTrack(int x0, int y0, int w, int h) {
  if (!issPathAt || !satOrbOk[0] || satN[0] < 1) return;
  double period = 86400.0 / satN[0];
  int px = -999, py = -999;
  uint16_t col = rgb(255, 96, 80);
  for (int i = 0; i <= 96; i++) {
    float la, lo, al;
    time_t t = issPathAt + (time_t)(period * i / 96.0);
    if (!craftPosAt(0, t, &la, &lo, &al)) break;
    int x = x0 + (int)((lo + 180.0f) / 360.0f * w);
    int y = y0 + (int)((WORLD_LAT - la) / (2.0f * WORLD_LAT) * h);
    if (px > -900 && abs(x - px) < w / 2) {
      gfx->drawLine(px, py, x, y, col);
      gfx->drawLine(px, py + 1, x, y + 1, col);
    }
    px = x;
    py = y;
  }
}

void drawIss() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("ISS");
  int x0 = QMAP_X, y0 = QMAP_Y, w = QMAP_W, h = 250;
  if (worldOk && worldFb) gfx->drawMapBitmap(x0, y0, w, h, worldFb, WORLD_W, WORLD_H);
  else gfx->fillRect(x0, y0, w, h, rgb(8, 20, 40));
  if (!satOrbOk[0]) loadCraft(0);
  holdIssPath();
  if (issOk && issPathAt && satOrbOk[0]) drawIssTrack(x0, y0, w, h);
  if (placeSet) {
    int hx = x0 + (int)((placeLon + 180.0f) / 360.0f * w);
    int hy = y0 + (int)((WORLD_LAT - placeLat) / (2.0f * WORLD_LAT) * h);
    if (hx >= x0 && hx < x0 + w && hy >= y0 && hy < y0 + h) gfx->fillCircle(hx, hy, 4, COL_TXT);
  }
  float showLat = issLat;
  float showLon = issLon;
  float showAlt = issAlt;
  if (issOk) {
    time_t markAt;
    if (issPathAt && liveClock(&markAt) && satOrbOk[0]) {
      float la, lo, al;
      time_t at = markAt + issPathSkew;
      if (at < issPathAt) at = issPathAt;
      if (craftPosAt(0, at, &la, &lo, &al)) {
        showLat = la;
        showLon = lo;
        showAlt = al;
      }
    }
    int x = x0 + (int)((showLon + 180.0f) / 360.0f * w);
    int y = y0 + (int)((WORLD_LAT - showLat) / (2.0f * WORLD_LAT) * h);
    if (x >= x0 && x < x0 + w && y >= y0 && y < y0 + h) {
      gfx->fillRect(x - 16, y - 4, 12, 8, COL_HOT);
      gfx->fillRect(x + 4, y - 4, 12, 8, COL_HOT);
      gfx->fillRect(x - 4, y - 8, 8, 16, COL_TXT);
    }
  }
  gfx->fillRect(0, 296, PW, 136, COL_BG);
  gfx->setTextSize(2);
  if (issOk) {
    char line[48];
    snprintf(line, sizeof(line), "%.1f  %.1f   %.0f km", showLat, showLon, showAlt);
    gfx->setTextColor(COL_TXT, COL_BG);
    gfx->setCursor(16, 302);
    gfx->print(line);
  } else {
    gfx->setTextColor(COL_MUTE, COL_BG);
    gfx->setCursor(16, 302);
    gfx->print("waiting for ISS");
  }
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setCursor(16, 328);
  gfx->print("VIEWING");
  gfx->setTextColor(COL_TXT, COL_BG);
  if (issBeyondReach()) {
    gfx->setCursor(140, 328);
    gfx->print("not viewable from this location");
  } else if (nIssView) {
    for (int i = 0; i < nIssView; i++) {
      gfx->setCursor(16, 354 + i * 24);
      gfx->print(issView[i]);
    }
  } else if (!issSkewOk || issViewBusy) {
    gfx->setCursor(140, 328);
    gfx->print("waiting for ISS");
  } else {
    gfx->setCursor(140, 328);
    gfx->print("no view in the next days");
  }
  drawFoot();
}

void drawLaunch() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("LAUNCHES");
  gfx->setTextSize(2);
  gfx->fillRect(220, 192, 360, 28, COL_BG);
  if (!launchOk) centre("launches waiting", 400, 200);
  for (int i = 0; i < nLaunch; i++) {
    int y = 64 + i * 84;
    if (fullPaint) gfx->fillRoundRect(16, y, 768, 74, 8, COL_CARD);
    gfx->setTextColor(COL_TXT, COL_CARD);
    gfx->setCursor(28, y + 10);
    gfx->print(launchName[i]);
    gfx->setTextColor(COL_MUTE, COL_CARD);
    gfx->setCursor(28, y + 38);
    gfx->print(launchWhen[i]);
    if (launchSite[i][0]) {
      gfx->setCursor(28, y + 54);
      gfx->print(launchSite[i]);
    }
  }
  drawFoot();
}

float starAlt(float raHours, float decDeg) {
  time_t now;
  if (!liveClock(&now)) return -90;
  double d = (double)now / 86400.0 - 10957.5;
  double gmst = 18.697374558 + 24.06570982441908 * d;
  gmst = gmst - 24.0 * floor(gmst / 24.0);
  double lst = gmst + placeLon / 15.0;
  double ha = (lst - raHours) * 15.0 * 0.01745329252;
  double dec = decDeg * 0.01745329252;
  double lat = placeLat * 0.01745329252;
  double s = sin(lat) * sin(dec) + cos(lat) * cos(dec) * cos(ha);
  if (s > 1) s = 1;
  if (s < -1) s = -1;
  return (float)(asin(s) * 57.2957795);
}

void drawNight() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("NIGHT SKY");
  drawClock();
  int cx = 280, cy = 250, R = 160;
  gfx->drawCircle(cx, cy, R, COL_RIM);
  int nStar = (int)(sizeof(STARS) / sizeof(STARS[0]));
  int nName = (int)(sizeof(STAR_NAME) / sizeof(STAR_NAME[0]));
  int shown = 0;
  for (int i = 0; i < nStar; i++) {
    if (STARS[i].mag > 40) continue;
    float raH = STARS[i].ra / 100.0f;
    float decD = STARS[i].dec / 10.0f;
    float alt = starAlt(raH, decD);
    if (alt < 5) continue;
    time_t nowt = 0;
    liveClock(&nowt);
    double d = (2440587.5 + (double)nowt / 86400.0) - 2451545.0;
    double lst = fmod(280.46061837 + 360.98564736629 * d + placeLon, 360.0);
    if (lst < 0) lst += 360.0;
    double ha = (lst - raH * 15.0) * 0.01745329252;
    double dec = decD * 0.01745329252;
    double lat = placeLat * 0.01745329252;
    double az = atan2(-sin(ha) * cos(dec), sin(dec) * cos(lat) - cos(dec) * sin(lat) * cos(ha));
    float rr = (90.0f - alt) / 90.0f * (float)(R - 8);
    int px = cx + (int)(sin(az) * rr);
    int py = cy - (int)(cos(az) * rr);
    gfx->fillCircle(px, py, STARS[i].mag <= 15 ? 2 : 1, rgb(236, 230, 210));
    int nm = STARS[i].name;
    if (nm >= 0 && nm < nName && STARS[i].mag <= 15 && shown < 8) {
      gfx->setTextColor(COL_TXT, COL_BG);
      gfx->setTextSize(1);
      gfx->setCursor(px + 4, py - 6);
      gfx->print(STAR_NAME[nm].n);
      shown++;
    }
  }
  if (!liveClock(nullptr)) {
    gfx->setTextColor(COL_MUTE, COL_BG);
    gfx->setTextSize(2);
    centre("waiting for the clock", 400, 250);
  }
  drawMoon(700, 360, 24);
  drawFoot();
}

void drawSky() {
  clearPage();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(16, 12);
  gfx->print("SKY");
  chip(40, 70, 340, 70, "CLOCK", false);
  chip(420, 70, 340, 70, "SUN", false);
  chip(40, 154, 340, 70, "LAUNCHES", false);
  chip(420, 154, 340, 70, "MOON", false);
  chip(40, 238, 340, 70, "ISS", false);
  chip(420, 238, 340, 70, "QUAKES", false);
  chip(40, 322, 230, 70, "NIGHT SKY", false);
  chip(280, 322, 230, 70, "ROCKS", false);
  chip(520, 322, 240, 70, "SATELLITES", false);
  drawFoot();
}

void drawTide() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("TIDES");
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  if (!tideOn) centre("tides are off in SET", 400, 200);
  else if (!tideOk) centre(tideId[0] ? "tide times waiting" : "no tide station within 100 miles", 400, 200);
  else {
    gfx->setCursor(16, 60);
    gfx->print(tideName);
    for (int i = 0; i < nTides; i++) {
      gfx->setCursor(16, 110 + i * 50);
      gfx->print(tides[i].line);
    }
  }
  drawFoot();
}

void drawAir() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("AIR");
  gfx->setTextSize(4);
  gfx->setTextColor(COL_TXT, COL_BG);
  char line[24];
  if (aqi >= 0) snprintf(line, sizeof(line), "AQI %d", aqi);
  else strlcpy(line, "waiting", sizeof(line));
  centre(line, 400, 200);
  drawFoot();
}

void drawLight() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("LIGHTNING");
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  char line[48];
  if (!strikeOk) centre("lightning waiting", 400, 200);
  else {
    snprintf(line, sizeof(line), "%d strikes within 25 miles", strikeCnt);
    centre(line, 400, 180);
    if (strikeNearMi >= 0) {
      snprintf(line, sizeof(line), "nearest %d miles", strikeNearMi);
      centre(line, 400, 220);
    }
  }
  drawFoot();
}

void drawClockPage() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("CLOCK");
  time_t now;
  auto centreClock = [](const char *s, int y, int size) {
    int n = (int)strlen(s);
    int scale = (size * LCD_H + (PH / 2)) / PH;
    if (scale < 1) scale = 1;
    int ink = n > 0 ? (n * 6 - 1) * scale : 0;
    int phys = (LCD_W - ink) / 2;
    int x = (phys * PW + (LCD_W / 2)) / LCD_W;
    if (x < 0) x = 0;
    while (x > 0 && gfx->sx(x) > phys) x--;
    while (x + 1 < PW && gfx->sx(x + 1) <= phys) x++;
    int h = (8 * scale * PH + LCD_H - 1) / LCD_H;
    int right = ((phys + ink) * PW + LCD_W - 1) / LCD_W;
    if (x > 0) gfx->fillRect(0, y, x, h, COL_BG);
    if (right < PW) gfx->fillRect(right, y, PW - right, h, COL_BG);
    gfx->setCursor(x, y);
    gfx->print(s);
  };
  gfx->setTextSize(6);
  gfx->setTextColor(COL_TXT, COL_BG);
  if (liveClock(&now)) {
    struct tm t;
    localtime_r(&now, &t);
    char line[24];
    snprintf(line, sizeof(line), "%d:%02d", t.tm_hour % 12 ? t.tm_hour % 12 : 12, t.tm_min);
    centreClock(line, 160, 6);
    gfx->setTextSize(3);
    snprintf(line, sizeof(line), "%d/%d/%d", t.tm_mon + 1, t.tm_mday, t.tm_year + 1900);
    centreClock(line, 250, 3);
  } else {
    centreClock("--:--", 180, 6);
  }
  char sun[32];
  sunLabels();
  gfx->setTextSize(3);
  gfx->setTextColor(COL_AMB, COL_BG);
  snprintf(sun, sizeof(sun), "SUN UP %s", sunUpShow);
  gfx->setCursor(40, 340);
  gfx->print(sun);
  snprintf(sun, sizeof(sun), "SUN DOWN %s", sunDownShow);
  gfx->setCursor(430, 340);
  gfx->print(sun);
  drawFoot();
}

void drawMore() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("MORE");
  chip(40, 80, 340, 70, "PLACE", false);
  chip(420, 80, 340, 70, "WIFI", false);
  chip(40, 170, 340, 70, "STATE", false);
  chip(420, 170, 340, 70, "TIDES", false);
  chip(40, 260, 340, 70, "LIGHTNING", false);
  chip(420, 260, 340, 70, "HOURS", false);
  chip(40, 350, 340, 70, "WEEK", false);
  chip(420, 350, 160, 70, "ALERTS", false);
  chip(600, 350, 160, 70, "PLANES", false);
  drawFoot();
}

void drawPlace() {
  clearPage();
  drawBack();
  chip(656, 4, 132, 32, "CLEAR", false);
  const char *head = keyFocus == 3 ? "MAP NAME" : "PLACE";
  int qx = 140 + (int)strlen(head) * 12 + 12;
  gfx->fillRect(136, 8, 512, 28, COL_BG);
  gfx->fillRect(8, 36, 640, 18, COL_BG);
  gfx->fillRect(8, 52, 784, 176, COL_BG);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  gfx->setCursor(140, 12);
  gfx->print(head);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setCursor(qx, 12);
  if (!findFromNet) fillLocalHits();
  const char *shown = placeQuery[0] ? placeQuery : "type a city";
  int room = (648 - qx) / 12;
  if (room < 1) room = 1;
  char clip[48];
  strlcpy(clip, shown, sizeof(clip));
  if ((int)strlen(clip) > room) clip[room] = 0;
  gfx->print(clip);
  gfx->setTextColor(COL_MUTE, COL_BG);
  gfx->setCursor(12, 40);
  gfx->print(placeState);
  gfx->setCursor(280, 40);
  gfx->print(placeMsg);
  for (int i = 0; i < nHits; i++) {
    gfx->fillRoundRect(12, 56 + i * 44, 776, 40, 6, COL_CARD);
    gfx->setTextColor(COL_TXT, COL_CARD);
    gfx->setCursor(20, 66 + i * 44);
    char shortn[62];
    strlcpy(shortn, hitName[i], sizeof(shortn));
    gfx->print(shortn);
  }
  drawKeys();
  drawFoot();
}

void drawWifi() {
  clearPage();
  drawBack();
  chip(656, 4, 132, 32, "CLEAR", false);
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(2);
  gfx->setCursor(140, 12);
  gfx->print(keyFocus == 2 ? "PASSWORD" : "WIFI NAME");
  gfx->setTextColor(COL_TXT, COL_BG);
  int qx = keyFocus == 2 ? 248 : 260;
  gfx->fillRect(qx, 12, 656 - qx, 16, COL_BG);
  gfx->setCursor(qx, 12);
  const char *shown = keyFocus == 2 ? wifiPass : wifiSsid;
  int room = (648 - qx) / 12;
  if (room < 1) room = 1;
  char clip[65];
  strlcpy(clip, shown, sizeof(clip));
  if ((int)strlen(clip) > room) {
    int skip = (int)strlen(clip) - room;
    memmove(clip, clip + skip, strlen(clip + skip) + 1);
  }
  gfx->print(clip);
  gfx->setTextColor(COL_MUTE, COL_BG);
  gfx->setCursor(140, 40);
  gfx->print(wifiMsg[0] ? wifiMsg : "2.4 GHz only");
  chip(12, 64, 160, 36, "NAME", keyFocus != 2);
  chip(184, 64, 160, 36, "PASS", keyFocus == 2);
  chip(356, 64, 160, 36, "SCAN", false);
  if (wifiListOn && nWifiNet > 0) {
    if (nWifiNet > 8) {
      chip(530, 64, 120, 36, "UP", false);
      chip(660, 64, 120, 36, "DOWN", false);
    }
    for (int i = 0; i < 8; i++) {
      int idx = wifiListTop + i;
      if (idx >= nWifiNet) break;
      gfx->fillRoundRect(12, 112 + i * 40, 776, 36, 6, COL_CARD);
      gfx->drawRoundRect(12, 112 + i * 40, 776, 36, 6, COL_RIM);
      gfx->setTextColor(COL_TXT, COL_CARD);
      gfx->setTextSize(2);
      gfx->setCursor(24, 120 + i * 40);
      gfx->print(wifiNet[idx]);
    }
    drawFoot();
    return;
  }
  drawKeys();
  drawFoot();
}

char updMsg[48] = "";
int updPct = -1;
bool updBusy = false;
bool sdOk = false;

void updShow(const char *s) {
  strlcpy(updMsg, s ? s : "", sizeof(updMsg));
  gfx->fillRect(16, 250, 760, 80, COL_BG);
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setCursor(16, 252);
  gfx->print(updMsg);
  if (updPct >= 0) {
    gfx->drawRect(16, 286, 500, 18, COL_RIM);
    int w = 496 * updPct / 100;
    if (w > 0) gfx->fillRect(18, 288, w, 14, COL_HOT);
  }
}

bool sdMount() {
  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  pinMode(TOUCH_CS, OUTPUT);
  digitalWrite(TOUCH_CS, HIGH);
  SPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  sdOk = SD.begin(SD_CS, SPI, 10000000);
  if (!sdOk) sdOk = SD.begin(SD_CS, SPI, 4000000);
  if (!sdOk) sdOk = SD.begin(SD_CS, SPI, 1000000);
  return sdOk;
}

void sdDrop() {
  if (sdOk) SD.end();
  sdOk = false;
  SPI.begin(TOUCH_SCK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
}

bool updSlotOk() {
  return esp_ota_get_next_update_partition(NULL) != nullptr;
}

void updFinish(bool ok) {
  if (ok) {
    updPct = 100;
    updShow("done  restarting");
    delay(600);
    ESP.restart();
  }
  Update.abort();
  updBusy = false;
}

int usbMode = 0;

void updFromSd() {
  if (updBusy) return;
  if (usbMode) usbStop(nullptr);
  updBusy = true;
  uint32_t wait0 = millis();
  while (netBusy && millis() - wait0 < 20000) delay(20);
  updPct = 0;
  if (!updSlotOk()) {
    updBusy = false;
    updShow("no update slot");
    return;
  }
  updShow("reading SD");
  if (!sdMount()) {
    updBusy = false;
    updShow("no SD card");
    return;
  }
  File f = SD.open("/CTWX.BIN", FILE_READ);
  if (!f) f = SD.open("/ctwx.bin", FILE_READ);
  if (!f) {
    sdDrop();
    updBusy = false;
    updShow("put CTWX.BIN on the SD card");
    return;
  }
  size_t sz = f.size();
  const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
  if (sz < 100000 || (slot && sz > slot->size)) {
    f.close();
    sdDrop();
    updBusy = false;
    updShow("CTWX.BIN is the wrong size");
    return;
  }
  if (!Update.begin(sz)) {
    f.close();
    sdDrop();
    updBusy = false;
    updShow("flash begin fail");
    return;
  }
  uint8_t *buf = (uint8_t *)psAlloc(4096);
  if (!buf) {
    f.close();
    sdDrop();
    updFinish(false);
    updShow("no memory");
    return;
  }
  updShow("updating from SD  do not unplug");
  size_t got = 0;
  bool ok = true;
  while (got < sz) {
    int n = f.read(buf, 4096);
    if (n <= 0) {
      ok = false;
      break;
    }
    if (got == 0 && buf[0] != 0xE9) {
      ok = false;
      updShow("not a firmware file");
      break;
    }
    if (Update.write(buf, (size_t)n) != (size_t)n) {
      ok = false;
      break;
    }
    got += (size_t)n;
    int pct = (int)(got * 100 / sz);
    if (pct != updPct) {
      updPct = pct;
      updShow("updating from SD  do not unplug");
    }
  }
  free(buf);
  f.close();
  sdDrop();
  if (ok && got == sz && Update.end(true)) {
    updFinish(true);
    return;
  }
  updFinish(false);
  if (!updMsg[0] || strncmp(updMsg, "not a firmware", 14) != 0) updShow("SD update failed");
}

char usbLine[40];
int usbLn = 0;
bool usbOnZero = false;
uint32_t usbAt = 0;
uint32_t usbIdle = 0;
long usbSz = 0;
long usbGot = 0;
uint8_t *usbBuf = nullptr;

void usbSay(const char *s) {
  Serial.println(s);
  Serial0.println(s);
}

void usbStop(const char *msg) {
  if (usbMode == 2) {
    usbSay("CTWX BAD");
    Update.abort();
  }
  if (usbBuf) free(usbBuf);
  usbBuf = nullptr;
  usbMode = 0;
  usbLn = 0;
  updBusy = false;
  if (msg && page == PG_UPDATE) updShow(msg);
}

void updFromUsb() {
  if (updBusy) return;
  updPct = -1;
  if (!updSlotOk()) {
    updShow("no update slot");
    return;
  }
  Serial0.begin(115200);
  int drain = 0;
  while (Serial.available() && drain < 256) {
    Serial.read();
    drain++;
  }
  drain = 0;
  while (Serial0.available() && drain < 256) {
    Serial0.read();
    drain++;
  }
  usbMode = 1;
  usbLn = 0;
  usbOnZero = false;
  usbAt = millis();
  usbSay("CTWX WAIT");
  updShow("waiting for USB  8 sec");
}

void pollUsbUpdate() {
  if (!usbMode) return;
  if (page != PG_UPDATE) {
    usbStop(nullptr);
    return;
  }
  if (usbMode == 1) {
    if (millis() - usbAt > 8000) {
      usbStop("no USB update");
      return;
    }
    int n = 0;
    while (n < 64 && (Serial.available() || Serial0.available())) {
      int c;
      if (Serial.available()) c = Serial.read();
      else {
        usbOnZero = true;
        c = Serial0.read();
      }
      n++;
      if (c < 0) break;
      if (c == '\n') {
        usbLine[usbLn] = 0;
        if (strncmp(usbLine, "CTWXUPD ", 8) != 0) {
          usbStop("no USB update");
          return;
        }
        usbSz = atol(usbLine + 8);
        const esp_partition_t *slot = esp_ota_get_next_update_partition(NULL);
        if (usbSz < 100000 || (slot && (size_t)usbSz > slot->size)) {
          usbSay("CTWX BAD");
          usbStop("USB firmware is the wrong size");
          return;
        }
        if (!Update.begin((size_t)usbSz)) {
          usbSay("CTWX BAD");
          usbStop("flash begin fail");
          return;
        }
        usbBuf = (uint8_t *)psAlloc(1024);
        if (!usbBuf) {
          Update.abort();
          usbSay("CTWX BAD");
          usbStop("no memory");
          return;
        }
        usbGot = 0;
        usbMode = 2;
        updBusy = true;
        updPct = 0;
        usbIdle = millis();
        usbSay("CTWX READY");
        updShow("updating from USB  do not unplug");
        return;
      }
      if (c != '\r' && usbLn < (int)sizeof(usbLine) - 1) usbLine[usbLn++] = (char)c;
    }
    return;
  }
  if (usbMode == 2) {
    int n = usbOnZero ? Serial0.available() : Serial.available();
    if (n <= 0) {
      if (millis() - usbIdle > 8000) usbStop("USB update failed");
      return;
    }
    if (n > 1024) n = 1024;
    if (usbGot + n > usbSz) n = (int)(usbSz - usbGot);
    n = (int)(usbOnZero ? Serial0.readBytes(usbBuf, (size_t)n) : Serial.readBytes(usbBuf, (size_t)n));
    if (n <= 0) return;
    if (usbGot == 0 && usbBuf[0] != 0xE9) {
      usbStop("not a firmware file");
      return;
    }
    if (Update.write(usbBuf, (size_t)n) != (size_t)n) {
      usbStop("USB update failed");
      return;
    }
    usbGot += n;
    usbIdle = millis();
    if (usbOnZero) Serial0.write((uint8_t)'K');
    else Serial.write((uint8_t)'K');
    int pct = (int)(usbGot * 100 / usbSz);
    if (pct != updPct) {
      updPct = pct;
      updShow("updating from USB  do not unplug");
    }
    if (usbGot >= usbSz) {
      free(usbBuf);
      usbBuf = nullptr;
      if (Update.end(true)) {
        usbMode = 0;
        usbSay("CTWX OK");
        updFinish(true);
        return;
      }
      usbMode = 0;
      usbSay("CTWX BAD");
      updBusy = false;
      updShow("USB update failed");
    }
  }
}

void drawUpdate() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("UPDATE");
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setCursor(16, 64);
  gfx->print("SD card: copy CTWX.BIN onto the card");
  gfx->setCursor(16, 92);
  gfx->print("USB: send CTWX.BIN from the computer");
  chip(16, 140, 220, 52, "SD UPDATE", false);
  chip(260, 140, 220, 52, "USB UPDATE", false);
  updShow(updMsg[0] ? updMsg : "choose SD or USB");
  drawFoot();
}

void drawSet() {
  clearPage();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(16, 12);
  gfx->print("SETTINGS");
  gfx->setTextSize(2);
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setCursor(16, 60);
  gfx->print("Main map");
  chip(16, 88, 200, 48, "STATE", viewState && !viewUsa);
  chip(228, 88, 180, 48, "THIS TOWN", !viewState && !viewUsa);
  chip(420, 88, 200, 48, "AMERICA", viewUsa);
  chip(632, 88, 150, 48, "MAP NAME", false);
  gfx->setCursor(16, 156);
  gfx->print("Units and lamp");
  chip(16, 184, 66, 44, "F", !useC);
  chip(90, 184, 66, 44, "C", useC);
  chip(168, 184, 120, 44, "DIM", blLevel == 0);
  chip(300, 184, 120, 44, "MID", blLevel == 1);
  chip(432, 184, 140, 44, "BRIGHT", blLevel == 2);
  chip(16, 248, 200, 44, tideOn ? "TIDES ON" : "TIDES OFF", tideOn);
  chip(232, 248, 200, 44, "CHANGE STATE", false);
  chip(448, 248, 200, 44, "CHANGE TOWN", false);
  gfx->setTextColor(COL_MUTE, COL_BG);
  gfx->setCursor(16, 316);
  gfx->print(placeName);
  gfx->setCursor(16, 344);
  gfx->print(placeState);
  gfx->setCursor(16, 380);
  gfx->print("Zoom stays with the view you chose. State zoom and town zoom are separate.");
  chip(448, 316, 200, 44, "UPDATE", false);
  chip(16, 396, 240, 36, "FACTORY RESET", false);
  drawFoot();
}

void drawState() {
  clearPage();
  drawBack();
  gfx->setTextColor(COL_HOT, COL_BG);
  gfx->setTextSize(3);
  gfx->setCursor(140, 12);
  gfx->print("STATE");
  chip(620, 10, 70, 36, "UP", false);
  chip(700, 10, 80, 36, "DOWN", false);
  for (int i = 0; i < 8; i++) {
    int idx = stateTop + i;
    if (idx >= NSTATE) break;
    chip(16, 60 + i * 44, 768, 40, STATES[idx].name, idx == stateIndex);
  }
  drawFoot();
}

void drawPage() {
  bool pageChanged = shownPage >= 0 && page != shownPage;
  if (page == PG_MAIN) drawMain();
  else if (page == PG_HOME) drawHome();
  else if (page == PG_HOURS) drawHours();
  else if (page == PG_WEEK) drawWeek();
  else if (page == PG_RAIN) drawRain();
  else if (page == PG_ALERT) drawAlert();
  else if (page == PG_SUN) drawSun();
  else if (page == PG_MOON) drawMoonPage();
  else if (page == PG_QUAKE) drawQuake();
  else if (page == PG_QMAP) drawQMap();
  else if (page == PG_ISS) drawIss();
  else if (page == PG_LAUNCH) drawLaunch();
  else if (page == PG_SKY) drawSky();
  else if (page == PG_NIGHT) drawNight();
  else if (page == PG_PLANES) drawPlanes();
  else if (page == PG_ROCKS) drawRocks();
  else if (page == PG_SATS) drawSats();
  else if (page == PG_CLOCK) drawClockPage();
  else if (page == PG_TIDE) drawTide();
  else if (page == PG_AIR) drawAir();
  else if (page == PG_LIGHT) drawLight();
  else if (page == PG_PLACE) drawPlace();
  else if (page == PG_WIFI) drawWifi();
  else if (page == PG_SET) drawSet();
  else if (page == PG_UPDATE) drawUpdate();
  else if (page == PG_STATE) drawState();
  else drawMore();
  needDraw = false;
  fullPaint = false;
  shownPage = page;
  if (pageChanged) settlePanel();
}

void useHit(int i) {
  char city[40];
  strlcpy(city, hitName[i], sizeof(city));
  char *comma = strchr(city, ',');
  if (comma) *comma = 0;
  strlcpy(placeName, city, sizeof(placeName));
  placeLat = hitLat[i];
  placeLon = hitLon[i];
  strlcpy(placeState, hitState[i], sizeof(placeState));
  applyStateFromPlace();
  placeSet = true;
  savePrefs();
  placeDataStale();
  openPage(PG_MAIN);
  needDraw = true;
}

void useTown(int i) {
  strlcpy(placeName, TOWNS[i].name, sizeof(placeName));
  placeLat = TOWNS[i].lat;
  placeLon = TOWNS[i].lon;
  int s = stateByName(TOWNS[i].st);
  if (s >= 0) {
    stateIndex = s;
    strlcpy(placeState, STATES[s].name, sizeof(placeState));
  }
  placeSet = true;
  savePrefs();
  placeDataStale();
  needDraw = true;
}

int tapTown(int x, int y) {
  if (!mapOk) return -1;
  int mx = 0, my = MAP_Y;
  int used = 0;
  for (int pass = 0; pass < 2; pass++) {
    if (viewUsa && pass) break;
    for (int i = 0; i < NTOWN; i++) {
      bool mine = !strcmp(TOWNS[i].st, STATES[stateIndex].abbr);
      if (!viewUsa && pass == 0 && !mine) continue;
      if (!viewUsa && pass == 1 && mine) continue;
      if (!townOnMap(i)) continue;
      int tx = mx + mapX(TOWNS[i].lon);
      int ty = my + mapY(TOWNS[i].lat);
      char lab[48];
      townLabel(i, lab, sizeof(lab));
      int nw = (int)strlen(lab) * 6;
      if (inRect(x, y, tx - 10, ty - 12, nw + 20, 24)) return i;
      if (++used >= (viewUsa ? 28 : 20)) return -1;
    }
  }
  return -1;
}

void onKey(int i) {
  char *dest = placeQuery;
  int cap = (int)sizeof(placeQuery);
  if (page == PG_WIFI) {
    dest = keyFocus == 2 ? wifiPass : wifiSsid;
    cap = keyFocus == 2 ? (int)sizeof(wifiPass) : (int)sizeof(wifiSsid);
  }
  int code = keyCode[i];
  if (code == 0) typeChar(dest, cap, keyCh[i]);
  else if (code == 1) typeDel(dest);
  else if (code == 2) typeChar(dest, cap, ' ');
  else   if (code == 3) {
    caps = !caps;
    fullPaint = true;
  } else if (code == 4) {
    symbols = !symbols;
    fullPaint = true;
  }
  else if (code == 5) {
    if (page == PG_WIFI) {
      if (!wifiSsid[0]) {
        strlcpy(wifiMsg, "type a network name", sizeof(wifiMsg));
      } else {
        savePrefs();
        ESP.restart();
      }
    } else if (keyFocus == 3) {
      strlcpy(locName, placeQuery, sizeof(locName));
      savePrefs();
      openPage(PG_MAIN);
    } else if (placeQuery[0]) {
      findFromNet = true;
      strlcpy(placeMsg, "searching", sizeof(placeMsg));
      wantFind = true;
    }
  } else if (page == PG_PLACE && (code == 0 || code == 1 || code == 2)) {
    findFromNet = false;
  }
  needDraw = true;
  if (code != 3 && code != 4 && code != 5) fullPaint = false;
}

void zoomBy(int dir) {
  if (viewUsa || viewState) {
    stateZoom += dir;
    if (stateZoom < -1) stateZoom = -1;
    if (stateZoom > 5) stateZoom = 5;
  } else {
    townZoom += dir;
    if (townZoom < -1) townZoom = -1;
    if (townZoom > 5) townZoom = 5;
  }
  mapGen++;
  lastMap = 0;
  nStorm = 0;
  stormNext = 0;
  for (int i = 0; i < NFRAME; i++) stormHave[i] = false;
  if (!mapBusy && !storedPainting && !jpgBusy) {
    mapOk = false;
    storedTried = false;
    zoomPending = false;
    paintStored();
  } else {
    zoomPending = true;
  }
  savePrefs();
  needDraw = true;
}

void onTap(int x, int y) {
  fullPaint = true;
  if (page == PG_PLACE || (page == PG_WIFI && !wifiListOn)) {
    int k = hitKey(x, y);
    if (k >= 0) {
      onKey(k);
      return;
    }
  }
  if (innerPage() && inRect(x, y, 8, 8, 120, 32)) {
    if (page == PG_UPDATE && usbMode) usbStop(nullptr);
    page = cameFrom;
    if (page == shownPage) page = wifiOk ? PG_HOME : PG_WIFI;
    keyFocus = 0;
    wifiListOn = false;
    needDraw = true;
    return;
  }
  if ((page == PG_PLACE || page == PG_WIFI) && inRect(x, y, 656, 4, 132, 32)) {
    if (page == PG_PLACE) {
      placeQuery[0] = 0;
      findFromNet = false;
      nHits = 0;
      placeMsg[0] = 0;
    }
    else if (keyFocus == 2) wifiPass[0] = 0;
    else wifiSsid[0] = 0;
    needDraw = true;
    return;
  }
  if (y >= 436) {
    const int dest[] = {PG_MAIN, PG_HOME, PG_RAIN, PG_SKY, PG_SET, PG_MORE};
    int i = x / 132;
    if (i < 0) i = 0;
    if (i > 5) i = 5;
    openPage(dest[i]);
    needDraw = true;
    return;
  }
  if (page == PG_MAIN) {
    if (inRect(x, y, 140, 8, 80, 32)) {
      mapKind = 0;
      needDraw = true;
      return;
    }
    if (inRect(x, y, 228, 8, 96, 32)) {
      mapKind = 1;
      nStorm = 0;
      stormNext = 0;
      for (int i = 0; i < NFRAME; i++) stormHave[i] = false;
      needDraw = true;
      return;
    }
    if (inRect(x, y, 332, 8, 44, 32)) {
      zoomBy(-1);
      return;
    }
    if (inRect(x, y, 384, 8, 44, 32)) {
      zoomBy(1);
      return;
    }
    if (inRect(x, y, 436, 8, 88, 32)) {
      stormPlay = !stormPlay;
      needDraw = true;
      return;
    }
    if (mapKind == 1 && inRect(x, y, 536, MAP_Y + 8, 76, 32)) {
      stormLive = !stormLive;
      if (stormLive) {
        for (int i = NFRAME - 1; i >= 0; i--) {
          if (stormHave[i] && stormFb[i]) {
            stormShow = i;
            break;
          }
        }
        lastLiveStorm = 0;
      }
      fullPaint = true;
      needDraw = true;
      return;
    }
    if (mapKind == 1 && inRect(x, y, 618, MAP_Y + 8, 80, 32)) {
      stormLive = false;
      stormPace = 1600;
      fullPaint = true;
      needDraw = true;
      return;
    }
    if (mapKind == 1 && inRect(x, y, 704, MAP_Y + 8, 80, 32)) {
      stormLive = false;
      stormPace = 320;
      fullPaint = true;
      needDraw = true;
      return;
    }
    if (inRect(x, y, 680, 4, 120, 44)) {
      openPage(PG_CLOCK);
      needDraw = true;
      return;
    }
    if (inRect(x, y, 8, MAP_Y + MAP_H - 40, 784, 36)) {
      bool quake = false;
      int idx = 0;
      bool on = alertBannerPick(&quake, &idx);
      if (on && inRect(x, y, 8 + 784 - 108, MAP_Y + MAP_H - 36, 100, 28)) clearAlertBanner();
      else openAlertFacts();
      needDraw = true;
      return;
    }
    if (mapOk) {
      int px = mapX(placeLon);
      int py = MAP_Y + mapY(placeLat);
      const char *nm = locName[0] ? locName : placeName;
      int nw = (int)strlen(nm) * 12;
      if (inRect(x, y, px - 12, py - 14, nw + 28, 28)) {
        openPage(PG_HOME);
        needDraw = true;
        return;
      }
      int town = tapTown(x, y);
      if (town >= 0) {
        useTown(town);
        return;
      }
    }
  } else if (page == PG_HOME) {
    bool homeAlert = false;
    int homeIdx = 0;
    if (inRect(x, y, 214, 6, 470, 34)) {
      bool on = alertBannerPick(&homeAlert, &homeIdx);
      if (on && inRect(x, y, 214 + 470 - 108, 10, 100, 26)) clearAlertBanner();
      else openAlertFacts();
    } else if (inRect(x, y, 680, 4, 120, 44)) openPage(PG_CLOCK);
    else if (inRect(x, y, 8, 52, 390, 150)) openPage(PG_HOURS);
    else if (inRect(x, y, 404, 52, 388, 150)) openPage(PG_WEEK);
    else if (inRect(x, y, 140, 210, 126, 52)) openPage(PG_SUN);
    else if (inRect(x, y, 272, 210, 126, 52)) openPage(PG_AIR);
    else if (inRect(x, y, 536, 210, 126, 52)) openPage(PG_RAIN);
    else if (inRect(x, y, 668, 210, 126, 52)) openPage(PG_WEEK);
    else if (inRect(x, y, 8, 270, 250, 158)) openPage(PG_HOURS);
    else if (inRect(x, y, 266, 270, 268, 158)) openPage(PG_WEEK);
    else if (inRect(x, y, 700, 340, 80, 70)) openPage(PG_MOON);
    else if (inRect(x, y, 542, 270, 250, 158)) openPage(PG_SUN);
    needDraw = true;
  } else if (page == PG_SKY) {
    if (inRect(x, y, 40, 70, 340, 70)) openPage(PG_CLOCK);
    else if (inRect(x, y, 420, 70, 340, 70)) openPage(PG_SUN);
    else if (inRect(x, y, 40, 154, 340, 70)) openPage(PG_LAUNCH);
    else if (inRect(x, y, 420, 154, 340, 70)) openPage(PG_MOON);
    else if (inRect(x, y, 40, 238, 340, 70)) openPage(PG_ISS);
    else if (inRect(x, y, 420, 238, 340, 70)) openPage(PG_QUAKE);
    else if (inRect(x, y, 40, 322, 230, 70)) openPage(PG_NIGHT);
    else if (inRect(x, y, 280, 322, 230, 70)) openPage(PG_ROCKS);
    else if (inRect(x, y, 520, 322, 240, 70)) openPage(PG_SATS);
    needDraw = true;
  } else if (page == PG_MORE) {
    if (inRect(x, y, 40, 80, 340, 70)) {
      openPage(PG_PLACE);
      keyFocus = 1;
      findFromNet = false;
      strlcpy(placeQuery, placeName, sizeof(placeQuery));
    } else if (inRect(x, y, 420, 80, 340, 70)) {
      openPage(PG_WIFI);
      keyFocus = 1;
    } else if (inRect(x, y, 40, 170, 340, 70)) openPage(PG_STATE);
    else if (inRect(x, y, 420, 170, 340, 70)) openPage(PG_TIDE);
    else if (inRect(x, y, 40, 260, 340, 70)) openPage(PG_LIGHT);
    else if (inRect(x, y, 420, 260, 340, 70)) openPage(PG_HOURS);
    else if (inRect(x, y, 40, 350, 340, 70)) openPage(PG_WEEK);
    else if (inRect(x, y, 420, 350, 160, 70)) {
      if (!alertBannerPick(&alertShowQuake, &alertShow)) {
        alertShowQuake = nWxAlert == 0 && nNearQuake > 0;
        alertShow = 0;
      }
      openPage(PG_ALERT);
    }
    else if (inRect(x, y, 600, 350, 160, 70)) openPage(PG_PLANES);
    needDraw = true;
  } else if (page == PG_SET) {
    if (inRect(x, y, 16, 88, 200, 48)) {
      viewState = true;
      viewUsa = false;
    } else if (inRect(x, y, 228, 88, 180, 48)) {
      viewState = false;
      viewUsa = false;
    } else if (inRect(x, y, 420, 88, 200, 48)) viewUsa = true;
    else if (inRect(x, y, 632, 88, 150, 48)) {
      openPage(PG_PLACE);
      keyFocus = 3;
      findFromNet = false;
      strlcpy(placeQuery, locName, sizeof(placeQuery));
    }
    else if (inRect(x, y, 16, 184, 66, 44)) useC = false;
    else if (inRect(x, y, 90, 184, 66, 44)) useC = true;
    else if (inRect(x, y, 168, 184, 120, 44)) blLevel = 0;
    else if (inRect(x, y, 300, 184, 120, 44)) blLevel = 1;
    else if (inRect(x, y, 432, 184, 140, 44)) blLevel = 2;
    else if (inRect(x, y, 16, 248, 200, 44)) tideOn = !tideOn;
    else if (inRect(x, y, 232, 248, 200, 44)) openPage(PG_STATE);
    else if (inRect(x, y, 448, 248, 200, 44)) {
      openPage(PG_PLACE);
      keyFocus = 1;
      findFromNet = false;
      strlcpy(placeQuery, placeName, sizeof(placeQuery));
    }
    else if (inRect(x, y, 448, 316, 200, 44)) {
      updMsg[0] = 0;
      updPct = -1;
      openPage(PG_UPDATE);
    }
    else if (inRect(x, y, 16, 396, 240, 36)) {
      factoryReset();
      return;
    }
    applyBl();
    savePrefs();
    mapOk = false;
    storedTried = false;
    lastMap = 0;
    needDraw = true;
  } else if (page == PG_UPDATE) {
    if (inRect(x, y, 16, 140, 220, 52)) updFromSd();
    else if (inRect(x, y, 260, 140, 220, 52)) updFromUsb();
    needDraw = true;
    return;
  } else if (page == PG_STATE) {
    if (inRect(x, y, 620, 10, 70, 36) && stateTop > 0) stateTop -= 8;
    else if (inRect(x, y, 700, 10, 80, 36) && stateTop + 8 < NSTATE) stateTop += 8;
    else {
      for (int i = 0; i < 8; i++) {
        if (!inRect(x, y, 16, 60 + i * 44, 768, 40)) continue;
        int idx = stateTop + i;
        if (idx >= NSTATE) break;
        stateIndex = idx;
        strlcpy(placeState, STATES[idx].name, sizeof(placeState));
        for (unsigned t = 0; t < sizeof(TOWNS) / sizeof(TOWNS[0]); t++) {
          if (strcmp(TOWNS[t].st, STATES[idx].abbr)) continue;
          strlcpy(placeName, TOWNS[t].name, sizeof(placeName));
          placeLat = TOWNS[t].lat;
          placeLon = TOWNS[t].lon;
          break;
        }
        savePrefs();
        placeDataStale();
        openPage(PG_SET);
      }
    }
    needDraw = true;
  } else if (page == PG_PLACE) {
    for (int i = 0; i < nHits; i++) {
      if (inRect(x, y, 12, 56 + i * 44, 776, 40)) {
        useHit(i);
        return;
      }
    }
  } else if (page == PG_WIFI) {
    if (inRect(x, y, 12, 64, 160, 36)) {
      keyFocus = 1;
      wifiListOn = false;
    } else if (inRect(x, y, 184, 64, 160, 36)) {
      keyFocus = 2;
      wifiListOn = false;
    } else if (inRect(x, y, 356, 64, 160, 36)) {
      if (!wifiScanBusy) {
        wifiJoining = false;
        wifiJoinAt = 0;
        wifiListOn = false;
        strlcpy(wifiMsg, "scanning", sizeof(wifiMsg));
        drawWifi();
        WiFi.mode(WIFI_STA);
        WiFi.setSleep(false);
        WiFi.disconnect();
        WiFi.scanDelete();
        wifiScanBusy = true;
        WiFi.scanNetworks(true);
      }
    } else if (wifiListOn && nWifiNet > 8 && inRect(x, y, 530, 64, 120, 36) && wifiListTop > 0) {
      wifiListTop -= 8;
    } else if (wifiListOn && nWifiNet > 8 && inRect(x, y, 660, 64, 120, 36) && wifiListTop + 8 < nWifiNet) {
      wifiListTop += 8;
    } else if (wifiListOn) {
      for (int i = 0; i < 8; i++) {
        int idx = wifiListTop + i;
        if (idx >= nWifiNet) break;
        if (!inRect(x, y, 12, 112 + i * 40, 776, 36)) continue;
        strlcpy(wifiSsid, wifiNet[idx], sizeof(wifiSsid));
        wifiListOn = false;
        keyFocus = 2;
        strlcpy(wifiMsg, "type password", sizeof(wifiMsg));
        break;
      }
    }
    needDraw = true;
  } else if (page == PG_QUAKE) {
    if (inRect(x, y, 520, 10, 120, 36)) {
      quakeWorld = false;
      quakeOk = false;
      wantQuake = true;
    } else if (inRect(x, y, 652, 10, 130, 36)) {
      quakeWorld = true;
      quakeOk = false;
      wantQuake = true;
    } else if (inRect(x, y, 360, 10, 140, 36)) openPage(PG_QMAP);
    needDraw = true;
  } else if (page == PG_QMAP) {
    int best = -1;
    int bestD = 60 * 60;
    for (int i = 0; i < nQuake; i++) {
      if (!quakeOnMap(quakes[i].lon, quakes[i].lat)) continue;
      int dx, dy;
      quakeDot(quakes[i].lon, quakes[i].lat, &dx, &dy);
      if (dx < QMAP_X + 4 || dx >= QMAP_X + QMAP_W - 4 || dy < QMAP_Y + 4 || dy >= QMAP_Y + QMAP_H - 4) continue;
      int d = (x - dx) * (x - dx) + (y - dy) * (y - dy);
      if (d <= bestD) {
        bestD = d;
        best = i;
      }
    }
    if (best >= 0) {
      quakePick = best;
      if (!jpgBusy) showQuakePick();
      else needDraw = true;
    }
  } else if (page == PG_ALERT) {
    int total = nWxAlert + nNearQuake;
    if (total > 0 && inRect(x, y, 560, 8, 110, 32)) {
      if (alertShowQuake && alertShow < nNearQuake) {
        alertClearKey(nearQuake[alertShow].key);
        nearQuake[alertShow].cleared = true;
      } else if (!alertShowQuake && alertShow < nWxAlert) {
        alertClearKey(wxAlerts[alertShow].key);
        wxAlerts[alertShow].cleared = true;
        strlcpy(alertDismissed, wxAlerts[alertShow].event, sizeof(alertDismissed));
        alertEvent[0] = 0;
        for (int i = 0; i < nWxAlert; i++) {
          if (!wxAlerts[i].cleared) {
            strlcpy(alertEvent, wxAlerts[i].event, sizeof(alertEvent));
            strlcpy(alertEnds, wxAlerts[i].ends, sizeof(alertEnds));
            break;
          }
        }
      }
    } else if (total > 1 && inRect(x, y, 680, 8, 104, 32)) {
      if (!alertShowQuake) {
        alertShow++;
        if (alertShow >= nWxAlert) {
          if (nNearQuake > 0) {
            alertShowQuake = true;
            alertShow = 0;
          } else alertShow = 0;
        }
      } else {
        alertShow++;
        if (alertShow >= nNearQuake) {
          alertShow = 0;
          if (nWxAlert > 0) alertShowQuake = false;
        }
      }
    } else if (total > 0 && inRect(x, y, 16, 56, 768, 360)) {
      if (alertShowQuake && alertShow < nNearQuake) {
        alertClearKey(nearQuake[alertShow].key);
        nearQuake[alertShow].cleared = true;
      } else if (!alertShowQuake && alertShow < nWxAlert) {
        alertClearKey(wxAlerts[alertShow].key);
        wxAlerts[alertShow].cleared = true;
        strlcpy(alertDismissed, wxAlerts[alertShow].event, sizeof(alertDismissed));
        alertEvent[0] = 0;
        for (int i = 0; i < nWxAlert; i++) {
          if (!wxAlerts[i].cleared) {
            strlcpy(alertEvent, wxAlerts[i].event, sizeof(alertEvent));
            strlcpy(alertEnds, wxAlerts[i].ends, sizeof(alertEnds));
            break;
          }
        }
      }
    }
    needDraw = true;
  }
}

void refreshAll() {
  if (WiFi.status() != WL_CONNECTED) return;
  pullWeather();
  if (page == PG_HOME || page == PG_WEEK) drawPage();
  pullAlerts();
  pullAir();
  pullQuakes();
  pullIss();
  pullLaunch();
  pullTide();
  pullLightning();
  pullPlanes();
  pullMap();
  lastWx = millis();
  lastMap = millis();
  lastFast = millis();
  needDraw = true;
}

void startBootFetch() {
  bootJob = 0;
}

void runBootFetch() {
  if (!bootJob || !wifiOk) return;
  if (page == PG_WIFI || page == PG_PLACE) return;
  if (bootJob == 1) {
    pullWeather();
    if (page == PG_HOME || page == PG_WEEK) drawPage();
  } else if (bootJob == 2) pullAlerts();
  else if (bootJob == 3) pullAir();
  else if (bootJob == 4) pullQuakes();
  else if (bootJob == 5) pullIss();
  else if (bootJob == 6) pullLaunch();
  else if (bootJob == 7) pullTide();
  else if (bootJob == 8) pullLightning();
  else if (bootJob == 9) pullPlanes();
  else if (bootJob == 10) {
    pullMap();
    lastMap = millis();
  }
  bootJob++;
  if (bootJob > 10) {
    bootJob = 0;
    lastWx = millis();
    lastFast = millis();
    lastZoneApply = millis();
    lastZoneLook = millis();
    needDraw = true;
  }
}

void setup() {
  Serial.begin(115200);
  cols();
  applyBl();
  loadPrefs();
  SPI.begin(TOUCH_SCK, TOUCH_MISO, TOUCH_MOSI, TOUCH_CS);
  ts.begin();
  ts.setRotation(0);
  rgbBus = new Arduino_ESP32RGBPanel(
      PIN_DE, PIN_VSYNC, PIN_HSYNC, PIN_PCLK,
      45, 48, 47, 21, 14,
      5, 6, 7, 15, 16, 4,
      8, 3, 46, 9, 1,
      0, 8, 4, 43,
      0, 8, 4, 12,
      1, 9000000, false, 0, 0, 272 * 20);
  panel = new Arduino_RGB_Display(LCD_W, LCD_H, rgbBus, 2, true);
  if (!panel->begin()) {
    Serial.println("gfx begin failed");
    return;
  }
  gfx = &skyGfx;
  gfx->setTextWrap(false);
  clearPage();
  if (!wifiSsid[0]) {
    page = PG_WIFI;
    drawPage();
    xTaskCreatePinnedToCore(netTask, "ctnet", 40960, nullptr, 1, nullptr, 0);
    return;
  }
  gfx->setTextColor(COL_TXT, COL_BG);
  gfx->setTextSize(2);
  centre("linking", 400, 220);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  wifiJoining = true;
  WiFi.begin(wifiSsid, wifiPass);
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(50);
  wifiOk = WiFi.status() == WL_CONNECTED;
  if (!wifiOk) {
    wifiJoining = false;
    strlcpy(wifiMsg, "join failed", sizeof(wifiMsg));
  }
  settlePanel();
  if (wifiOk) {
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    setenv("TZ", placeTz, 1);
    tzset();
  }
  page = wifiOk ? PG_HOME : PG_WIFI;
  fullPaint = true;
  drawPage();
  if (wifiOk) startBootFetch();
  xTaskCreatePinnedToCore(netTask, "ctnet", 40960, nullptr, 1, nullptr, 0);
}

void pollTouch() {
  int x, y;
  int n = readTouch(&x, &y);
  if (n && !fingerDown && millis() - lastTouch > 180) {
    fingerDown = true;
    lastTouch = millis();
    onTap(x, y);
  }
  if (!n) fingerDown = false;
  if (needDraw && !jpgBusy) drawPage();
}

void netTask(void *) {
  for (;;) {
    if (!wifiOk || page == PG_WIFI || page == PG_UPDATE || updBusy) {
      vTaskDelay(pdMS_TO_TICKS(40));
      continue;
    }
    if (page == PG_PLACE) {
      if (wantFind) {
        wantFind = false;
        netBusy = true;
        pullFind();
        netBusy = false;
        needDraw = true;
      }
      vTaskDelay(pdMS_TO_TICKS(40));
      continue;
    }
    uint32_t now = millis();
    if (fetchHold && now < fetchHold) {
      vTaskDelay(pdMS_TO_TICKS(40));
      continue;
    }
    if (quakeOk && lastFast == 0) lastFast = now;
    bool weatherPage = page == PG_HOME || page == PG_HOURS || page == PG_WEEK || page == PG_RAIN || page == PG_SUN || page == PG_CLOCK;
    bool wxDue = weatherPage && (!wxOk ? (lastWx == 0 || now - lastWx > 15000) : (now - lastWx > 600000));
    bool mapDue = page == PG_MAIN && storedTried && !storedPainting && !jpgBusy && (lastMap == 0 || now - lastMap > 600000);
    bool alertPage = page == PG_MAIN || page == PG_HOME || page == PG_ALERT || weatherPage;
    bool alertDue = alertPage && (!alertTry || now - alertTry > (alertOk ? 300000UL : 20000UL));
    bool nearDue = alertPage && (!nearTry || now - nearTry > (nearOk ? 300000UL : 20000UL));
    bool work = wantFind || wxDue || mapDue || alertDue || nearDue ||
                ((page == PG_HOME || page == PG_ALERT) && !alertOk) ||
                ((page == PG_HOME || page == PG_AIR) && aqi < 0) ||
                (page == PG_MAIN && mapOk && wantTownWx) ||
                (page == PG_MAIN && mapKind == 1 && mapOk && !jpgBusy && stormNext < NFRAME) ||
                (page == PG_MAIN && mapKind == 1 && stormLive && stormPlay && mapOk && stormNext >= NFRAME && (lastLiveStorm == 0 || millis() - lastLiveStorm > 60000)) ||
                ((page == PG_QUAKE || page == PG_QMAP) && (!quakeOk || wantQuake || (lastFast && now - lastFast > 60000))) ||
                ((page == PG_ISS || (page == PG_QMAP && quakeWorld)) && !worldOk && (!worldTry || now - worldTry > 20000)) ||
                (page == PG_ISS && (!issOk || now - lastFast > 60000)) ||
                (page == PG_LAUNCH && !launchOk) ||
                (page == PG_TIDE && tideOn && !tideOk) ||
                (page == PG_LIGHT && !strikeOk) ||
                (page == PG_PLANES && (!planesOk || now - lastFast > 60000));
    if (!work) {
      vTaskDelay(pdMS_TO_TICKS(30));
      continue;
    }
    netBusy = true;
    netSettled = false;
    bool ok = true;
    if (wantFind) {
      wantFind = false;
      ok = pullFind();
    } else if (wxDue) {
      ok = pullWeather();
      lastWx = millis();
    } else if ((page == PG_HOME || page == PG_AIR) && aqi < 0) {
      ok = pullAir() && aqi >= 0;
    } else if (mapDue && !(mapOk && (alertDue || nearDue))) {
      wantMap = false;
      ok = pullMap();
      if (ok) lastMap = millis();
      else if (storedPainting) ok = true;
    } else if (alertDue) {
      ok = pullAlerts();
    } else if (nearDue) {
      ok = pullNearQuakes();
    } else if (page == PG_MAIN && mapOk && wantTownWx) {
      wantTownWx = false;
      ok = pullTownWx();
    } else if (page == PG_MAIN && mapKind == 1 && mapOk && stormNext < NFRAME) {
      pullOneStorm();
      ok = true;
    } else if (page == PG_MAIN && mapKind == 1 && stormLive && stormPlay && mapOk && stormNext >= NFRAME && (lastLiveStorm == 0 || millis() - lastLiveStorm > 60000)) {
      ok = pullLiveStorm();
    } else if ((page == PG_ISS || (page == PG_QMAP && quakeWorld)) && !worldOk && (!worldTry || now - worldTry > 20000)) {
      worldTry = millis();
      pullWorld();
      ok = worldOk;
    } else if ((page == PG_QUAKE || page == PG_QMAP) && (!quakeOk || wantQuake || (lastFast && now - lastFast > 60000))) {
      wantQuake = false;
      ok = pullQuakes();
      lastFast = millis();
    } else if (page == PG_ISS && (!issOk || now - lastFast > 60000)) {
      ok = pullIss();
      lastFast = millis();
    } else if (page == PG_LAUNCH && !launchOk) {
      ok = pullLaunch();
    } else if (page == PG_TIDE && tideOn && !tideOk) {
      ok = pullTide();
    } else if (page == PG_LIGHT && !strikeOk) {
      ok = pullLightning();
    } else if (page == PG_PLANES && (!planesOk || now - lastFast > 60000)) {
      ok = pullPlanes();
      lastFast = millis();
    }
    fetchHold = ok ? 0 : millis() + 8000;
    netBusy = false;
    needDraw = true;
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void finishWifiScan(int n) {
  nWifiNet = 0;
  wifiListTop = 0;
  if (n < 0) n = 0;
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    if (!ssid.length()) continue;
    bool seen = false;
    for (int k = 0; k < nWifiNet; k++) {
      if (!strcmp(wifiNet[k], ssid.c_str())) seen = true;
    }
    if (seen) continue;
    int rssi = WiFi.RSSI(i);
    if (nWifiNet < 16) {
      strlcpy(wifiNet[nWifiNet], ssid.c_str(), sizeof(wifiNet[nWifiNet]));
      wifiRssi[nWifiNet] = rssi;
      nWifiNet++;
    } else {
      int weak = 0;
      for (int k = 1; k < 16; k++) if (wifiRssi[k] < wifiRssi[weak]) weak = k;
      if (rssi > wifiRssi[weak]) {
        strlcpy(wifiNet[weak], ssid.c_str(), sizeof(wifiNet[weak]));
        wifiRssi[weak] = rssi;
      }
    }
  }
  for (int a = 0; a < nWifiNet; a++) {
    for (int b = a + 1; b < nWifiNet; b++) {
      if (wifiRssi[b] > wifiRssi[a]) {
        int tr = wifiRssi[a];
        wifiRssi[a] = wifiRssi[b];
        wifiRssi[b] = tr;
        char tmp[33];
        strlcpy(tmp, wifiNet[a], sizeof(tmp));
        strlcpy(wifiNet[a], wifiNet[b], sizeof(wifiNet[a]));
        strlcpy(wifiNet[b], tmp, sizeof(wifiNet[b]));
      }
    }
  }
  WiFi.scanDelete();
  if (nWifiNet > 0) {
    wifiListOn = true;
    strlcpy(wifiMsg, "tap a network", sizeof(wifiMsg));
  } else {
    strlcpy(wifiMsg, "no network found", sizeof(wifiMsg));
  }
  fullPaint = true;
  needDraw = true;
}

void pollWifiScan() {
  if (!wifiScanBusy) return;
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return;
  wifiScanBusy = false;
  finishWifiScan(n);
}

void loop() {
  pollTouch();
  pollWifiScan();

  if (page == PG_WIFI && wifiJoining && WiFi.status() != WL_CONNECTED) {
    if (!wifiJoinAt) wifiJoinAt = millis();
    if (millis() - wifiJoinAt > 15000) {
      wifiOk = false;
      wifiJoining = false;
      strlcpy(wifiMsg, "join failed", sizeof(wifiMsg));
      wifiJoinAt = 0;
      needDraw = true;
    }
  }
  if (WiFi.status() == WL_CONNECTED && !wifiOk) {
    wifiOk = true;
    wifiJoining = false;
    settlePanel();
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
    setenv("TZ", placeTz, 1);
    tzset();
    savePrefs();
    page = PG_HOME;
    fullPaint = true;
    drawPage();
    startBootFetch();
  }

  if (!netBusy && !netSettled) {
    settlePanel();
    netSettled = true;
  }

  uint32_t now = millis();
  bool holdFetch = page == PG_WIFI || page == PG_PLACE || netBusy;
  time_t clockNow;
  if (liveClock(&clockNow)) {
    struct tm localNow;
    localtime_r(&clockNow, &localNow);
    if (now - lastZoneApply > 3600000UL) {
      setenv("TZ", placeTz, 1);
      tzset();
      lastZoneApply = now;
      if (page == PG_HOME || page == PG_SUN || page == PG_MAIN) needDraw = true;
    }
    if (localNow.tm_yday != lastSunDay) {
      lastSunDay = localNow.tm_yday;
      if (wifiOk && !holdFetch) {
        wantWx = true;
        lastWx = 0;
      }
      needDraw = true;
    }
  }
  if (wifiOk && !holdFetch && now - lastZoneLook > 43200000UL) {
    wantWx = true;
    lastZoneLook = now;
    lastWx = 0;
    needDraw = true;
  }
  if (wifiOk && !holdFetch && now - lastWx > 600000 &&
      (page == PG_HOME || page == PG_HOURS || page == PG_WEEK || page == PG_RAIN || page == PG_SUN || page == PG_CLOCK)) {
    wantWx = true;
    needDraw = true;
  }
  if (wifiOk && !holdFetch && now - lastFast > 60000 &&
      (page == PG_QUAKE || page == PG_QMAP || page == PG_ISS || page == PG_PLANES)) {
    wantFast = true;
  }
  if (wifiOk && page == PG_MAIN && !holdFetch && (lastMap == 0 || now - lastMap > 600000)) {
    wantMap = true;
  }
  if (page == PG_MAIN && mapKind == 1 && !stormLive && stormPlay && nStorm > 1 && now - lastAnim > (uint32_t)stormPace) {
    for (int step = 0; step < NFRAME; step++) {
      stormShow = (stormShow + 1) % NFRAME;
      if (stormHave[stormShow] && stormFb[stormShow]) break;
    }
    lastAnim = now;
    needDraw = true;
  }
  if (page == PG_MAIN && mapKind == 1 && stormNext >= NFRAME && lastStorm && now - lastStorm > 300000) {
    stormNext = 0;
    lastStorm = now;
  }
  if (page == PG_ISS) {
    stepAlignIss();
    holdIssPath();
    stepIssViews();
  }
  if (page == PG_ISS && now - lastIssDraw > 5000) {
    lastIssDraw = now;
    needDraw = true;
  }
  pollUsbUpdate();
  if (needDraw && !jpgBusy) drawPage();
  delay(8);
}
