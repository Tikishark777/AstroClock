#pragma once
// Each theme's background, frame and lettering. Included by views.h.

#ifdef MEASURE
static bool BARE = false;  // the layout test draws screens without decoration
#else
static constexpr bool BARE = false;
#endif

static const GFXfont *timeFont() {
  return THEME == THEME_ATLAS ? &FreeSerifBold24pt7b : THEME == THEME_HUD || THEME == THEME_MINIMAL ? &FreeSans24pt7b : &FreeSansBold24pt7b;
}
static const GFXfont *titleFont() { return THEME == THEME_ATLAS ? &FreeSerif12pt7b : &FreeSansBold9pt7b; }

static void spoke(Adafruit_GFX &t, float turn, int r0, int r1, uint16_t color) {
  const float a = turn * 2 * PI;
  t.drawLine(120 + lroundf(sinf(a) * r0), 120 - lroundf(cosf(a) * r0), 120 + lroundf(sinf(a) * r1), 120 - lroundf(cosf(a) * r1), color);
}
// Part of a circle, from one share of a turn to another, w pixels thick.
static void arcBand(Adafruit_GFX &t, float from, float to, int r, int w, uint16_t color) {
  for (float u = from; u <= to; u += 0.0012f) {
    const float a = u * 2 * PI, s = sinf(a), c = cosf(a);
    for (int k = 0; k < w; k++) t.drawPixel(120 + lroundf(s * (r - k)), 120 - lroundf(c * (r - k)), color);
  }
}

// ---- Solar Horizon sky colours ----
struct Dusk { float alt; uint16_t top, low, land; };
static void horizonColours(float alt, bool rising, uint16_t &top, uint16_t &low, uint16_t &land) {
  const Dusk k[5] = {
      {-12, rgb(2, 4, 18), rgb(20, 34, 74), rgb(8, 12, 24)},
      {-6, rgb(30, 24, 70), rgb(118, 70, 112), rgb(30, 18, 38)},
      {0, rising ? rgb(70, 80, 150) : rgb(52, 30, 90), rising ? rgb(255, 160, 112) : rgb(250, 108, 58), rising ? rgb(56, 38, 66) : rgb(50, 24, 40)},
      {8, rgb(80, 118, 196), rgb(250, 196, 140), rgb(66, 70, 72)},
      {20, rgb(46, 126, 216), rgb(178, 218, 250), rgb(50, 116, 70)}};
  int i = 0;
  while (i < 3 && alt > k[i + 1].alt) i++;
  float u = (alt - k[i].alt) / (k[i + 1].alt - k[i].alt);
  u = u < 0 ? 0 : u > 1 ? 1 : u;
  top = blend(k[i].top, k[i + 1].top, u);
  low = blend(k[i].low, k[i + 1].low, u);
  land = blend(k[i].land, k[i + 1].land, u);
}
static void gradient(Adafruit_GFX &t, uint16_t top, uint16_t low, float shade) {
  for (int y = 0; y < 240; y++) {
    const float u = y / 190.0f;
    t.drawFastHLine(0, y, 240, blend(blend(top, low, u > 1 ? 1 : u), 0, shade));
  }
}

// Plain background. Behind text, the Horizon sky is darkened so it stays readable.
static void paintSky(Adafruit_GFX &t) {
  if (THEME == THEME_HORIZON && !BARE) {
    uint16_t top, low, land;
    horizonColours(SUN_ALT, SUN_RISING, top, low, land);
    gradient(t, top, low, 0.5f);
  } else t.fillScreen(SKY);
}
// The background with its decoration: stars, a display grid or nothing at all.
static void stars(Adafruit_GFX &t, uint32_t ms) {
  paintSky(t);
  if (BARE || THEME == THEME_MINIMAL || THEME == THEME_PROGRAM || THEME == THEME_AGC) return;
  if (THEME == THEME_HUD) {
    for (int v = 40; v < 240; v += 40)
      for (int k = 0; k < 240; k += 5) { t.drawPixel(v, k, RING); t.drawPixel(k, v, RING); }
    return;
  }
  if (THEME == THEME_HORIZON && SUN_ALT > -6) return;
  uint32_t r = 2463534242u;
  for (int i = 0; i < 70; i++) {
    r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    const int x = r % 240, y = (r >> 9) % 240;
    const bool twinkle = ms && THEME != THEME_CHART && ((ms / 400 + i) % 17 == 0);
    if (THEME == THEME_CHART) t.drawPixel(x, y, i % 5 ? RING : MUTED);
    else t.drawPixel(x, y, twinkle ? INK : (i % 5 ? RING : MUTED));
  }
}

static void chartRim(Adafruit_GFX &t) {
  t.drawCircle(120, 120, 117, INK);
  t.drawCircle(120, 120, 109, INK);
  for (int i = 0; i < 72; i++) spoke(t, i / 72.0f, i % 6 ? 113 : 109, 117, INK);
}
// The frame around information screens. Text and pictures stay inside it.
static void themeRim(Adafruit_GFX &t) {
  if (BARE) return;
  if (THEME == THEME_CHART) chartRim(t);
  else if (THEME == THEME_HUD) {
    for (int i = 0; i < 72; i++) spoke(t, i / 72.0f, i % 6 ? 114 : 111, 117, i % 6 ? RING : CYAN);
    for (int k = 0; k < 4; k++) arcBand(t, 0.07f + k * 0.25f, 0.18f + k * 0.25f, 119, 2, CYAN);
  } else if (THEME == THEME_ATLAS) {
    t.drawCircle(120, 120, 117, GOLD);
    t.drawCircle(120, 120, 112, GOLD);
    for (int i = 0; i < 60; i++) spoke(t, i / 60.0f, 112, 117, GOLD);
  } else if (THEME == THEME_PROGRAM) {
    const uint16_t black = rgb(28, 26, 24);
    for (int r = 111; r <= 119; r++) {
      t.drawCircle(120, 120, r, black);
      t.drawCircle(119, 120, r, black);
    }
    for (int i = 0; i < 60; i++) spoke(t, i / 60.0f, 112, i % 5 ? 114 : 117, SKY);
  } else if (THEME == THEME_AGC) {
    t.drawCircle(120, 120, 111, rgb(92, 96, 92));
    t.drawCircle(120, 120, 110, rgb(92, 96, 92));
  }
}
