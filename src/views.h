#pragma once
// Everything drawn on the two round screens.
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include "astro.h"
#include "sats.h"

enum View { VIEW_RADAR, VIEW_PASS, VIEW_MOON, VIEW_PLANETS, VIEW_COUNT, VIEW_ROTATE = VIEW_COUNT };

struct Look {
  bool clock24 = false, leadingZero = false, motion = true;
  uint8_t dateStyle = 0;
};
struct Frame {
  Look look;
  time_t now = 0;
  uint32_t ms = 0;
  double lat = 0, lon = 0;
  const char *place = "";
  int satCount = 0;
  SatNow sat[MAX_SATS];
  char satName[MAX_SATS][13] = {};
  int trailCount = 0;            // the lead satellite's next few minutes
  float trailEl[12] = {}, trailAz[12] = {};
  int lead = -1;                 // satellite described on the left screen
  Pass pass;
  bool passReady = false, haveOrbits = false;
  int clouds = -1;
  bool lookUp = false;
  char address[24] = "";
  // Worked out once a minute.
  astro::Position body[astro::BODY_COUNT];
  double earthHelio = 0;
  astro::MoonInfo moon;
  time_t sunRise = 0, sunSet = 0, moonRise = 0, moonSet = 0, fullMoon = 0, newMoon = 0;
};

static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
static constexpr uint16_t SKY = rgb(5, 8, 22), INK = rgb(240, 244, 255), MUTED = rgb(132, 146, 184),
                          GOLD = rgb(255, 206, 110), CYAN = rgb(110, 224, 235), RING = rgb(42, 58, 104),
                          RED = rgb(255, 95, 90), GREEN = rgb(120, 225, 150);

// 0 full colour, 1 amber, 2 night red (keeps your night vision at a telescope).
static void tint(uint16_t *px, int count, int scheme) {
  if (scheme == 0) return;
  for (int i = 0; i < count; i++) {
    const uint16_t c = px[i];
    const int r = c >> 11, g = (c >> 6) & 31, b = c & 31;
    int l = (r * 3 + g * 5 + b * 2) / 10;
    l = l > 31 ? 31 : l;
    px[i] = scheme == 1 ? (uint16_t)((l << 11) | ((l * 5 / 4) << 5)) : (uint16_t)(l << 11);
  }
}

static int textWidth(Adafruit_GFX &t, const char *s) {
  int16_t x, y;
  uint16_t w, h;
  t.getTextBounds(s, 0, 0, &x, &y, &w, &h);
  return w + x;
}
// Centred text with its baseline at y (built-in font: top at y - 7).
static void center(Adafruit_GFX &t, const char *s, int y, const GFXfont *font, uint16_t color, int cx = 120, int size = 1) {
  t.setFont(font);
  t.setTextSize(size);
  t.setTextWrap(false);
  t.setTextColor(color);
  t.setCursor(cx - textWidth(t, s) / 2, font ? y : y - 7 * size);
  t.print(s);
  t.setFont(nullptr);
  t.setTextSize(1);
}
static void timeText(char *out, size_t n, time_t when, const Look &k) {
  struct tm tmv;
  localtime_r(&when, &tmv);
  int h = tmv.tm_hour;
  if (!k.clock24) h = h % 12 ? h % 12 : 12;
  snprintf(out, n, k.leadingZero ? "%02d:%02d" : "%d:%02d", h, tmv.tm_min);
}
static void shortTime(char *out, size_t n, time_t when, const Look &k) {
  if (!when) { strlcpy(out, "--", n); return; }
  struct tm tmv;
  localtime_r(&when, &tmv);
  char b[12];
  timeText(b, sizeof(b), when, k);
  snprintf(out, n, "%s%s", b, k.clock24 ? "" : tmv.tm_hour < 12 ? " AM" : " PM");
}
static void dateText(char *out, size_t n, time_t when, int style) {
  struct tm tmv;
  localtime_r(&when, &tmv);
  const char *f = style == 1 ? "%a %d %b" : style == 2 ? "%m/%d/%Y" : style == 3 ? "%d/%m/%Y" : "%a %b %e";
  strftime(out, n, f, &tmv);
}
static void countdownText(char *out, size_t n, long s) {
  if (s < 0) s = 0;
  if (s >= 3600) snprintf(out, n, "%ldh %02ldm", s / 3600, (s % 3600) / 60);
  else snprintf(out, n, "%ld:%02ld", s / 60, s % 60);
}
static void stars(Adafruit_GFX &t, uint32_t ms) {
  t.fillScreen(SKY);
  uint32_t r = 2463534242u;
  for (int i = 0; i < 70; i++) {
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    const int x = r % 240, y = (r >> 9) % 240;
    const bool twinkle = ms && ((ms / 400 + i) % 17 == 0);
    t.drawPixel(x, y, twinkle ? INK : (i % 5 ? RING : MUTED));
  }
}
static void message(Adafruit_GFX &t, const char *a, const char *b) {
  stars(t, 0);
  center(t, a, 112, &FreeSansBold12pt7b, GOLD);
  center(t, b, 142, &FreeSansBold12pt7b, INK);
}
static void drawSetup(Adafruit_GFX &t, const String &password) {
  stars(t, 0);
  center(t, "SET UP", 46, &FreeSansBold12pt7b, GOLD);
  center(t, "Join this Wi-Fi:", 76, nullptr, MUTED);
  center(t, "AstroClock-Setup", 103, &FreeSansBold9pt7b, INK);
  center(t, "Password:", 126, nullptr, MUTED);
  center(t, password.c_str(), 158, &FreeSansBold12pt7b, CYAN);
  center(t, "Then open", 182, nullptr, MUTED);
  center(t, "192.168.4.1", 207, &FreeSansBold9pt7b, INK);
}
static void moonDisc(Adafruit_GFX &t, int cx, int cy, int r, double elongation, bool south) {
  const double k = cos(elongation * astro::D2R);
  const bool waxing = elongation < 180.0;
  for (int dy = -r; dy <= r; dy++) {
    const int half = (int)lround(sqrt((double)r * r - dy * dy));
    t.drawFastHLine(cx - half, cy + dy, half * 2 + 1, rgb(38, 42, 60));
    const int edge = (int)lround(half * k);  // where day meets night
    int a = waxing ? edge : -half, b = waxing ? half : -edge;
    if (south) { const int old = a; a = -b; b = -old; }
    if (b >= a) t.drawFastHLine(cx + a, cy + dy, b - a + 1, rgb(226, 224, 208));
  }
  // The darker seas, so it reads as the Moon rather than a plain disc.
  static const int8_t SEAS[][3] = {{-30, -38, 20}, {12, -42, 13}, {28, -14, 17}, {46, 8, 10}, {-48, 0, 18}, {-22, 30, 11}, {6, -6, 9}};
  for (auto &s : SEAS) {
    const int mx = cx + (south ? -s[0] : s[0]) * r / 100, my = cy + (south ? -s[1] : s[1]) * r / 100, mr = max(1, s[2] * r / 100);
    const double edge = k * sqrt(max(0.0, (double)r * r - (double)(my - cy) * (my - cy)));
    double dx = mx - cx;
    if (south) dx = -dx;
    const bool day = waxing ? dx - mr > edge : dx + mr < -edge;
    const bool night = waxing ? dx + mr < edge : dx - mr > -edge;
    if (day) t.fillCircle(mx, my, mr, rgb(184, 184, 176));
    else if (night) t.fillCircle(mx, my, mr, rgb(30, 33, 48));  // faint earthshine
  }
}

// ==== Left screen ====
static void bigTime(Adafruit_GFX &t, const Frame &f, int y) {
  char b[12];
  timeText(b, sizeof(b), f.now, f.look);
  center(t, b, y, &FreeSansBold24pt7b, INK);
}
static void drawSpaceClock(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  // The rim is a 24 hour ring: gold while the Sun is up. Midnight is at the bottom.
  struct tm tmv;
  localtime_r(&f.now, &tmv);
  const int nowMin = tmv.tm_hour * 60 + tmv.tm_min;
  auto minuteOf = [](time_t v) { struct tm x; localtime_r(&v, &x); return x.tm_hour * 60 + x.tm_min; };
  const int rise = f.sunRise ? minuteOf(f.sunRise) : -1, set = f.sunSet ? minuteOf(f.sunSet) : -1;
  for (int m = 0; m < 1440; m += 6) {
    const float a = (m / 1440.0f) * 2 * PI + PI / 2;
    const bool day = rise < 0 || set < 0 ? f.body[astro::SUN].alt > 0 : rise < set ? m >= rise && m < set : m >= rise || m < set;
    for (int r = 112; r <= 115; r++) t.drawPixel(120 + lroundf(cosf(a) * r), 120 + lroundf(sinf(a) * r), day ? GOLD : RING);
  }
  const float a = (nowMin / 1440.0f) * 2 * PI + PI / 2;
  t.fillCircle(120 + lroundf(cosf(a) * 113.5f), 120 + lroundf(sinf(a) * 113.5f), 5, INK);
  moonDisc(t, 120, 55, 22, f.moon.elongation, f.lat < 0);
  bigTime(t, f, 132);
  char b[24];
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  center(t, b, 160, &FreeSansBold9pt7b, CYAN);
  char when[16], line[32];
  const bool up = f.body[astro::SUN].alt > -0.833;
  shortTime(when, sizeof(when), up ? f.sunSet : f.sunRise, f.look);
  snprintf(line, sizeof(line), "%s %s", up ? "Sunset" : "Sunrise", when);
  center(t, line, 185, nullptr, MUTED);
  if (f.address[0]) center(t, f.address, 205, nullptr, GREEN);
}
static void leftFrame(Adafruit_GFX &t, const Frame &f, const char *title) {
  stars(t, f.ms);
  t.drawCircle(120, 120, 116, RING);
  bigTime(t, f, 66);
  center(t, title, 92, &FreeSansBold9pt7b, GOLD);
}
static void row(Adafruit_GFX &t, int y, const char *label, const char *value, int inset = 36) {
  t.setFont(nullptr);
  t.setTextColor(MUTED);
  t.setCursor(inset, y + 4);
  t.print(label);
  t.setTextSize(2);
  t.setTextColor(INK);
  t.setCursor(240 - inset - textWidth(t, value), y);
  t.print(value);
  t.setTextSize(1);
}
static void drawLeft(Adafruit_GFX &t, int view, const Frame &f) {
  char a[48], b[32];
  if (view == VIEW_RADAR) {
    const bool have = f.lead >= 0 && f.sat[f.lead].ok;
    leftFrame(t, f, have ? f.satName[f.lead] : "SATELLITES");
    if (!have) { center(t, "Waiting for orbit data", 140, nullptr, MUTED); return; }
    const SatNow &s = f.sat[f.lead];
    snprintf(a, sizeof(a), "%.0f km", s.altitude); row(t, 108, "HEIGHT", a);
    snprintf(a, sizeof(a), "%.1f km/s", s.speed); row(t, 134, "SPEED", a);
    snprintf(a, sizeof(a), "%.0f km", s.range); row(t, 160, "AWAY", a);
    center(t, s.el > 0 ? (s.sunlit ? "Above you, in sunlight" : "Above you, in shadow") : "Below your horizon", 200, nullptr, s.el > 0 ? GREEN : MUTED);
  } else if (view == VIEW_PASS) {
    leftFrame(t, f, f.pass.found ? f.pass.name : "NEXT PASS");
    if (!f.pass.found) {
      center(t, !f.haveOrbits ? "Waiting for orbit data" : !f.passReady ? "Working out passes" : "No visible pass", 134, nullptr, MUTED);
      if (f.haveOrbits && f.passReady) center(t, "in the next 10 days", 150, nullptr, MUTED);
      return;
    }
    const bool over = f.now >= f.pass.start;
    center(t, over ? "OVERHEAD NOW" : "rises in", 110, nullptr, over ? GREEN : MUTED);
    countdownText(a, sizeof(a), (long)((over ? f.pass.end : f.pass.start) - f.now));
    center(t, a, 144, &FreeSansBold24pt7b, CYAN);
    struct tm s, n;
    localtime_r(&f.pass.start, &s);
    localtime_r(&f.now, &n);
    shortTime(b, sizeof(b), f.pass.start, f.look);
    char day[8] = "Today";
    if (s.tm_yday != n.tm_yday) strftime(day, sizeof(day), "%a", &s);
    snprintf(a, sizeof(a), "%s %s", day, b);
    center(t, a, 170, &FreeSansBold9pt7b, INK);
    snprintf(a, sizeof(a), "%.0f deg high, %.0f min", f.pass.peakEl, (f.pass.end - f.pass.start) / 60.0);
    center(t, a, 190, nullptr, MUTED);
    if (f.clouds >= 0 && f.pass.start - f.now < 3 * 3600) {
      snprintf(a, sizeof(a), "Cloud now %d%%", f.clouds);
      center(t, a, 204, nullptr, f.clouds < 40 ? GREEN : MUTED);
    }
  } else if (view == VIEW_MOON) {
    leftFrame(t, f, "THE MOON");
    center(t, f.moon.name, 114, &FreeSansBold9pt7b, INK);
    snprintf(a, sizeof(a), "%.0f%%", f.moon.lit * 100); row(t, 126, "LIT", a, 44);
    shortTime(a, sizeof(a), f.moonRise, f.look); row(t, 148, "RISES", a, 36);
    shortTime(a, sizeof(a), f.moonSet, f.look); row(t, 170, "SETS", a, 36);
    const bool full = f.fullMoon && (!f.newMoon || f.fullMoon < f.newMoon);
    const long days = lround(((full ? f.fullMoon : f.newMoon) - f.now) / 86400.0);
    snprintf(a, sizeof(a), "%s moon in %ld day%s", full ? "Full" : "New", days, days == 1 ? "" : "s");
    center(t, a, 208, nullptr, CYAN);
  } else {
    leftFrame(t, f, "PLANETS UP NOW");
    int y = 102, shown = 0;
    for (int i = astro::MERCURY; i < astro::BODY_COUNT; i++) {
      if (f.body[i].alt <= 0) continue;
      snprintf(a, sizeof(a), "%.0f %s", f.body[i].alt, astro::compass(f.body[i].az));
      row(t, y, astro::BODY_NAMES[i], a, 46);
      y += 21;
      shown++;
    }
    if (!shown) center(t, "None above the horizon", 130, nullptr, MUTED);
    center(t, f.body[astro::SUN].alt > -6 ? "Too bright to see just now" : "height in degrees", 214, nullptr, MUTED);
  }
}

// ==== Right screen ====
// The whole sky seen from below: centre is straight up, the rim is the horizon.
static void skyPoint(double el, double az, int &x, int &y) {
  const double r = (90.0 - el) / 90.0 * 100.0, a = az * astro::D2R;
  x = 120 + (int)lround(sin(a) * r);
  y = 120 - (int)lround(cos(a) * r);
}
static void skyGrid(Adafruit_GFX &t) {
  t.fillScreen(SKY);
  t.drawCircle(120, 120, 100, MUTED);
  t.drawCircle(120, 120, 67, RING);
  t.drawCircle(120, 120, 33, RING);
  t.drawFastHLine(20, 120, 200, RING);
  t.drawFastVLine(120, 20, 200, RING);
  center(t, "N", 17, nullptr, GOLD);
  center(t, "S", 232, nullptr, MUTED);
  center(t, "E", 123, nullptr, MUTED, 229);
  center(t, "W", 123, nullptr, MUTED, 11);
}
static void label(Adafruit_GFX &t, const char *s, int x, int y, uint16_t color) {
  const int w = strlen(s) * 6;
  int left = x + 7;
  if (left + w > 210) left = x - 7 - w;
  t.setFont(nullptr);
  t.setTextColor(color, SKY);
  t.setCursor(left, y - 3);
  t.print(s);
}
static void drawRadar(Adafruit_GFX &t, const Frame &f) {
  skyGrid(t);
  if (f.ms) {  // the sweep
    const float head = (f.ms % 6000) / 6000.0f * 2 * PI;
    for (int k = 0; k < 14; k++) {
      const float a = head - k * 0.035f;
      t.drawLine(120, 120, 120 + lroundf(sinf(a) * 99), 120 - lroundf(cosf(a) * 99), rgb(0, 90 - k * 6, 70 - k * 4));
    }
  }
  int px = 0, py = 0;
  bool had = false;
  for (int i = 0; i < f.trailCount; i++) {
    if (f.trailEl[i] < 0) { had = false; continue; }
    int x, y;
    skyPoint(f.trailEl[i], f.trailAz[i], x, y);
    if (had) t.drawLine(px, py, x, y, rgb(70, 130, 150));
    px = x; py = y; had = true;
  }
  if (f.body[astro::MOON].alt > 0) {
    int x, y;
    skyPoint(f.body[astro::MOON].alt, f.body[astro::MOON].az, x, y);
    moonDisc(t, x, y, 6, f.moon.elongation, f.lat < 0);
  }
  int up = 0;
  for (int i = 0; i < f.satCount; i++) {
    if (!f.sat[i].ok || f.sat[i].el <= 0) continue;
    up++;
    int x, y;
    skyPoint(f.sat[i].el, f.sat[i].az, x, y);
    const uint16_t c = f.sat[i].sunlit ? GOLD : CYAN;
    t.fillCircle(x, y, i == f.lead ? 5 : 3, c);
    if (i == f.lead) t.drawCircle(x, y, 8, c);
    label(t, f.satName[i], x, y, INK);
  }
  if (!f.haveOrbits) center(t, "Waiting for orbits", 150, nullptr, MUTED);
  else if (!up) center(t, "Sky is clear of", 152, nullptr, MUTED), center(t, "tracked satellites", 164, nullptr, MUTED);
}
static void drawPassPath(Adafruit_GFX &t, const Frame &f) {
  skyGrid(t);
  if (!f.pass.found) {
    center(t, "NO PASS", 116, &FreeSansBold12pt7b, MUTED);
    center(t, "to show yet", 136, nullptr, MUTED);
    return;
  }
  int px, py, x, y;
  skyPoint(max(0.0f, f.pass.el[0]), f.pass.az[0], px, py);
  t.fillCircle(px, py, 4, GREEN);
  for (int i = 1; i < Pass::POINTS; i++) {
    skyPoint(max(0.0f, f.pass.el[i]), f.pass.az[i], x, y);
    t.drawLine(px, py, x, y, CYAN);
    t.drawLine(px + 1, py, x + 1, y, CYAN);
    px = x; py = y;
  }
  t.fillCircle(px, py, 4, RED);
  // A dot runs along the path: live during the pass, a preview before it.
  float u = f.ms ? (f.ms % 5000) / 5000.0f : 0.5f;
  if (f.now >= f.pass.start && f.now <= f.pass.end) u = (float)(f.now - f.pass.start) / max(1L, (long)(f.pass.end - f.pass.start));
  const float p = u * (Pass::POINTS - 1);
  const int i = min((int)p, Pass::POINTS - 2);
  int x0, y0, x1, y1;
  skyPoint(max(0.0f, f.pass.el[i]), f.pass.az[i], x0, y0);
  skyPoint(max(0.0f, f.pass.el[i + 1]), f.pass.az[i + 1], x1, y1);
  t.fillCircle(x0 + lroundf((x1 - x0) * (p - i)), y0 + lroundf((y1 - y0) * (p - i)), 5, GOLD);
  char a[32];
  snprintf(a, sizeof(a), "Look %s, then %s", astro::compass(f.pass.startAz), astro::compass(f.pass.endAz));
  t.fillRect(120 - (int)strlen(a) * 3 - 4, 190, strlen(a) * 6 + 8, 12, SKY);
  center(t, a, 199, nullptr, INK);
}
static void drawMoon(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  moonDisc(t, 120, 120, 96, f.moon.elongation, f.lat < 0);
}
static void drawPlanets(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  static const int RADIUS[] = {24, 42, 60, 78, 94, 110};  // Mercury, Venus, Earth, Mars, Jupiter, Saturn
  static const uint16_t COLOR[] = {rgb(186, 170, 150), rgb(255, 224, 150), rgb(90, 170, 255),
                                   rgb(255, 110, 80), rgb(224, 184, 140), rgb(236, 214, 150)};
  static const char *const SHORT[] = {"Me", "V", "E", "Ma", "J", "S"};
  static const int BODY[] = {astro::MERCURY, astro::VENUS, -1, astro::MARS, astro::JUPITER, astro::SATURN};
  for (int i = 0; i < 6; i++) t.drawCircle(120, 120, RADIUS[i], RING);
  t.fillCircle(120, 120, 9, GOLD);
  for (int k = 0; k < 8 && f.ms; k++) {
    const float a = k * PI / 4 + (f.ms % 8000) / 8000.0f * PI / 2;
    t.drawLine(120 + lroundf(cosf(a) * 11), 120 + lroundf(sinf(a) * 11), 120 + lroundf(cosf(a) * 15), 120 + lroundf(sinf(a) * 15), GOLD);
  }
  for (int i = 0; i < 6; i++) {
    const double lon = (BODY[i] < 0 ? f.earthHelio : f.body[BODY[i]].helioLon) * astro::D2R;
    const int x = 120 + (int)lround(cos(lon) * RADIUS[i]), y = 120 - (int)lround(sin(lon) * RADIUS[i]);
    const int r = i == 4 ? 7 : i == 5 ? 6 : i == 0 ? 3 : 5;
    t.fillCircle(x, y, r, COLOR[i]);
    if (i == 5) t.drawLine(x - 10, y + 3, x + 10, y - 3, COLOR[i]);
    if (i == 2) t.drawCircle(x, y, r + 3, INK);
    t.setFont(nullptr);
    t.setTextColor(INK);
    int tx = x + r + 2, ty = y - 10;
    if (tx > 200) tx = x - r - 2 - (int)strlen(SHORT[i]) * 6;
    if (ty < 16) ty = y + 6;
    t.setCursor(tx, ty);
    t.print(SHORT[i]);
  }
}
static void drawRight(Adafruit_GFX &t, int view, const Frame &f) {
  if (f.lookUp) view = VIEW_RADAR;
  if (view == VIEW_RADAR) drawRadar(t, f);
  else if (view == VIEW_PASS) drawPassPath(t, f);
  else if (view == VIEW_MOON) drawMoon(t, f);
  else drawPlanets(t, f);
  if (f.lookUp) {
    const bool on = !f.ms || (f.ms / 600) % 2 == 0;
    t.fillRoundRect(62, 34, 116, 26, 13, on ? GOLD : SKY);
    center(t, "LOOK UP!", 53, &FreeSansBold9pt7b, on ? SKY : GOLD);
  }
}
