#pragma once
// Everything drawn on the two round screens.
#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>
#include "astro.h"
#include "sats.h"
#include "sky.h"
#include "band_canvas.h"

// Rotate keeps the number 4 so that settings saved by 1.0 still mean the same.
enum View { VIEW_RADAR, VIEW_PASS, VIEW_MOON, VIEW_PLANETS, VIEW_ROTATE, VIEW_SUN, VIEW_CLOSEUP,
            VIEW_WEATHER, VIEW_STARS, VIEW_METEORS, VIEW_AURORA, VIEW_END };
static constexpr int ALL_VIEWS = ((1 << VIEW_END) - 1) & ~(1 << VIEW_ROTATE);
enum Theme { THEME_SPACE, THEME_MISSION, THEME_BRASS, THEME_CHART, THEME_COUNT };

struct Look {
  bool clock24 = false, leadingZero = false, motion = true;
  uint8_t dateStyle = 0, theme = 0;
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
  Weather wx;
  Night night;
  int upTonight = 0;             // planets above the horizon at the best hour, one bit each
  Meteors meteor;
  Aurora aurora;
  int planet = astro::VENUS;     // the one shown close up
  time_t planetRise = 0, planetSet = 0;
  // Worked out once a minute.
  astro::Position body[astro::BODY_COUNT];
  double earthHelio = 0;
  astro::MoonInfo moon;
  time_t sunRise = 0, sunSet = 0, moonRise = 0, moonSet = 0, fullMoon = 0, newMoon = 0;
};

static constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
  return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
}
struct Palette { uint16_t sky, ink, muted, gold, cyan, ring, red, green; };
static const Palette PALETTES[THEME_COUNT] = {
    // Deep Space
    {rgb(5, 8, 22), rgb(240, 244, 255), rgb(132, 146, 184), rgb(255, 206, 110), rgb(110, 224, 235), rgb(42, 58, 104), rgb(255, 95, 90), rgb(120, 225, 150)},
    // Mission Control
    {rgb(0, 14, 8), rgb(208, 255, 214), rgb(88, 168, 112), rgb(255, 190, 64), rgb(72, 255, 148), rgb(18, 78, 44), rgb(255, 100, 80), rgb(160, 255, 90)},
    // Brass Orrery
    {rgb(34, 21, 12), rgb(250, 236, 205), rgb(184, 154, 108), rgb(236, 184, 82), rgb(122, 204, 184), rgb(120, 86, 40), rgb(230, 100, 70), rgb(160, 210, 120)},
    // Star Chart
    {rgb(238, 228, 202), rgb(24, 32, 66), rgb(104, 98, 110), rgb(162, 80, 16), rgb(22, 86, 130), rgb(190, 172, 130), rgb(176, 40, 40), rgb(30, 112, 64)}};
static uint16_t SKY, INK, MUTED, GOLD, CYAN, RING, RED, GREEN;
static int THEME = THEME_SPACE;
static void useTheme(int theme) {
  THEME = theme;
  const Palette &p = PALETTES[theme];
  SKY = p.sky; INK = p.ink; MUTED = p.muted; GOLD = p.gold; CYAN = p.cyan; RING = p.ring; RED = p.red; GREEN = p.green;
}
static uint16_t blend(uint16_t a, uint16_t b, float f) {
  const int r = (a >> 11) + ((int)(b >> 11) - (a >> 11)) * f;
  const int g = ((a >> 5) & 63) + ((int)((b >> 5) & 63) - ((a >> 5) & 63)) * f;
  const int bl = (a & 31) + ((int)(b & 31) - (a & 31)) * f;
  return (r << 11) | (g << 5) | bl;
}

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
// The background: stars, a radar-room grid, warm dust or an inked chart.
static void stars(Adafruit_GFX &t, uint32_t ms) {
  t.fillScreen(SKY);
  if (THEME == THEME_MISSION) {
    for (int v = 20; v < 240; v += 40) {
      for (int k = 0; k < 240; k += 4) { t.drawPixel(v, k, RING); t.drawPixel(k, v, RING); }
    }
    return;
  }
  uint32_t r = 2463534242u;
  for (int i = 0; i < 70; i++) {
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    const int x = r % 240, y = (r >> 9) % 240;
    const bool twinkle = ms && THEME != THEME_CHART && ((ms / 400 + i) % 17 == 0);
    if (THEME == THEME_CHART) t.drawPixel(x, y, i % 5 ? RING : MUTED);
    else t.drawPixel(x, y, twinkle ? INK : (i % 5 ? RING : MUTED));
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
static void clockDeepSpace(Adafruit_GFX &t, const Frame &f) {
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
static void sunLine(Adafruit_GFX &t, const Frame &f, int y) {
  char when[16], line[32];
  const bool up = f.body[astro::SUN].alt > -0.833;
  shortTime(when, sizeof(when), up ? f.sunSet : f.sunRise, f.look);
  snprintf(line, sizeof(line), "%s %s", up ? "Sunset" : "Sunrise", when);
  center(t, line, y, nullptr, MUTED);
}
static void spoke(Adafruit_GFX &t, float turn, int r0, int r1, uint16_t color) {
  const float a = turn * 2 * PI;
  t.drawLine(120 + lroundf(sinf(a) * r0), 120 - lroundf(cosf(a) * r0), 120 + lroundf(sinf(a) * r1), 120 - lroundf(cosf(a) * r1), color);
}
static void clockMission(Adafruit_GFX &t, const Frame &f) {
  stars(t, 0);
  struct tm tmv;
  localtime_r(&f.now, &tmv);
  for (int i = 0; i < 60; i++) {
    const bool done = i <= tmv.tm_sec;
    for (int w = -1; w <= 1; w++) spoke(t, i / 60.0f + w * 0.0022f, i % 5 ? 109 : 105, 116, done ? CYAN : RING);
  }
  center(t, "MISSION TIME", 52, nullptr, GOLD);
  t.fillRect(30, 76, 180, 56, SKY);
  bigTime(t, f, 118);
  char b[32];
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  center(t, b, 150, &FreeSansBold9pt7b, CYAN);
  struct tm u;
  gmtime_r(&f.now, &u);
  snprintf(b, sizeof(b), "UTC %02d:%02d:%02d", u.tm_hour, u.tm_min, u.tm_sec);
  center(t, b, 170, nullptr, INK);
  snprintf(b, sizeof(b), "JD %.3f", f.now / 86400.0 + 2440587.5);
  center(t, b, 186, nullptr, MUTED);
  if (f.address[0]) center(t, f.address, 204, nullptr, GREEN);
}
static void brassRim(Adafruit_GFX &t) {
  for (int r = 112; r <= 119; r++) t.drawCircle(120, 120, r, blend(RING, GOLD, r == 115 || r == 116 ? 0.9f : 0.25f));
  t.drawCircle(120, 120, 108, RING);
}
static void hand(Adafruit_GFX &t, float turn, int len, int half, uint16_t color) {
  const float a = turn * 2 * PI, s = sinf(a), c = cosf(a);
  const int tx = 120 + lroundf(s * len), ty = 120 - lroundf(c * len);
  t.fillTriangle(tx, ty, 120 + lroundf(c * half), 120 + lroundf(s * half), 120 - lroundf(c * half), 120 - lroundf(s * half), color);
  t.drawLine(120, 120, 120 - lroundf(s * 16), 120 + lroundf(c * 16), color);
}
static void clockBrass(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  brassRim(t);
  struct tm tmv;
  localtime_r(&f.now, &tmv);
  for (int i = 0; i < 60; i++) spoke(t, i / 60.0f, i % 5 ? 104 : 99, 107, i % 5 ? RING : GOLD);
  center(t, "XII", 40, &FreeSansBold9pt7b, GOLD);
  center(t, "III", 126, &FreeSansBold9pt7b, GOLD, 204);
  center(t, "IX", 126, &FreeSansBold9pt7b, GOLD, 36);
  moonDisc(t, 120, 170, 19, f.moon.elongation, f.lat < 0);
  t.drawCircle(120, 170, 22, GOLD);
  char b[24];
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  center(t, b, 82, nullptr, MUTED);
  if (f.address[0]) center(t, f.address, 208, nullptr, GREEN);
  else center(t, "VI", 213, &FreeSansBold9pt7b, GOLD);
  hand(t, (tmv.tm_hour % 12 + tmv.tm_min / 60.0f) / 12.0f, 56, 6, INK);
  hand(t, tmv.tm_min / 60.0f, 90, 4, INK);
  spoke(t, tmv.tm_sec / 60.0f, 0, 96, CYAN);
  t.fillCircle(120, 120, 6, GOLD);
  t.fillCircle(120, 120, 2, SKY);
}
static void chartRim(Adafruit_GFX &t) {
  t.drawCircle(120, 120, 117, INK);
  t.drawCircle(120, 120, 109, INK);
  for (int i = 0; i < 72; i++) spoke(t, i / 72.0f, i % 6 ? 113 : 109, 117, INK);
}
static void clockChart(Adafruit_GFX &t, const Frame &f) {
  stars(t, 0);
  chartRim(t);
  // The Big Dipper, pointing the way to Polaris.
  static const uint8_t D[][2] = {{56, 74}, {76, 62}, {95, 64}, {113, 72}, {118, 90}, {144, 92}, {150, 70}};
  for (int i = 0; i < 6; i++) t.drawLine(D[i][0], D[i][1], D[i + 1][0], D[i + 1][1], MUTED);
  t.drawLine(D[6][0], D[6][1], D[3][0], D[3][1], MUTED);
  for (auto &p : D) t.fillCircle(p[0], p[1], 3, INK);
  for (int k = 1; k < 9; k += 2) t.drawPixel(150 + k * 2, 70 - k * 3, INK);
  t.fillCircle(170, 40, 4, GOLD);
  center(t, "Polaris", 56, nullptr, MUTED, 182);
  bigTime(t, f, 144);
  char b[24];
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  center(t, b, 170, &FreeSansBold9pt7b, CYAN);
  sunLine(t, f, 189);
  if (f.address[0]) center(t, f.address, 204, nullptr, GREEN);
}
static void drawSpaceClock(Adafruit_GFX &t, const Frame &f) {
  if (THEME == THEME_MISSION) clockMission(t, f);
  else if (THEME == THEME_BRASS) clockBrass(t, f);
  else if (THEME == THEME_CHART) clockChart(t, f);
  else clockDeepSpace(t, f);
}
static void leftFrame(Adafruit_GFX &t, const Frame &f, const char *title) {
  stars(t, f.ms);
  if (THEME == THEME_BRASS) brassRim(t);
  else if (THEME == THEME_CHART) chartRim(t);
  else if (THEME == THEME_MISSION) {
    for (int k = 0; k < 4; k++)
      for (int w = 0; w < 3; w++)
        for (int d = -24; d <= 24; d++) {
          const float a = (0.125f + k * 0.25f) * 2 * PI + d * 0.012f;
          t.drawPixel(120 + lroundf(sinf(a) * (115 - w)), 120 - lroundf(cosf(a) * (115 - w)), CYAN);
        }
  } else t.drawCircle(120, 120, 116, RING);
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
static void sunLeft(Adafruit_GFX &t, const Frame &f);
static void weatherLeft(Adafruit_GFX &t, const Frame &f);
static void scoreLeft(Adafruit_GFX &t, const Frame &f);
static void meteorLeft(Adafruit_GFX &t, const Frame &f);
static void auroraLeft(Adafruit_GFX &t, const Frame &f);
static void planetLeft(Adafruit_GFX &t, const Frame &f);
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
  } else if (view == VIEW_SUN) {
    sunLeft(t, f);
  } else if (view == VIEW_CLOSEUP) {
    planetLeft(t, f);
  } else if (view == VIEW_WEATHER) {
    weatherLeft(t, f);
  } else if (view == VIEW_STARS) {
    scoreLeft(t, f);
  } else if (view == VIEW_METEORS) {
    meteorLeft(t, f);
  } else if (view == VIEW_AURORA) {
    auroraLeft(t, f);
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

// Left screens for the Sun and the planet close-up.
static void duration(char *out, size_t n, long seconds) { snprintf(out, n, "%ldh %02ldm", seconds / 3600, (seconds % 3600) / 60); }
static void distanceText(char *out, size_t n, double au) { snprintf(out, n, "%.0f M km", au * 149.598); }
static void sunLeft(Adafruit_GFX &t, const Frame &f) {
  char a[32];
  leftFrame(t, f, "THE SUN");
  shortTime(a, sizeof(a), f.sunRise, f.look); row(t, 106, "RISES", a);
  shortTime(a, sizeof(a), f.sunSet, f.look); row(t, 128, "SETS", a);
  if (f.sunRise && f.sunSet) {
    long len = (long)(f.sunSet - f.sunRise);
    if (len < 0) len += 86400;
    duration(a, sizeof(a), len); row(t, 150, "DAYLIGHT", a);
  }
  distanceText(a, sizeof(a), f.body[astro::SUN].dist); row(t, 172, "AWAY", a);
  if (f.body[astro::SUN].alt > 0) snprintf(a, sizeof(a), "%.0f deg up, %s", f.body[astro::SUN].alt, astro::compass(f.body[astro::SUN].az));
  else strlcpy(a, "Below your horizon", sizeof(a));
  center(t, a, 204, nullptr, CYAN);
}
static void planetLeft(Adafruit_GFX &t, const Frame &f) {
  const int i = f.planet;
  const astro::Position &p = f.body[i];
  char a[32], name[10];
  strlcpy(name, astro::BODY_NAMES[i], sizeof(name));
  for (char *c = name; *c; c++) *c = toupper(*c);
  leftFrame(t, f, name);
  distanceText(a, sizeof(a), p.dist); row(t, 106, "AWAY", a);
  snprintf(a, sizeof(a), "%.0f min", p.dist * 8.317); row(t, 128, "LIGHT", a);
  shortTime(a, sizeof(a), f.planetRise, f.look); row(t, 150, "RISES", a);
  shortTime(a, sizeof(a), f.planetSet, f.look); row(t, 172, "SETS", a);
  if (p.alt > 0) snprintf(a, sizeof(a), "%.0f deg up, %s", p.alt, astro::compass(p.az));
  else strlcpy(a, "Below your horizon", sizeof(a));
  center(t, a, 197, nullptr, CYAN);
  if (i == astro::MERCURY || i == astro::VENUS) {
    snprintf(a, sizeof(a), "%.0f%% lit", astro::litFraction(p, f.body[astro::SUN]) * 100);
    center(t, a, 211, nullptr, MUTED);
  } else if (i == astro::SATURN) {
    snprintf(a, sizeof(a), "Rings tipped %.0f deg", fabs(astro::ringTilt(p)));
    center(t, a, 211, nullptr, MUTED);
  }
}

// A round body shaded pixel by pixel. light is the direction to the Sun.
template <typename Surface>
static void globe(Adafruit_GFX &t, int r, float lx, float lz, Surface surface) {
  BandCanvas &band = static_cast<BandCanvas &>(t);
  for (int dy = -r; dy <= r; dy++) {
    if (!band.has(120 + dy)) continue;
    const float ny = (float)dy / r;
    const int half = (int)sqrtf((float)r * r - (float)dy * dy);
    for (int dx = -half; dx <= half; dx++) {
      const float nx = (float)dx / r, nz = sqrtf(max(0.0f, 1.0f - nx * nx - ny * ny));
      float day = nx * lx + nz * lz;
      day = day <= 0 ? 0 : min(1.0f, day * 2.2f);
      const float shade = 0.08f + day * (0.55f + 0.45f * nz);
      t.drawPixel(120 + dx, 120 + dy, blend(0, surface(nx, ny), shade));
    }
  }
}
// Smooth-ish noise in 0..1, for surface markings.
static float grain(float x, float y) {
  auto h = [](int a, int b) { uint32_t n = (uint32_t)a * 374761393u + (uint32_t)b * 668265263u; n = (n ^ (n >> 13)) * 1274126177u; return (n & 255) / 255.0f; };
  const int ix = (int)floorf(x), iy = (int)floorf(y);
  float fx = x - ix, fy = y - iy;
  fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  const float a = h(ix, iy) + (h(ix + 1, iy) - h(ix, iy)) * fx, b = h(ix, iy + 1) + (h(ix + 1, iy + 1) - h(ix, iy + 1)) * fx;
  return a + (b - a) * fy;
}
// The drawings show what each world looks like, not which side faces us today.
static void drawSun(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  const float time = (f.ms % 600000UL) / 1000.0f;
  for (int i = 0; i < 90; i++) {  // the flickering corona
    const float a = i / 90.0f * 2 * PI;
    const float len = 6 + 16 * grain(i * 0.37f, time * 0.6f);
    spoke(t, a / (2 * PI), 84, 84 + (int)len, blend(SKY, rgb(255, 150, 30), 0.75f));
  }
  BandCanvas &band = static_cast<BandCanvas &>(t);
  for (int dy = -86; dy <= 86; dy++) {
    if (!band.has(120 + dy)) continue;
    const int half = (int)sqrtf(86.0f * 86 - dy * dy);
    for (int dx = -half; dx <= half; dx++) {
      const float edge = (float)(dx * dx + dy * dy) / (86.0f * 86);
      const float n = grain(dx / 7.0f + time * 0.4f, dy / 7.0f) * 0.65f + grain(dx / 3.0f, dy / 3.0f - time * 0.7f) * 0.35f;
      uint16_t c = blend(rgb(255, 140, 16), rgb(255, 236, 130), n);
      t.drawPixel(120 + dx, 120 + dy, blend(c, rgb(214, 78, 6), edge * edge));
    }
  }
}
static void drawCloseup(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  const astro::Position &p = f.body[f.planet], &sun = f.body[astro::SUN];
  // Sunlight comes from the side the Sun is on; the angle sets the phase.
  const double r = p.helioR, d = p.dist;
  double c = (r * r + d * d - sun.dist * sun.dist) / (2 * r * d);
  c = c > 1 ? 1 : c < -1 ? -1 : c;
  const bool sunWest = astro::wrap360(p.lon - sun.lon) < 180.0;
  const float lz = c, lx = (sunWest ? 1 : -1) * sqrtf(1 - lz * lz) * (f.lat < 0 ? -1 : 1);
  const float spin = (f.ms % 3600000UL) / 9000.0f;
  if (f.planet == astro::MERCURY) {
    globe(t, 62, lx, lz, [](float x, float y) { const float n = grain(x * 9, y * 9) * 0.6f + grain(x * 23, y * 23) * 0.4f; return blend(rgb(96, 88, 80), rgb(196, 186, 170), n); });
  } else if (f.planet == astro::VENUS) {
    globe(t, 82, lx, lz, [spin](float x, float y) { const float n = grain(x * 2 + spin, y * 7 + x * 2); return blend(rgb(224, 178, 104), rgb(255, 240, 200), n); });
  } else if (f.planet == astro::MARS) {
    globe(t, 80, lx, lz, [spin](float x, float y) {
      if (y < -0.86f + 0.05f * grain(x * 9, 0)) return rgb(245, 244, 240);  // polar cap
      const float n = grain(x * 3 + spin, y * 4) * 0.7f + grain(x * 11 + spin * 3, y * 11) * 0.3f;
      return n > 0.56f ? rgb(134, 66, 40) : blend(rgb(184, 82, 40), rgb(236, 138, 76), n);
    });
  } else if (f.planet == astro::JUPITER) {
    globe(t, 92, lx, lz, [spin](float x, float y) {
      const float wave = y + 0.03f * grain(x * 5 + spin * 4, y * 9);
      const float band = 0.5f + 0.5f * sinf(wave * 17.0f);
      const float sx = (x - 0.3f) / 0.2f, sy = (y - 0.36f) / 0.11f;
      if (sx * sx + sy * sy < 1) return rgb(190, 90, 60);  // the Great Red Spot
      return blend(rgb(168, 118, 84), rgb(244, 226, 192), band);
    });
  } else {
    // Rings at their real tilt: the far side goes behind, the near side in front.
    const float open = max(0.04f, fabsf(sinf(astro::ringTilt(p) * astro::D2R)));
    const bool north = astro::ringTilt(p) > 0;
    auto rings = [&](bool front) {
      for (int rr = 68; rr <= 112; rr++) {
        if (rr >= 96 && rr <= 98) continue;  // the Cassini gap
        const uint16_t col = rr < 78 ? rgb(130, 112, 88) : rr < 96 ? rgb(232, 210, 162) : rgb(188, 168, 128);
        for (int k = 0; k <= 360; k++) {
          const float a = (front == north ? 0 : PI) + k * PI / 360.0f;
          t.drawPixel(120 + lroundf(cosf(a) * rr), 120 + lroundf(sinf(a) * rr * open), col);
        }
      }
    };
    rings(false);
    globe(t, 56, lx, lz, [](float x, float y) { (void)x; return blend(rgb(186, 150, 96), rgb(246, 224, 170), 0.5f + 0.5f * sinf(y * 14)); });
    rings(true);
  }
  char name[10];
  strlcpy(name, astro::BODY_NAMES[f.planet], sizeof(name));
  center(t, name, 228, &FreeSansBold9pt7b, INK);
}

#include "views_sky.h"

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
      t.drawLine(120, 120, 120 + lroundf(sinf(a) * 99), 120 - lroundf(cosf(a) * 99), blend(SKY, CYAN, 0.38f - k * 0.027f));
    }
  }
  int px = 0, py = 0;
  bool had = false;
  for (int i = 0; i < f.trailCount; i++) {
    if (f.trailEl[i] < 0) { had = false; continue; }
    int x, y;
    skyPoint(f.trailEl[i], f.trailAz[i], x, y);
    if (had) t.drawLine(px, py, x, y, blend(SKY, CYAN, 0.6f));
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
    if (THEME == THEME_CHART) t.drawCircle(x, y, r, INK);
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
  else if (view == VIEW_SUN) drawSun(t, f);
  else if (view == VIEW_CLOSEUP) drawCloseup(t, f);
  else if (view == VIEW_WEATHER) drawWeather(t, f);
  else if (view == VIEW_STARS) drawScore(t, f);
  else if (view == VIEW_METEORS) drawMeteors(t, f);
  else if (view == VIEW_AURORA) drawAurora(t, f);
  else drawPlanets(t, f);
  if (f.lookUp) {
    const bool on = !f.ms || (f.ms / 600) % 2 == 0;
    t.fillRoundRect(62, 34, 116, 26, 13, on ? GOLD : SKY);
    center(t, "LOOK UP!", 53, &FreeSansBold9pt7b, on ? SKY : GOLD);
  }
}
