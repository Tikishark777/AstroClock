/*
 * Astro Clock v0.9.3 - satellites, Moon, planets, sky forecasts and a clock on two round screens.
 * John Christensen (@Tikishark777). MIT License.
 * Pin layout follows GulfCoastMaker's SkyOrb.
 * Data: CelesTrak orbit data, Open-Meteo forecasts,
 * NOAA space weather, OpenStreetMap place search.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <SPI.h>
#include <Adafruit_GC9A01A.h>
#include <ArduinoJson.h>
#include <time.h>
#include "band_canvas.h"
#include "changed_tiles.h"
#include "astro.h"
#include "sats.h"
#include "views.h"
#include "web_ui.h"

static const char VERSION[] = "0.9.3";
static const char AGENT[] = "AstroClock/0.9.3 (+https://github.com/Tikishark777/AstroClock)";

struct Settings {
  String site = "Seattle, WA", ssid, password;
  double lat = 47.6062, lon = -122.3321;
  int view = VIEW_ROTATE, rotation = ALL_VIEWS, rotateSeconds = 20;
  int theme = THEME_SPACE, closeup = 0;  // 0 tours the planets, else one of them
  int leftMode = 0;  // 0 follows the right screen, 1 space clock
  int tzStyle = 0, scheme = 0;
  int units = 0;     // 0 Fahrenheit and mph, 1 Celsius and km/h
  bool clock24 = false, leadingZero = false, motion = true, lookUp = true;
  int dateStyle = 0;
  uint32_t ownSat = 0;
  String ownName;
  bool nightOn = false;
  int nightStart = 22 * 60, nightEnd = 7 * 60, nightLevel = 0;
};

static Adafruit_GC9A01A rightTft(5, 2, 4);     // CS, DC, RES
static Adafruit_GC9A01A leftTft(16, 17, 21);
static WebServer server(80);
static DNSServer dns;
static Preferences prefs;
static SemaphoreHandle_t guard;
static SemaphoreHandle_t downloading;  // one secure connection at a time

static Settings settings;          // changed only by the main loop, under guard
static Tle tles[MAX_SATS];         // changed by the network task, under guard
static Pass nextPass;              // the same
static bool passReady = false;
static Weather weather;           // changed by the network task, under guard
static KpForecast kpForecast;     // the same
static volatile uint32_t orbitVersion = 1;
static String zoneName = "";
static int zoneOffset = 0;
static String apPassword, pagePassword;
static volatile bool downloadingNow = false;
static volatile bool fetchWanted = true, zoneChanged = false, redraw = true, passWanted = true;
static bool apMode = false;
static uint32_t connectedAt = 0;

static Settings snapshot() {
  xSemaphoreTake(guard, portMAX_DELAY);
  Settings s = settings;
  xSemaphoreGive(guard);
  return s;
}
static uint32_t satId(const Settings &s, int i) { return i < BUILT_IN ? SATS[i].id : s.ownSat; }
static const char *satLabel(const Settings &s, int i) { return i < BUILT_IN ? SATS[i].name : s.ownName.c_str(); }

// ==== Drawing ====
static BandCanvas band;
// On the pale themes only changed tiles are sent, which stops them blinking.
static bool partialRedraw = false;
static TileMemory leftTiles, rightTiles;
static int brightness = 100, colourScheme = 0;
static int tiltLeft = 0, tiltRight = 0;
static constexpr int TILT_MAX = 10, TILT_STRIP = 24, TILT_WINDOW = 3 * TILT_STRIP;
static uint16_t *tiltBuffer = nullptr;  // only claimed if a screen is tilted
static bool tiltReady() {
  if (!tiltBuffer) tiltBuffer = (uint16_t *)malloc(TILT_WINDOW * BandCanvas::SIZE * 2);
  return tiltBuffer != nullptr;
}
static inline void dimPixels(uint16_t *px, int count) {
  if (brightness >= 100) return;
  for (int i = 0; i < count; i++) {
    const uint16_t c = px[i];
    px[i] = (((c >> 11) * brightness / 100) << 11) | ((((c >> 5) & 63) * brightness / 100) << 5) | ((c & 31) * brightness / 100);
  }
}
static inline uint32_t spread(uint16_t c) { return (c | ((uint32_t)c << 16)) & 0x07E0F81F; }
static inline uint32_t mix(uint32_t a, uint32_t b, uint32_t f) { return ((a * (32 - f) + b * f) >> 5) & 0x07E0F81F; }
static inline void finishPixels(uint16_t *px, int count) {
  tint(px, count, colourScheme);
  dimPixels(px, count);
}
// Strip-by-strip drawing turned about the centre of the screen. The last three
// strips are kept so that each finished row can be sampled from them.
static void sendStrip(Adafruit_GC9A01A &tft, int top, uint16_t *px, int rows) {
  TileMemory &memory = &tft == &leftTft ? leftTiles : rightTiles;
  if (!partialRedraw) {
    memory.known = false;  // the screen no longer matches the fingerprints
    tft.drawRGBBitmap(0, top, px, BandCanvas::SIZE, rows);
    return;
  }
  changedTiles(memory, px, top, rows, [&](int x, int y, int w, int h) {
    tft.startWrite();
    tft.setAddrWindow(x, y, w, h);
    for (int r = 0; r < h; r++) tft.writePixels(px + (y - top + r) * BandCanvas::SIZE + x, w);
    tft.endWrite();
  });
  if (top + rows >= BandCanvas::SIZE) memory.known = true;
}
template <typename Draw>
static void presentTilted(Adafruit_GC9A01A &tft, Draw draw, int degrees) {
  const int SIZE = BandCanvas::SIZE, ROWS = BandCanvas::ROWS;
  const float angle = degrees * PI / 180.0f, co = cosf(angle), si = sinf(angle);
  const int32_t stepX = lroundf(co * 65536), stepY = lroundf(-si * 65536);
  uint16_t *out = band.pixels();
  int row = 0;
  for (int top = 0; top < SIZE; top += TILT_STRIP) {
    band.startBand(top, tiltBuffer + (top % TILT_WINDOW) * SIZE, TILT_STRIP);
    draw(band);
    const int ready = top + TILT_STRIP - 1;
    for (; row < SIZE; row++) {
      const float dy = row - 119.5f;
      if (min((int)floorf(co * dy + fabsf(si) * 119.5f + 119.5f) + 1, SIZE - 1) > ready) break;
      int32_t x = lroundf((-co * 119.5f + si * dy + 119.5f) * 65536);
      int32_t y = lroundf((si * 119.5f + co * dy + 119.5f) * 65536);
      uint16_t *line = out + (row % ROWS) * SIZE;
      for (int col = 0; col < SIZE; col++, x += stepX, y += stepY) {
        const int ix = x >> 16, iy = y >> 16;
        auto at = [&](int px, int py) -> uint32_t {
          if (px < 0 || px >= SIZE || py < 0 || py >= SIZE) return 0;
          return spread(tiltBuffer[(py % TILT_WINDOW) * SIZE + px]);
        };
        const uint32_t fx = (x >> 11) & 31, fy = (y >> 11) & 31;
        const uint32_t v = mix(mix(at(ix, iy), at(ix + 1, iy), fx), mix(at(ix, iy + 1), at(ix + 1, iy + 1), fx), fy);
        line[col] = (uint16_t)(v | (v >> 16));
      }
      if (row % ROWS == ROWS - 1) {
        finishPixels(out, SIZE * ROWS);
        sendStrip(tft, row - ROWS + 1, out, ROWS);
      }
    }
  }
}
template <typename Draw>
static void present(Adafruit_GC9A01A &tft, Draw draw) {
  const int tilt = &tft == &leftTft ? tiltLeft : tiltRight;
  if (tilt && tiltReady()) { presentTilted(tft, draw, tilt); return; }
  for (int16_t top = 0; top < BandCanvas::SIZE; top += BandCanvas::ROWS) {
    band.startBand(top);
    draw(band);
    finishPixels(band.pixels(), BandCanvas::SIZE * BandCanvas::ROWS);
    sendStrip(tft, top, band.pixels(), BandCanvas::ROWS);
  }
}

// ==== Time zones ====
// Full daylight-saving rules for common zones, so that pass times later in the
// week stay right across a clock change. Others use the current offset.
struct Rule { const char *zone, *posix; };
static const Rule RULES[] = {
    {"America/Los_Angeles", "PST8PDT,M3.2.0,M11.1.0"}, {"America/Vancouver", "PST8PDT,M3.2.0,M11.1.0"},
    {"America/Denver", "MST7MDT,M3.2.0,M11.1.0"}, {"America/Phoenix", "MST7"},
    {"America/Chicago", "CST6CDT,M3.2.0,M11.1.0"}, {"America/New_York", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Detroit", "EST5EDT,M3.2.0,M11.1.0"}, {"America/Toronto", "EST5EDT,M3.2.0,M11.1.0"},
    {"America/Halifax", "AST4ADT,M3.2.0,M11.1.0"}, {"America/St_Johns", "NST3:30NDT,M3.2.0,M11.1.0"},
    {"America/Anchorage", "AKST9AKDT,M3.2.0,M11.1.0"}, {"America/Juneau", "AKST9AKDT,M3.2.0,M11.1.0"},
    {"Pacific/Honolulu", "HST10"}, {"America/Puerto_Rico", "AST4"}, {"Pacific/Guam", "ChST-10"},
    {"Europe/London", "GMT0BST,M3.5.0/1,M10.5.0"}, {"Europe/Dublin", "GMT0IST,M3.5.0/1,M10.5.0"},
    {"Europe/Lisbon", "WET0WEST,M3.5.0/1,M10.5.0"}, {"Europe/Paris", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Berlin", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Europe/Madrid", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Rome", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Europe/Amsterdam", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Stockholm", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Europe/Oslo", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"Europe/Copenhagen", "CET-1CEST,M3.5.0,M10.5.0/3"}, {"Europe/Athens", "EET-2EEST,M3.5.0/3,M10.5.0/4"},
    {"Europe/Helsinki", "EET-2EEST,M3.5.0/3,M10.5.0/4"}, {"Asia/Tokyo", "JST-9"},
    {"Asia/Kolkata", "IST-5:30"}, {"Australia/Sydney", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"Australia/Melbourne", "AEST-10AEDT,M10.1.0,M4.1.0/3"}, {"Australia/Brisbane", "AEST-10"},
    {"Australia/Perth", "AWST-8"}, {"Pacific/Auckland", "NZST-12NZDT,M9.5.0,M4.1.0/3"}};
static bool knownZone = false;
static String shownZone;  // main loop's copy of zoneName
static void applyZone() {
  xSemaphoreTake(guard, portMAX_DELAY);
  const String name = zoneName;
  const int offset = zoneOffset;
  xSemaphoreGive(guard);
  shownZone = name;
  String rule;
  for (const Rule &r : RULES)
    if (name == r.zone) rule = r.posix;
  knownZone = rule.length() > 0;
  if (!knownZone) {  // POSIX offsets count the other way round
    char b[24];
    const int a = abs(offset);
    snprintf(b, sizeof(b), "LCL%c%d:%02d", offset >= 0 ? '-' : '+', a / 3600, (a % 3600) / 60);
    rule = b;
  }
  setenv("TZ", rule.c_str(), 1);
  tzset();
}
// ==== Saved settings ====
static void savePrefs() {
  const Settings s = snapshot();
  prefs.putString("site", s.site); prefs.putString("ssid", s.ssid); prefs.putString("password", s.password);
  prefs.putDouble("lat", s.lat); prefs.putDouble("lon", s.lon);
  prefs.putInt("view", s.view); prefs.putInt("rotation", s.rotation); prefs.putInt("period", s.rotateSeconds);
  prefs.putInt("left", s.leftMode); prefs.putInt("scheme", s.scheme); prefs.putInt("date", s.dateStyle);
  prefs.putInt("theme", s.theme); prefs.putInt("units", s.units); prefs.putInt("views", VIEW_END); prefs.putInt("closeup", s.closeup);
  prefs.putBool("clock24", s.clock24); prefs.putBool("leadzero", s.leadingZero); prefs.putBool("motion", s.motion);
  prefs.putBool("lookup", s.lookUp); prefs.putUInt("ownsat", s.ownSat); prefs.putString("ownname", s.ownName);
  prefs.putBool("night", s.nightOn); prefs.putInt("nstart", s.nightStart); prefs.putInt("nend", s.nightEnd);
  prefs.putInt("nlevel", s.nightLevel); prefs.putInt("tiltl", tiltLeft); prefs.putInt("tiltr", tiltRight);
}
// Orbit data is kept, so a restart does not download it all again.
static void saveTle(int i) {
  const String k = "s" + String(i);
  prefs.putBytes(k.c_str(), &tles[i], sizeof(Tle));
}
static void loadPrefs() {
  prefs.begin("astroclock", false);
  Settings &s = settings;
  s.site = prefs.getString("site", s.site); s.ssid = prefs.getString("ssid", ""); s.password = prefs.getString("password", "");
  s.lat = prefs.getDouble("lat", s.lat); s.lon = prefs.getDouble("lon", s.lon);
  s.view = constrain(prefs.getInt("view", s.view), 0, VIEW_END - 1);
  s.rotation = prefs.getInt("rotation", s.rotation) & ALL_VIEWS;
  // Coming from 1.0, add the new Sun and close-up screens to the rotation.
  if (!prefs.isKey("theme")) s.rotation |= (1 << VIEW_SUN) | (1 << VIEW_CLOSEUP);
  // Switch on any screens added since these settings were saved.
  if (prefs.isKey("theme"))
    for (int v = prefs.getInt("views", VIEW_WEATHER); v < VIEW_END; v++) s.rotation |= 1 << v;
  s.theme = constrain(prefs.getInt("theme", 0), 0, THEME_COUNT - 1);
  s.units = constrain(prefs.getInt("units", 0), 0, 1);
  s.closeup = constrain(prefs.getInt("closeup", 0), 0, 5);
  s.rotateSeconds = constrain(prefs.getInt("period", 20), 10, 60);
  s.leftMode = constrain(prefs.getInt("left", 0), 0, 1); s.scheme = constrain(prefs.getInt("scheme", 0), 0, 2);
  s.dateStyle = constrain(prefs.getInt("date", 0), 0, 3);
  s.clock24 = prefs.getBool("clock24", false); s.leadingZero = prefs.getBool("leadzero", false);
  s.motion = prefs.getBool("motion", true); s.lookUp = prefs.getBool("lookup", true);
  s.ownSat = prefs.getUInt("ownsat", 0); s.ownName = prefs.getString("ownname", "");
  s.nightOn = prefs.getBool("night", false); s.nightStart = prefs.getInt("nstart", 22 * 60);
  s.nightEnd = prefs.getInt("nend", 7 * 60); s.nightLevel = constrain(prefs.getInt("nlevel", 0), 0, 2);
  tiltLeft = constrain(prefs.getInt("tiltl", 0), -TILT_MAX, TILT_MAX);
  tiltRight = constrain(prefs.getInt("tiltr", 0), -TILT_MAX, TILT_MAX);
  zoneName = prefs.getString("zone", ""); zoneOffset = prefs.getInt("zoneoff", 0);
  apPassword = prefs.getString("appass", ""); pagePassword = prefs.getString("webpass", "");
  for (int i = 0; i < MAX_SATS; i++) {
    const String k = "s" + String(i);
    Tle t;
    if (prefs.getBytesLength(k.c_str()) == sizeof(Tle)) {
      prefs.getBytes(k.c_str(), &t, sizeof(Tle));
      if (t.id == satId(s, i)) tles[i] = t;
    }
  }
}

// ==== Downloads (network task only) ====
struct Turn {
  Turn() { xSemaphoreTake(downloading, portMAX_DELAY); downloadingNow = true; }
  ~Turn() { downloadingNow = false; xSemaphoreGive(downloading); }
};
static bool getJson(const String &url, JsonDocument &doc, JsonDocument *filter = nullptr) {
  if (WiFi.status() != WL_CONNECTED) return false;
  Turn turn;
  WiFiClientSecure client;
  client.setInsecure();  // public read-only data; the server is not verified
  client.setTimeout(12);
  HTTPClient http;
  http.setTimeout(12000);
  http.useHTTP10(true);  // lets the JSON be read straight from the connection
  if (!http.begin(client, url)) return false;
  http.addHeader("User-Agent", AGENT);
  const int code = http.GET();
  bool ok = false;
  if (code == 200)
    ok = !(filter ? deserializeJson(doc, http.getStream(), DeserializationOption::Filter(*filter))
                  : deserializeJson(doc, http.getStream()));
  http.end();
  Serial.printf("[HTTP] %d %s\n", code, ok ? "ok" : url.c_str());
  return ok;
}
// CelesTrak asks for each download no more than once per two hours. We ask
// twice a day, and wait two hours after any refusal.
static int fetchTle(int i, const Settings &s) {  // 1 got it, 0 refused, -1 not reached
  const uint32_t id = satId(s, i);
  if (!id || WiFi.status() != WL_CONNECTED) return 0;
  Turn turn;
  WiFiClientSecure client;
  client.setInsecure();  // public read-only data; the server is not verified
  client.setTimeout(12);
  HTTPClient http;
  http.setTimeout(12000);
  if (!http.begin(client, "https://celestrak.org/NORAD/elements/gp.php?CATNR=" + String(id) + "&FORMAT=TLE")) return 0;
  http.addHeader("User-Agent", AGENT);
  const int code = http.GET();
  String body = code == 200 ? http.getString() : String();
  http.end();
  Serial.printf("[TLE] %u %d\n", (unsigned)id, code);
  const int a = body.indexOf("\n1 "), b = body.indexOf("\n2 ");
  if (code < 0) return -1;
  if (a < 0 || b < 0) return 0;
  Tle t;
  t.id = id;
  String l1 = body.substring(a + 1, a + 70), l2 = body.substring(b + 1, b + 70);
  strlcpy(t.l1, l1.c_str(), sizeof(t.l1));
  strlcpy(t.l2, l2.c_str(), sizeof(t.l2));
  if (!tleLineOk(t.l1, '1') || !tleLineOk(t.l2, '2')) return 0;
  strlcpy(t.name, satLabel(s, i), sizeof(t.name));
  t.fetched = time(nullptr);
  xSemaphoreTake(guard, portMAX_DELAY);
  const bool wanted = satId(settings, i) == id;
  if (wanted) { tles[i] = t; orbitVersion++; }
  xSemaphoreGive(guard);
  if (wanted) saveTle(i);
  passWanted = true;
  redraw = true;
  return 1;
}
static bool fetchWeather() {
  const Settings s = snapshot();
  JsonDocument doc;
  String url = "https://api.open-meteo.com/v1/forecast?latitude=" + String(s.lat, 5) + "&longitude=" + String(s.lon, 5) +
               "&current=temperature_2m,apparent_temperature,relative_humidity_2m,weather_code,cloud_cover,"
               "wind_speed_10m,wind_direction_10m,is_day"
               "&hourly=cloud_cover,precipitation_probability,relative_humidity_2m&forecast_hours=36"
               "&daily=temperature_2m_max,temperature_2m_min,weather_code,precipitation_probability_max&forecast_days=4"
               "&timeformat=unixtime&timezone=auto";
  if (!s.units) url += "&temperature_unit=fahrenheit&wind_speed_unit=mph";
  if (!getJson(url, doc) || doc["current"]["temperature_2m"].isNull()) return false;
  static Weather w;
  w = Weather();
  w.ok = true;
  w.metric = s.units;
  w.fetched = time(nullptr);
  JsonObject c = doc["current"];
  w.temp = c["temperature_2m"] | 0.0f;
  w.feels = c["apparent_temperature"] | 0.0f;
  w.humidity = c["relative_humidity_2m"] | 0;
  w.code = c["weather_code"] | 0;
  w.cloud = c["cloud_cover"] | 0;
  w.wind = c["wind_speed_10m"] | 0.0f;
  w.windDir = c["wind_direction_10m"] | 0;
  w.isDay = (c["is_day"] | 1) == 1;
  JsonObject h = doc["hourly"], d = doc["daily"];
  w.hours = min((int)h["time"].size(), WX_HOURS);
  for (int i = 0; i < w.hours; i++) {
    w.hTime[i] = h["time"][i] | 0UL;
    w.hCloud[i] = h["cloud_cover"][i] | 100;
    w.hRain[i] = h["precipitation_probability"][i] | 0;
    w.hHumid[i] = h["relative_humidity_2m"][i] | 0;
  }
  w.days = min((int)d["time"].size(), WX_DAYS);
  for (int i = 0; i < w.days; i++) {
    w.dTime[i] = d["time"][i] | 0UL;
    w.high[i] = lroundf(d["temperature_2m_max"][i] | 0.0f);
    w.low[i] = lroundf(d["temperature_2m_min"][i] | 0.0f);
    w.dCode[i] = d["weather_code"][i] | 0;
    w.dRain[i] = d["precipitation_probability_max"][i] | 0;
  }
  const String zone = doc["timezone"] | "";
  const int offset = doc["utc_offset_seconds"] | 0;
  xSemaphoreTake(guard, portMAX_DELAY);
  if (s.lat == settings.lat && s.lon == settings.lon && s.units == settings.units) {
    weather = w;
    if (zone.length() && (zone != zoneName || offset != zoneOffset)) {
      zoneName = zone;
      zoneOffset = offset;
      zoneChanged = true;
    }
  }
  xSemaphoreGive(guard);
  redraw = true;
  return true;
}
// NOAA's planetary K index, observed and forecast, in three hour steps.
static bool fetchKp() {
  JsonDocument doc, filter;
  filter[0]["time_tag"] = true;
  filter[0]["kp"] = true;
  if (!getJson("https://services.swpc.noaa.gov/products/noaa-planetary-k-index-forecast.json", doc, &filter)) return false;
  static KpForecast k;
  k = KpForecast();
  const time_t now = time(nullptr);
  k.fetched = now;
  for (JsonObject row : doc.as<JsonArray>()) {
    const time_t start = utcTime(row["time_tag"] | "");
    if (!start || start + 3 * 3600 <= now || k.count >= KP_SLOTS) continue;
    k.start[k.count] = start;
    k.kp[k.count++] = row["kp"] | 0.0f;
  }
  if (!k.count) return false;
  xSemaphoreTake(guard, portMAX_DELAY);
  kpForecast = k;
  xSemaphoreGive(guard);
  redraw = true;
  return true;
}
static void breathe() { vTaskDelay(1); }
// The soonest pass you could actually see, among all followed satellites.
static void findPasses() {
  const Settings s = snapshot();
  static Tracker tracker;
  static Tle copy;
  Pass best;
  const time_t now = time(nullptr);
  int tried = 0;
  for (int i = 0; i < MAX_SATS; i++) {
    xSemaphoreTake(guard, portMAX_DELAY);
    copy = tles[i];
    xSemaphoreGive(guard);
    if (!copy.id || copy.id != satId(s, i) || tleAgeDays(copy, now) > 14 || !tracker.load(copy)) continue;
    tracker.site(s.lat, s.lon);
    // Only look as far ahead as the best pass found so far.
    const int hours = best.found ? (int)((best.start - now) / 3600) + 1 : 240;
    const Pass p = tracker.next(now - 30, hours, true, breathe);
    if (p.found && (!best.found || p.start < best.start)) best = p;
    tried++;
  }
  xSemaphoreTake(guard, portMAX_DELAY);
  if (s.lat == settings.lat && s.lon == settings.lon) {
    nextPass = best;
    passReady = tried > 0;
  }
  xSemaphoreGive(guard);
  redraw = true;
}
// Runs beside the main loop, so the screens and settings page never wait.
static void networkTask(void *) {
  uint32_t weatherNext = 0, kpNext = 0, tleNext[MAX_SATS] = {};
  for (;;) {
    if (fetchWanted) {
      fetchWanted = false;
      weatherNext = kpNext = millis();
    }
    const time_t now = time(nullptr);
    if (now > 1700000000) {
      if (WiFi.status() == WL_CONNECTED) {
        if ((int32_t)(millis() - weatherNext) >= 0)
          weatherNext = millis() + (fetchWeather() ? 30UL : 3UL) * 60000UL;
        if ((int32_t)(millis() - kpNext) >= 0) kpNext = millis() + (fetchKp() ? 30UL : 5UL) * 60000UL;
        const Settings s = snapshot();
        for (int i = 0; i < MAX_SATS; i++) {
          if (!satId(s, i)) continue;
          xSemaphoreTake(guard, portMAX_DELAY);
          const bool fresh = tles[i].id == satId(s, i) && now - (time_t)tles[i].fetched < 12 * 3600;
          xSemaphoreGive(guard);
          if (fresh || (int32_t)(millis() - tleNext[i]) < 0) continue;
          // Not reaching the server at all is retried soon; a refusal is not.
          tleNext[i] = millis() + 2UL * 3600000UL;
          if (fetchTle(i, s) < 0) tleNext[i] = millis() + 5UL * 60000UL;
          vTaskDelay(pdMS_TO_TICKS(1500));
        }
      }
      xSemaphoreTake(guard, portMAX_DELAY);
      const bool stale = !passReady || (nextPass.found && now > nextPass.end);
      xSemaphoreGive(guard);
      static uint32_t searched = 0;
      if (passWanted || (stale && millis() - searched > 600000UL) || millis() - searched > 3UL * 3600000UL) {
        passWanted = false;
        searched = millis();
        findPasses();
      }
    }
    vTaskDelay(pdMS_TO_TICKS(500));
  }
}

// ==== Wi-Fi ====
static void startAP() {
  if (apMode) return;
  WiFi.mode(WIFI_AP_STA);
  if (apPassword.length() < 8) {  // made once, unique to this clock
    static const char LETTERS[] = "abcdefghjkmnpqrstuvwxyz23456789";
    apPassword = "";
    for (int i = 0; i < 8; i++) apPassword += LETTERS[esp_random() % (sizeof(LETTERS) - 1)];
    prefs.putString("appass", apPassword);
  }
  if (WiFi.softAP("AstroClock-Setup", apPassword.c_str())) {
    apMode = true;
    dns.start(53, "*", WiFi.softAPIP());
    Serial.printf("[Setup] AstroClock-Setup / %s / http://192.168.4.1/\n", apPassword.c_str());
  }
}
static void stopAP() {
  if (!apMode) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_STA);
  apMode = false;
}
static void connectHome() {
  const Settings s = snapshot();
  if (!s.ssid.length()) return;
  WiFi.begin(s.ssid.c_str(), s.password.c_str());
}
static void keepNetwork() {
  static uint32_t lastCheck = 0, lostSince = 0, retried = 0;
  static bool online = false;
  const uint32_t now = millis();
  if (now - lastCheck < 1000) return;
  lastCheck = now;
  if (WiFi.status() == WL_CONNECTED) {
    lostSince = 0;
    if (!online) {
      online = true;
      connectedAt = now;
      fetchWanted = redraw = true;
      MDNS.end();
      if (MDNS.begin("astroclock")) MDNS.addService("http", "tcp", 80);
      Serial.printf("[WiFi] http://%s/\n", WiFi.localIP().toString().c_str());
    }
    if (apMode && now - connectedAt > 10UL * 60000UL) stopAP();
  } else {
    online = false;
    if (!lostSince) lostSince = now;
    // A router may take minutes to come back after a power cut: keep trying.
    if (now - retried > 30000UL) { retried = now; connectHome(); }
    if (!apMode && (!settings.ssid.length() || now - lostSince > 60000UL)) startAP();
  }
}

// ==== Settings page ====
static void reply(JsonDocument &d, int code = 200) {
  String out;
  serializeJson(d, out);
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", out);
}
static void fail(const String &message, int code = 400) { JsonDocument d; d["error"] = message; reply(d, code); }
static void done(const String &message) { JsonDocument d; d["message"] = message; reply(d); }
static bool signedIn() {
  if (!pagePassword.length() || server.authenticate("astro", pagePassword.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "AstroClock", "Password needed");
  return false;
}
// Changes must come from our own page. Other websites cannot add this header.
static bool ownPage() {
  if (!signedIn()) return false;
  if (server.header("X-Astro") == "1") return true;
  fail("Reload the settings page and try again", 403);
  return false;
}
static String hhmm(int m) { char b[16]; snprintf(b, sizeof(b), "%02d:%02d", m / 60, m % 60); return b; }
static void sendState() {
  const Settings s = snapshot();
  xSemaphoreTake(guard, portMAX_DELAY);
  const Pass p = nextPass;
  int orbits = 0;
  double age = -1;
  const time_t now = time(nullptr);
  for (int i = 0; i < MAX_SATS; i++)
    if (tles[i].id && tles[i].id == satId(s, i)) {
      orbits++;
      const double a = tleAgeDays(tles[i], now);
      if (age < 0 || a > age) age = a;
    }
  xSemaphoreGive(guard);
  JsonDocument d;
  const bool online = WiFi.status() == WL_CONNECTED;
  d["version"] = VERSION; d["connected"] = online; d["ip"] = online ? WiFi.localIP().toString() : String("192.168.4.1");
  d["network"] = online ? WiFi.SSID() : String(""); d["locked"] = pagePassword.length() > 0;
  d["siteName"] = s.site; d["lat"] = s.lat; d["lon"] = s.lon;
  d["view"] = s.view; d["rotation"] = s.rotation; d["rotateSeconds"] = s.rotateSeconds; d["leftMode"] = s.leftMode;
  d["scheme"] = s.scheme; d["theme"] = s.theme; d["units"] = s.units; d["closeup"] = s.closeup; d["dateStyle"] = s.dateStyle; d["clock24"] = s.clock24; d["leadingZero"] = s.leadingZero;
  d["motion"] = s.motion; d["lookUp"] = s.lookUp;
  d["ownSat"] = s.ownSat ? String(s.ownSat) : String(""); d["ownName"] = s.ownName;
  d["nightOn"] = s.nightOn; d["nightStart"] = hhmm(s.nightStart); d["nightEnd"] = hhmm(s.nightEnd);
  d["nightLevel"] = s.nightLevel; d["tiltLeft"] = tiltLeft; d["tiltRight"] = tiltRight;
  d["orbits"] = orbits;
  if (age >= 0) d["orbitAge"] = serialized(String(age, 1));
  if (p.found) {
    d["passName"] = p.name; d["passStart"] = (long)p.start; d["passEl"] = (int)lroundf(p.peakEl);
    d["passFrom"] = astro::compass(p.startAz); d["passTo"] = astro::compass(p.endAz);
    d["passMinutes"] = (int)lround((p.end - p.start) / 60.0);
  }
  reply(d);
}
static bool flag(const char *name, bool old) { return server.hasArg(name) ? server.arg(name) == "1" : old; }
static int pick(const char *name, int old, int low, int high) {
  return server.hasArg(name) ? constrain((int)server.arg(name).toInt(), low, high) : old;
}
static int minutesArg(const char *name, int old) {
  int h, m;
  return server.hasArg(name) && sscanf(server.arg(name).c_str(), "%d:%d", &h, &m) == 2 && h >= 0 && h < 24 && m >= 0 && m < 60
             ? h * 60 + m : old;
}
static void saveSettings() {
  Settings s = snapshot();
  const Settings before = s;
  if (server.hasArg("lat") || server.hasArg("lon")) {
    const double lat = server.arg("lat").toDouble(), lon = server.arg("lon").toDouble();
    if (!server.arg("lat").length() || !server.arg("lon").length() || !isfinite(lat) || !isfinite(lon) ||
        fabs(lat) > 90 || fabs(lon) > 180) { fail("Check the latitude and longitude"); return; }
    s.lat = lat; s.lon = lon;
  }
  if (server.hasArg("siteName")) {
    String name = server.arg("siteName");
    name.trim();
    if (!name.length()) { fail("Give the location a name"); return; }
    s.site = name.substring(0, 64);
  }
  if (server.hasArg("ownSat")) {
    String id = server.arg("ownSat");
    id.trim();
    bool ok = id.length() <= 5;  // the orbit format used here holds five digits
    for (unsigned i = 0; i < id.length(); i++) ok = ok && isdigit((uint8_t)id[i]);
    if (!ok) { fail("A catalog number has up to 5 digits"); return; }
    s.ownSat = id.toInt();
    String name = server.arg("ownName");
    name.trim();
    s.ownName = name.length() ? name.substring(0, 11) : String("MY SAT");
  }
  s.view = pick("view", s.view, 0, VIEW_END - 1);
  s.theme = pick("theme", s.theme, 0, THEME_COUNT - 1);
  s.units = pick("units", s.units, 0, 1);
  s.closeup = pick("closeup", s.closeup, 0, 5);
  s.rotation = pick("rotation", s.rotation, 0, (1 << VIEW_END) - 1) & ALL_VIEWS;
  if (s.view == VIEW_ROTATE && !s.rotation) { fail("Tick at least one view to rotate"); return; }
  s.rotateSeconds = pick("rotateSeconds", s.rotateSeconds, 10, 60);
  s.leftMode = pick("leftMode", s.leftMode, 0, 1); s.scheme = pick("scheme", s.scheme, 0, 2);
  s.dateStyle = pick("dateStyle", s.dateStyle, 0, 3);
  s.clock24 = flag("clock24", s.clock24); s.leadingZero = flag("leadingZero", s.leadingZero);
  s.motion = flag("motion", s.motion); s.lookUp = flag("lookUp", s.lookUp);
  s.nightOn = flag("nightOn", s.nightOn);
  s.nightStart = minutesArg("nightStart", s.nightStart); s.nightEnd = minutesArg("nightEnd", s.nightEnd);
  s.nightLevel = pick("nightLevel", s.nightLevel, 0, 2);
  tiltLeft = pick("tiltLeft", tiltLeft, -TILT_MAX, TILT_MAX);
  tiltRight = pick("tiltRight", tiltRight, -TILT_MAX, TILT_MAX);
  const bool moved = s.lat != before.lat || s.lon != before.lon;
  const bool newSat = s.ownSat != before.ownSat || s.ownName != before.ownName;
  xSemaphoreTake(guard, portMAX_DELAY);
  settings = s;
  if (moved) { zoneName = ""; zoneOffset = 0; zoneChanged = true; }
  if (moved || s.units != before.units) weather = Weather();
  if (moved || newSat) { nextPass = Pass(); passReady = false; }
  if (newSat) { tles[BUILT_IN] = Tle(); orbitVersion++; }
  orbitVersion++;
  xSemaphoreGive(guard);
  savePrefs();
  if (moved || newSat) passWanted = true;
  if (moved || newSat || s.units != before.units) fetchWanted = true;
  redraw = true;
  done("Saved. No restart needed.");
}
static void searchPlaces() {
  static uint32_t last = 0;
  String q = server.arg("q");
  q.trim();
  if (q.length() < 3 || q.length() > 100) { fail("Type at least three letters"); return; }
  if (WiFi.status() != WL_CONNECTED) { fail("Connect to Wi-Fi first", 503); return; }
  if (last && millis() - last < 1500) { fail("One moment, then search again", 429); return; }
  last = millis();
  static const char HEX_DIGITS[] = "0123456789ABCDEF";
  String encoded;
  for (unsigned i = 0; i < q.length(); i++) {
    const uint8_t c = q[i];
    if (isalnum(c)) encoded += (char)c;
    else { encoded += '%'; encoded += HEX_DIGITS[c >> 4]; encoded += HEX_DIGITS[c & 15]; }
  }
  JsonDocument filter, doc;
  filter[0]["display_name"] = true; filter[0]["lat"] = true; filter[0]["lon"] = true; filter[0]["address"] = true;
  if (!getJson("https://nominatim.openstreetmap.org/search?format=jsonv2&addressdetails=1&limit=5&q=" + encoded, doc, &filter)) {
    fail("Place search is not available just now", 502);
    return;
  }
  reply(doc);
}
static void scanNetworks() {
  if (WiFi.status() != WL_CONNECTED) WiFi.disconnect(false, false);
  const int n = WiFi.scanNetworks(false, false);
  if (n < 0) { fail("Scan failed. Try again or type the name.", 503); return; }
  JsonDocument d;
  JsonArray list = d["networks"].to<JsonArray>();
  for (int i = 0; i < n && list.size() < 30; i++) {
    const String name = WiFi.SSID(i);
    bool seen = !name.length();
    for (JsonObject o : list) seen = seen || o["ssid"].as<String>() == name;
    if (seen) continue;
    JsonObject o = list.add<JsonObject>();
    o["ssid"] = name; o["rssi"] = WiFi.RSSI(i);
  }
  WiFi.scanDelete();
  reply(d);
}
static void saveWifi() {
  String ssid = server.arg("ssid"), pw = server.arg("password");
  if (!ssid.length() || ssid.length() > 32 || pw.length() > 63 || (pw.length() && pw.length() < 8)) {
    fail("Enter the network name and its password (8 characters or more)");
    return;
  }
  xSemaphoreTake(guard, portMAX_DELAY);
  settings.ssid = ssid;
  settings.password = pw;
  xSemaphoreGive(guard);
  savePrefs();
  done("Saved. Connecting now. The address for this page will appear on the clock.");
  delay(300);
  WiFi.disconnect(false, false);
  connectHome();
}
static void savePassword() {
  const String next = server.arg("password");
  if (next.length() && (next.length() < 6 || next.length() > 32)) { fail("Use 6 to 32 characters"); return; }
  for (unsigned i = 0; i < next.length(); i++)
    if (next[i] < 33 || next[i] > 126) { fail("Use letters, numbers and symbols, without spaces"); return; }
  pagePassword = next;
  prefs.putString("webpass", pagePassword);
  done(next.length() ? "Password saved. Sign in with the name astro." : "Password removed.");
}
static void initWeb() {
  server.on("/", HTTP_GET, []() { if (signedIn()) server.send_P(200, "text/html; charset=utf-8", WEB_UI); });
  server.on("/setup", HTTP_GET, []() { if (signedIn()) server.send_P(200, "text/html; charset=utf-8", WEB_UI); });
  server.on("/api/state", HTTP_GET, []() { if (signedIn()) sendState(); });
  server.on("/api/search", HTTP_GET, []() { if (signedIn()) searchPlaces(); });
  server.on("/api/wifi/scan", HTTP_GET, []() { if (signedIn()) scanNetworks(); });
  server.on("/api/settings", HTTP_POST, []() { if (ownPage()) saveSettings(); });
  server.on("/api/wifi", HTTP_POST, []() { if (ownPage()) saveWifi(); });
  server.on("/api/password", HTTP_POST, []() { if (ownPage()) savePassword(); });
  server.onNotFound([]() {
    if (apMode && server.client().localIP() == WiFi.softAPIP()) {
      server.sendHeader("Location", "http://192.168.4.1/", true);
      server.send(302, "text/plain", "");
    } else server.send(404, "text/plain", "Not found");
  });
  static const char *headers[] = {"X-Astro"};
  server.collectHeaders(headers, 1);
  server.begin();
}

// ==== Screens ====
static int brightnessFor(time_t now, const Settings &s) {
  if (!s.nightOn || now < 1700000000 || s.nightStart == s.nightEnd) return 100;
  struct tm t;
  localtime_r(&now, &t);
  const int m = t.tm_hour * 60 + t.tm_min;
  const bool night = s.nightStart < s.nightEnd ? m >= s.nightStart && m < s.nightEnd : m >= s.nightStart || m < s.nightEnd;
  return !night ? 100 : s.nightLevel == 2 ? 0 : s.nightLevel == 1 ? 25 : 50;
}
static int activeView(const Settings &s) {
  if (s.view != VIEW_ROTATE) return s.view;
  int list[VIEW_END], n = 0;
  for (int i = 0; i < VIEW_END; i++)
    if (s.rotation & (1 << i)) list[n++] = i;
  return n ? list[(millis() / (s.rotateSeconds * 1000UL)) % n] : VIEW_RADAR;
}
// Sun, Moon and planet places are worked out once a minute. Rise, set and moon
// phase times take longer, so one is done per pass of the loop, only when due.
static void places(Frame &f) {
  for (int i = 0; i < astro::BODY_COUNT; i++) f.body[i] = astro::position((astro::Body)i, f.now, f.lat, f.lon);
  f.earthHelio = astro::wrap360(f.body[astro::SUN].lon + 180.0);
  f.moon = astro::moonInfo(f.now);
}
static void oneEvent(Frame &f, int which) {
  time_t *const slot[6] = {&f.sunRise, &f.sunSet, &f.moonRise, &f.moonSet, &f.fullMoon, &f.newMoon};
  if (which < 4)
    *slot[which] = astro::nextCrossing(which < 2 ? astro::SUN : astro::MOON, f.now, f.lat, f.lon, which % 2 == 0);
  else
    *slot[which] = astro::nextPhase(f.now, which == 4 ? 180 : 0);
}
static void updateScreens() {
  static uint32_t lastLeft = 0, lastRight = 0, lastSecond = 0, lastOnline = 0, slowAt = 0, eventsAt = 0, satAt = 0, seenOrbits = 0;
  static int due = 6;  // next rise/set/phase figure to work out
  static uint32_t skyAt = 0;
  static int skyDue = 3;  // stargazing, meteors, aurora
  static double atLat = 999, atLon = 999, metLat = 999, metLon = 999;
  static uint32_t metAt = 0;
  static double dayLat = 999, dayLon = 999;
  static int lastView = -1;
  static bool setupShown = false;
  useTheme(THEME_SPACE);  // until settings and time are known
  static Frame f;
  static Tracker tracker[MAX_SATS];
  const Settings s = snapshot();
  const uint32_t ms = millis();
  const time_t now = time(nullptr);
  const bool haveTime = now > 1700000000;
  if (zoneChanged) {
    zoneChanged = false;
    applyZone();
    xSemaphoreTake(guard, portMAX_DELAY);
    const int offset = zoneOffset;
    xSemaphoreGive(guard);
    prefs.putString("zone", shownZone);
    prefs.putInt("zoneoff", offset);
    redraw = true;
  }
  const bool force = redraw;
  redraw = false;
  const int level = brightnessFor(now, s);
  const bool relight = level != brightness;
  brightness = level;
  colourScheme = s.scheme;
  if (WiFi.status() == WL_CONNECTED) lastOnline = ms;
  const bool needSetup = apMode && WiFi.status() != WL_CONNECTED && (!s.ssid.length() || ms - lastOnline > 120000UL);

  if (seenOrbits != orbitVersion) {
    static Tle copy[MAX_SATS];
    xSemaphoreTake(guard, portMAX_DELAY);
    seenOrbits = orbitVersion;
    memcpy(copy, tles, sizeof(copy));
    xSemaphoreGive(guard);
    for (int i = 0; i < MAX_SATS; i++) {
      if (copy[i].id && copy[i].id == satId(s, i)) tracker[i].load(copy[i]);
      else tracker[i] = Tracker();
    }
    satAt = 0;
  }
  // Satellites move fast, so their places are refreshed every second.
  if (haveTime && (force || !satAt || ms - satAt >= 1000UL)) {
    satAt = ms ? ms : 1;
    f.satCount = MAX_SATS;
    f.haveOrbits = false;
    f.lead = -1;
    bool overNow = false;
    xSemaphoreTake(guard, portMAX_DELAY);
    static Tle ages[MAX_SATS];
    memcpy(ages, tles, sizeof(ages));
    f.pass = nextPass;
    f.passReady = passReady;
    xSemaphoreGive(guard);
    const bool dark = astro::position(astro::SUN, now, s.lat, s.lon).alt < -6;
    for (int i = 0; i < MAX_SATS; i++) {
      f.sat[i] = SatNow();
      strlcpy(f.satName[i], satLabel(s, i), sizeof(f.satName[i]));
      if (!tracker[i].ok() || tleAgeDays(ages[i], now) > 14) continue;
      tracker[i].site(s.lat, s.lon);
      f.sat[i] = tracker[i].at(now);
      if (!f.sat[i].ok) continue;
      f.haveOrbits = true;
      if (f.lead < 0 || f.sat[i].el > f.sat[f.lead].el) f.lead = i;
      if (dark && f.sat[i].sunlit && f.sat[i].el >= 10) overNow = true;
    }
    // With nothing overhead, the first in the list (the Space Station) leads.
    if (f.lead >= 0 && f.sat[f.lead].el <= 0 && f.sat[0].ok) f.lead = 0;
    f.trailCount = 0;
    if (f.lead >= 0)
      for (int k = 0; k < 12; k++) {
        const SatNow n = tracker[f.lead].at(now + k * 45, false);
        f.trailEl[k] = n.el; f.trailAz[k] = n.az;
        f.trailCount = k + 1;
      }
    f.lookUp = s.lookUp && overNow;
  }
  f.look.clock24 = s.clock24; f.look.leadingZero = s.leadingZero; f.look.motion = s.motion; f.look.dateStyle = s.dateStyle;
  f.now = now; f.ms = s.motion ? (ms ? ms : 1) : 0; f.lat = s.lat; f.lon = s.lon;
  const int view = activeView(s);
  // The close-up tour moves to the next planet each time its turn comes round.
  static int tour = 0, planetDue = 0, planet = -1;
  static uint32_t tourAt = 0;
  if (view == VIEW_CLOSEUP && (lastView != VIEW_CLOSEUP || (s.view == VIEW_CLOSEUP && ms - tourAt >= s.rotateSeconds * 1000UL))) {
    tour = (tour + 1) % 5;
    tourAt = ms;
  }
  const int wantPlanet = s.closeup ? astro::MERCURY + s.closeup - 1 : astro::MERCURY + tour;
  if (wantPlanet != planet) {
    planet = f.planet = wantPlanet;
    f.planetRise = f.planetSet = 0;
    planetDue = 2;
    redraw = true;
  }
  // Coloured tints need dark ground, so the pale themes step aside for them.
  const int theme = s.scheme && lightTheme(s.theme) ? THEME_SPACE : s.theme;
  const float sunAlt = haveTime ? f.body[astro::SUN].alt : -30;
  struct tm local;
  localtime_r(&now, &local);
  useTheme(theme, sunAlt, local.tm_hour < 12);
  partialRedraw = lightTheme(theme);
  // Send everything now and then, in case a screen ever picked up a glitch.
  static uint32_t wholeAt = 0;
  if (ms - wholeAt >= 600000UL) { wholeAt = ms; leftTiles.known = rightTiles.known = false; }
  f.look.theme = theme;
  static int figureTurn = 0;
  static uint32_t figureAt = 0;
  bool newFigure = false;
  if (view == VIEW_SKYMAP && (lastView != VIEW_SKYMAP || (s.view == VIEW_SKYMAP && ms - figureAt >= s.rotateSeconds * 1000UL))) {
    figureTurn++;
    figureAt = ms;
    newFigure = true;
  }
  if (haveTime && (newFigure || !f.skymap.when || s.lat != atLat || s.lon != atLon)) {
    f.skymap = chooseFigure(now, s.lat, s.lon, figureTurn);
    redraw = true;
  }
  static int sunOfDay = -1;
  if (haveTime && ((f.sunday.next && now >= f.sunday.next) || local.tm_yday != sunOfDay || s.lat != dayLat || s.lon != dayLon)) {
    struct tm day = local;
    day.tm_hour = day.tm_min = day.tm_sec = 0;
    day.tm_isdst = -1;
    f.sunday = sunDay(now, mktime(&day), s.lat, s.lon);
    dayLat = s.lat; dayLon = s.lon;
    sunOfDay = local.tm_yday;
    redraw = true;
  }
  if (haveTime) {
    xSemaphoreTake(guard, portMAX_DELAY);
    f.wx = weather;
    static KpForecast kp;
    kp = kpForecast;
    xSemaphoreGive(guard);
    f.clouds = f.wx.ok && now - f.wx.fetched < 3 * 3600 ? f.wx.cloud : -1;
    // The sky forecasts are redone each minute, or at once when new data lands.
    static time_t wxSeen = 0, kpSeen = 0;
    if (!skyAt || ms - skyAt >= 60000UL || wxSeen != f.wx.fetched || kpSeen != kp.fetched || s.lat != atLat || s.lon != atLon) {
      skyAt = ms ? ms : 1;
      wxSeen = f.wx.fetched;
      kpSeen = kp.fetched;
      skyDue = 0;
    }
    const bool moved = s.lat != atLat || s.lon != atLon;
    if (moved || !slowAt || ms - slowAt >= 60000UL) {
      slowAt = ms ? ms : 1;
      places(f);
    }
    if (moved || !eventsAt || ms - eventsAt >= 600000UL) {
      eventsAt = ms ? ms : 1;
      atLat = s.lat; atLon = s.lon;
      due = 0;
      planetDue = 2;
    }
    if (skyDue < 3) {  // one per pass of the loop, so the screens keep moving
      if (skyDue == 0) {
        f.night = rateNight(f.wx, now, s.lat, s.lon);
        f.upTonight = 0;
        for (int i = astro::MERCURY; f.night.dark && i < astro::BODY_COUNT; i++)
          if (astro::position((astro::Body)i, f.night.best, s.lat, s.lon).alt > 10) f.upTonight |= 1 << i;
      } else if (skyDue == 1) {
        if (f.meteor.which < 0 || now - f.meteor.peak > 18 * 3600 || s.lat != metLat || s.lon != metLon || ms - metAt >= 3600000UL) {
          f.meteor = nextShower(now, s.lat, s.lon);
          metAt = ms; metLat = s.lat; metLon = s.lon;
        }
      } else {
        f.aurora = readAurora(kp, now, s.lat, s.lon);
        redraw = true;
      }
      skyDue++;
    } else if (due < 6) {
      oneEvent(f, due++);
      if (due == 6) redraw = true;
    } else if (planetDue) {
      time_t &slot = planetDue == 2 ? f.planetRise : f.planetSet;
      slot = astro::nextCrossing((astro::Body)f.planet, now, s.lat, s.lon, planetDue == 2);
      if (!--planetDue) redraw = true;
    }
  }
  // The Apollo computer shows its lamps for a few seconds as each screen starts.
  static uint32_t viewAt = 0;
  static bool lampsShown = false;
  if (view != lastView) viewAt = ms;
  f.lampPage = theme == THEME_AGC && ms - viewAt < 3000UL;
  const bool lampFlip = f.lampPage != lampsShown;
  lampsShown = f.lampPage;
  f.lamps = (downloadingNow ? LAMP_UPLINK : 0) |
            (weatherFresh(f) && f.wx.temp <= (f.wx.metric ? 0 : 32) ? LAMP_TEMP : 0) |
            (WiFi.status() != WL_CONNECTED ? LAMP_NOATT : 0) | (level < 100 ? LAMP_STBY : 0) |
            (!f.passReady ? LAMP_PROG : 0) | (f.lookUp ? LAMP_ALT : 0) | (!weatherFresh(f) || !f.haveOrbits ? LAMP_OPR : 0) |
            (f.lead >= 0 && f.sat[f.lead].el > 0 ? LAMP_TRACKER : 0);
  const bool live = view == VIEW_RADAR || view == VIEW_PASS || f.lookUp;
  const bool heavy = view == VIEW_SUN || view == VIEW_CLOSEUP || view == VIEW_AURORA;
  const uint32_t every = !s.motion ? (live ? 1000UL : 20000UL) : (view == VIEW_PASS || view == VIEW_METEORS || f.lookUp) ? 200UL : heavy ? 500UL : 300UL;
  const bool drawRightNow = force || relight || view != lastView || needSetup != setupShown || (!needSetup && ms - lastRight >= every);
  const bool ticking = (s.leftMode == 0 && (view == VIEW_PASS || view == VIEW_RADAR || view == VIEW_HORIZON)) ||
                       theme == THEME_AGC || (s.leftMode == 1 && (theme == THEME_HUD || theme == THEME_MINIMAL));
  const bool drawLeftNow = force || relight || lampFlip || view != lastView ||
                           ((uint32_t)now != lastSecond && (ticking || now % 60 == 0 || ms - lastLeft >= 5000));
  if (!drawRightNow && !drawLeftNow) return;
  f.address[0] = 0;
  if (WiFi.status() == WL_CONNECTED && ms - connectedAt < 30000UL)
    strlcpy(f.address, WiFi.localIP().toString().c_str(), sizeof(f.address));
  if (drawLeftNow) {
    lastLeft = ms; lastSecond = now;
    if (!haveTime) present(leftTft, [](Adafruit_GFX &t) { message(t, "ASTRO", "CLOCK"); });
    else present(leftTft, [&](Adafruit_GFX &t) {
      // Until the welcome address has gone, the plain space clock shows it.
      if (s.leftMode == 1 || f.address[0]) drawSpaceClock(t, f);
      else drawLeft(t, view, f);
    });
  }
  if (drawRightNow) {
    lastRight = ms; setupShown = needSetup;
    if (needSetup) present(rightTft, [&](Adafruit_GFX &t) { drawSetup(t, apPassword); });
    else if (!haveTime) present(rightTft, [](Adafruit_GFX &t) { message(t, "SYNCING", "TIME"); });
    else present(rightTft, [&](Adafruit_GFX &t) { drawRight(t, view, f); });
  }
  lastView = view;
}
// Holding the BOOT button for five seconds removes a forgotten page password.
static void checkResetButton() {
  static uint32_t since = 0;
  static bool finished = false;
  if (digitalRead(0) == HIGH) { since = 0; finished = false; return; }
  if (!since) { since = millis(); return; }
  if (finished || millis() - since < 5000UL) return;
  finished = true;
  pagePassword = "";
  prefs.remove("webpass");
  present(rightTft, [](Adafruit_GFX &t) { message(t, "PASSWORD", "REMOVED"); });
  delay(3000);
  redraw = true;
}

void setup() {
  useTheme(THEME_SPACE);
  Serial.begin(115200);
  delay(250);
  guard = xSemaphoreCreateMutex();
  downloading = xSemaphoreCreateMutex();
  loadPrefs();
  pinMode(0, INPUT_PULLUP);
  SPI.begin(18, -1, 23, -1);
  pinMode(5, OUTPUT); pinMode(16, OUTPUT);
  digitalWrite(5, HIGH); digitalWrite(16, HIGH);
  rightTft.begin(27000000);
  leftTft.begin(27000000);
  present(rightTft, [](Adafruit_GFX &t) { message(t, "ASTRO", "CLOCK"); });
  present(leftTft, [](Adafruit_GFX &t) { message(t, "ASTRO", "CLOCK"); });
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  // Time sync is started no matter what, so it recovers whenever Wi-Fi does.
  configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
  applyZone();
  connectHome();
  if (!settings.ssid.length()) startAP();
  initWeb();
  xTaskCreatePinnedToCore(networkTask, "network", 16384, nullptr, 1, nullptr, 0);
}
void loop() {
  server.handleClient();
  if (apMode) dns.processNextRequest();
  checkResetButton();
  keepNetwork();
  updateScreens();
  delay(5);
}
