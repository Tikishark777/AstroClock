#pragma once
// The weather, stargazing, meteor shower and aurora screens. Included by views.h.

// Each theme frames its pictures in its own way.
static void themeRim(Adafruit_GFX &t) {
  if (THEME == THEME_BRASS) brassRim(t);
  else if (THEME == THEME_CHART) chartRim(t);
  else if (THEME == THEME_MISSION) {
    for (int k = 0; k < 4; k++)
      for (int w = 0; w < 3; w++)
        for (int d = -24; d <= 24; d++) {
          const float a = (0.125f + k * 0.25f) * 2 * PI + d * 0.012f;
          t.drawPixel(120 + lroundf(sinf(a) * (115 - w)), 120 - lroundf(cosf(a) * (115 - w)), CYAN);
        }
  }
}
static void bigDegrees(Adafruit_GFX &t, int value, int y, const GFXfont *font, uint16_t color, int cx = 120, int ring = 5) {
  char b[12];
  snprintf(b, sizeof(b), "%d", value);
  t.setFont(font);
  const int w = textWidth(t, b);
  t.setTextColor(color);
  t.setCursor(cx - (w + ring * 2 + 3) / 2, y);
  t.print(b);
  t.setFont(nullptr);
  const int x = cx - (w + ring * 2 + 3) / 2 + w + 3 + ring;
  const int top = y - (ring >= 5 ? 30 : 11);
  t.drawCircle(x, top, ring, color);
  if (ring >= 5) t.drawCircle(x, top, ring - 1, color);
}

// ---- Weather ----
static void cloudShape(Adafruit_GFX &t, int x, int y, int grow, uint16_t c) {
  t.fillCircle(x - 24, y + 6, 17 + grow, c);
  t.fillCircle(x - 2, y - 6, 25 + grow, c);
  t.fillCircle(x + 25, y + 4, 19 + grow, c);
  t.fillRect(x - 24, y + 6 - grow, 50, 18 + grow * 2, c);
}
static void cloud(Adafruit_GFX &t, int x, int y, bool dim) {
  uint16_t edge, fill;
  if (THEME == THEME_MISSION) { edge = CYAN; fill = blend(SKY, CYAN, dim ? 0.22f : 0.08f); }
  else if (THEME == THEME_BRASS) { edge = GOLD; fill = blend(SKY, GOLD, dim ? 0.3f : 0.55f); }
  else if (THEME == THEME_CHART) { edge = INK; fill = blend(SKY, INK, dim ? 0.3f : 0.08f); }
  else { edge = rgb(120, 134, 168); fill = dim ? rgb(150, 160, 186) : rgb(224, 230, 244); }
  cloudShape(t, x, y, 2, edge);
  cloudShape(t, x, y, 0, fill);
}
static void sunShape(Adafruit_GFX &t, int x, int y, int r, uint32_t ms) {
  const float turn = (ms % 60000UL) / 60000.0f;
  for (int i = 0; i < 12; i++) {
    const float a = (i / 12.0f + turn) * 2 * PI;
    for (int w = 0; w < 2; w++)
      t.drawLine(x + lroundf(cosf(a) * (r + 6)) + w, y + lroundf(sinf(a) * (r + 6)), x + lroundf(cosf(a) * (r + 15)) + w, y + lroundf(sinf(a) * (r + 15)), GOLD);
  }
  if (THEME == THEME_MISSION) { t.drawCircle(x, y, r, GOLD); t.drawCircle(x, y, r - 1, GOLD); t.fillCircle(x, y, 4, GOLD); }
  else t.fillCircle(x, y, r, GOLD);
  if (THEME == THEME_CHART || THEME == THEME_BRASS) t.drawCircle(x, y, r + 1, INK);
}
static void weatherIcon(Adafruit_GFX &t, const Frame &f, Sky sky, int x, int y) {
  const bool night = !f.wx.isDay;
  const uint32_t ms = f.ms;
  if (sky == SKY_CLEAR) {
    if (night) moonDisc(t, x, y, 34, f.moon.elongation, f.lat < 0);
    else sunShape(t, x, y, 25, ms);
    return;
  }
  if (sky == SKY_PARTLY) {
    if (night) moonDisc(t, x + 20, y - 16, 20, f.moon.elongation, f.lat < 0);
    else sunShape(t, x + 20, y - 14, 17, ms);
  }
  if (sky == SKY_CLOUDY) cloud(t, x + 20, y - 14, true);
  const int drift = ms ? lroundf(sinf((ms % 8000UL) / 8000.0f * 2 * PI) * 4) : 0;
  const bool wet = sky == SKY_RAIN || sky == SKY_SNOW || sky == SKY_STORM;
  cloud(t, x + drift - (sky == SKY_PARTLY ? 8 : 0), y - (wet || sky == SKY_FOG ? 10 : 0), sky == SKY_STORM);
  if (sky == SKY_RAIN || sky == SKY_STORM)
    for (int i = 0; i < 5; i++) {
      const int fall = (ms / 90 + i * 7) % 20;
      const int px = x - 32 + i * 16, py = y + 20 + fall;
      if (sky != SKY_STORM || i != 2) t.drawLine(px, py, px - 3, py + 7, CYAN);
    }
  if (sky == SKY_SNOW)
    for (int i = 0; i < 5; i++) {
      const int fall = (ms / 220 + i * 9) % 24;
      const int px = x - 32 + i * 16 + (fall / 6 % 2) * 3, py = y + 22 + fall;
      t.drawFastHLine(px - 3, py, 7, INK);
      t.drawFastVLine(px, py - 3, 7, INK);
    }
  if (sky == SKY_STORM && (!ms || (ms / 500) % 4 != 0)) {
    t.fillTriangle(x + 4, y + 14, x - 10, y + 34, x + 2, y + 32, GOLD);
    t.fillTriangle(x + 2, y + 28, x + 12, y + 28, x - 4, y + 50, GOLD);
  }
  if (sky == SKY_FOG)
    for (int i = 0; i < 4; i++) {
      const int shift = ms ? lroundf(sinf((ms % 6000UL) / 6000.0f * 2 * PI + i) * 6) : 0;
      t.fillRoundRect(x - 42 + shift, y + 18 + i * 8, 84, 3, 1, MUTED);
    }
}
static bool weatherFresh(const Frame &f) { return f.wx.ok && f.now - f.wx.fetched < 3 * 3600; }
static void drawWeather(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.wx.isDay ? 0 : f.ms);
  themeRim(t);
  if (!weatherFresh(f)) { center(t, "Waiting for weather", 124, nullptr, MUTED); return; }
  const Sky sky = skyOf(f.wx.code);
  weatherIcon(t, f, sky, 120, 78);
  bigDegrees(t, lroundf(f.wx.temp), 172, &FreeSansBold24pt7b, INK);
  center(t, SKY_WORDS[sky], 196, &FreeSansBold9pt7b, GOLD);
}
static void weatherLeft(Adafruit_GFX &t, const Frame &f) {
  char a[32];
  leftFrame(t, f, "WEATHER");
  if (!weatherFresh(f)) { center(t, "Waiting for weather", 140, nullptr, MUTED); return; }
  snprintf(a, sizeof(a), "%ld %s", lroundf(f.wx.feels), f.wx.metric ? "C" : "F"); row(t, 104, "FEELS", a);
  snprintf(a, sizeof(a), "%ld %s %s", lroundf(f.wx.wind), f.wx.metric ? "kmh" : "mph", astro::compass(f.wx.windDir)); row(t, 124, "WIND", a);
  snprintf(a, sizeof(a), "%d%%", f.wx.humidity); row(t, 144, "HUMID", a);
  // Today and the next two days.
  int shown = 0;
  for (int i = 0; i < f.wx.days && shown < 3; i++) {
    const int x = 62 + shown * 58;
    struct tm d;
    const time_t noon = f.wx.dTime[i] + 43200;
    localtime_r(&noon, &d);
    strftime(a, sizeof(a), "%a", &d);
    center(t, shown ? a : "TODAY", 176, nullptr, CYAN, x);
    snprintf(a, sizeof(a), "%d/%d", f.wx.high[i], f.wx.low[i]);
    center(t, a, 190, nullptr, INK, x);
    snprintf(a, sizeof(a), "%d%%", f.wx.dRain[i]);
    center(t, a, 203, nullptr, MUTED, x);
    shown++;
  }
  center(t, "rain chance", 217, nullptr, MUTED);
}

// ---- Stargazing score ----
// An arc from lower left (0) over the top to lower right (100).
static void arcPoint(float share, float r, int &x, int &y) {
  const float a = (-135.0f + 270.0f * share) * PI / 180.0f;
  x = 120 + lroundf(sinf(a) * r);
  y = 120 - lroundf(cosf(a) * r);
}
static void drawScore(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  if (THEME == THEME_CHART) chartRim(t);
  if (!f.night.ok) { center(t, "Waiting for forecast", 124, nullptr, MUTED); return; }
  if (!f.night.dark) {
    center(t, "No dark sky", 116, &FreeSansBold9pt7b, GOLD);
    center(t, "tonight", 140, &FreeSansBold9pt7b, INK);
    return;
  }
  const int s = f.night.score;
  const uint16_t tone = s >= 60 ? GREEN : s >= 40 ? GOLD : RED;
  int x, y, px, py;
  if (THEME == THEME_MISSION) {  // a segmented readout
    for (int i = 0; i < 30; i++)
      for (int w = 0; w < 4; w++) {
        const float share = (i + w * 0.2f) / 30.0f;
        arcPoint(share, 90, x, y);
        arcPoint(share, 106, px, py);
        t.drawLine(x, y, px, py, i * 100 < s * 30 ? tone : RING);
      }
  } else if (THEME == THEME_BRASS || THEME == THEME_CHART) {  // a dial and needle
    for (int i = 0; i <= 50; i++) {
      arcPoint(i / 50.0f, i % 5 ? 101 : 94, x, y);
      arcPoint(i / 50.0f, 107, px, py);
      t.drawLine(x, y, px, py, i % 5 ? MUTED : INK);
    }
    for (int i = 0; i < 200; i++) {
      arcPoint(i / 200.0f, 110, x, y);
      t.fillCircle(x, y, 1, i < 80 ? RED : i < 120 ? GOLD : GREEN);
    }
    arcPoint(s / 100.0f, 90, x, y);
    arcPoint(s / 100.0f, 62, px, py);
    for (int w = -2; w <= 2; w++) t.drawLine(px + w, py, x, y, THEME == THEME_BRASS ? GOLD : INK);
  } else {  // a glowing arc
    for (int i = 0; i <= 270; i++) {
      arcPoint(i / 270.0f, 100, x, y);
      const bool lit = i <= s * 27 / 10;
      t.fillCircle(x, y, lit ? 5 : 2, lit ? tone : RING);
    }
  }
  char b[8];
  snprintf(b, sizeof(b), "%d", s);
  center(t, "TONIGHT", 82, nullptr, MUTED);
  center(t, b, 135, &FreeSansBold24pt7b, INK);
  center(t, scoreWord(s), 164, &FreeSansBold9pt7b, tone);
  // A little picture of the sky: the Moon if it is up, and any cloud.
  if (f.night.moonUp) moonDisc(t, f.night.cloud > 30 ? 106 : 120, 196, 14, f.moon.elongation, f.lat < 0);
  if (f.night.cloud > 30) {
    cloudShape(t, 132, 200, -10, MUTED);
  }
}
static void scoreLeft(Adafruit_GFX &t, const Frame &f) {
  char a[40], b[16], c[16];
  leftFrame(t, f, "STARGAZING");
  if (!f.night.ok) { center(t, "Waiting for forecast", 140, nullptr, MUTED); return; }
  if (!f.night.dark) { center(t, "It stays light tonight", 140, nullptr, MUTED); return; }
  shortTime(b, sizeof(b), f.night.best, f.look); row(t, 106, "BEST", b);
  snprintf(a, sizeof(a), "%d%%", f.night.cloud); row(t, 127, "CLOUD", a);
  snprintf(a, sizeof(a), "%d%% %s", f.night.moonLit, f.night.moonUp ? "up" : "down"); row(t, 148, "MOON", a);
  timeText(b, sizeof(b), f.night.from, f.look);
  timeText(c, sizeof(c), f.night.to, f.look);
  snprintf(a, sizeof(a), "%s - %s", b, c); row(t, 169, "DARK", a);
  // Planets worth a look at the best hour.
  char list[40] = "";
  int count = 0;
  for (int i = astro::MERCURY; i < astro::BODY_COUNT && count < 3; i++) {
    if (f.upTonight & (1 << i)) {
      if (count++) strlcat(list, " ", sizeof(list));
      strlcat(list, astro::BODY_NAMES[i], sizeof(list));
    }
  }
  center(t, count ? "Look for" : "No planets up then", 196, nullptr, MUTED);
  center(t, list, 210, nullptr, CYAN);
}

// ---- Meteor showers ----
static long daysUntil(time_t when, time_t now) {
  struct tm a, b;
  localtime_r(&when, &a);
  localtime_r(&now, &b);
  a.tm_hour = b.tm_hour = 12;
  a.tm_min = b.tm_min = a.tm_sec = b.tm_sec = 0;
  a.tm_isdst = b.tm_isdst = -1;
  return lround(difftime(mktime(&a), mktime(&b)) / 86400.0);
}
static void untilText(char *out, size_t n, long days) {
  if (days < 0) strlcpy(out, "JUST PEAKED", n);
  else if (days == 0) strlcpy(out, "PEAKS TODAY", n);
  else if (days == 1) strlcpy(out, "TOMORROW", n);
  else snprintf(out, n, "IN %ld DAYS", days);
}
static void drawMeteors(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  themeRim(t);
  if (f.meteor.which < 0) { center(t, "Working", 124, nullptr, MUTED); return; }
  const Shower &s = SHOWERS[f.meteor.which];
  double alt, az;
  skyPlace(s.ra, s.dec, f.now, f.lat, f.lon, alt, az);
  t.drawCircle(120, 120, 92, RING);
  t.drawCircle(120, 120, 46, RING);
  center(t, "N", 26, nullptr, MUTED);
  center(t, "S", 221, nullptr, MUTED);
  center(t, "E", 124, nullptr, MUTED, 220);
  center(t, "W", 124, nullptr, MUTED, 20);
  // The radiant, or its bearing on the horizon while it is still below.
  const float r = alt > 0 ? 92.0f * (90 - alt) / 90.0f : 92.0f;
  const float a = az * PI / 180.0f;
  const int rx = 120 + lroundf(sinf(a) * r), ry = 120 - lroundf(cosf(a) * r);
  // Meteors streak outward from the radiant.
  for (int i = 0; i < 9; i++) {
    const float dir = i * 2.399f;
    const float go = f.ms ? fmodf((f.ms % 100000UL) / 1100.0f + i * 0.37f, 1.0f) : 0.5f;
    const float head = 16 + go * 90, tail = head - 10 - go * 18;
    const int x1 = rx + lroundf(cosf(dir) * head), y1 = ry + lroundf(sinf(dir) * head);
    const int x0 = rx + lroundf(cosf(dir) * max(8.0f, tail)), y0 = ry + lroundf(sinf(dir) * max(8.0f, tail));
    if ((x1 - 120) * (x1 - 120) + (y1 - 120) * (y1 - 120) > 92 * 92) continue;
    t.drawLine(x0, y0, x1, y1, blend(SKY, INK, 0.75f - go * 0.4f));
    t.fillCircle(x1, y1, 1, INK);
  }
  t.drawCircle(rx, ry, 7, GOLD);
  t.fillCircle(rx, ry, 3, alt > 0 ? GOLD : SKY);
  char b[20];
  untilText(b, sizeof(b), daysUntil(f.meteor.peak, f.now));
  t.fillRoundRect(68, 36, 104, 17, 8, SKY);
  center(t, b, 48, nullptr, CYAN);
  t.fillRoundRect(46, 186, 148, 22, 10, SKY);
  center(t, s.name, 202, &FreeSansBold9pt7b, GOLD);
}
static void meteorLeft(Adafruit_GFX &t, const Frame &f) {
  char a[48], b[16];
  leftFrame(t, f, "METEORS");
  if (f.meteor.which < 0) return;
  const Shower &s = SHOWERS[f.meteor.which];
  center(t, s.name, 121, &FreeSansBold9pt7b, INK);
  struct tm p;
  localtime_r(&f.meteor.peak, &p);
  strftime(a, sizeof(a), "%b %e", &p); row(t, 128, "PEAK", a);
  snprintf(a, sizeof(a), "%d / hour", s.rate); row(t, 147, "UP TO", a);
  snprintf(a, sizeof(a), "%d%% lit", f.meteor.moonLit); row(t, 166, "MOON", a);
  if (f.meteor.best) { shortTime(b, sizeof(b), f.meteor.best, f.look); row(t, 185, "LOOK", b); }
  else center(t, "Too low for you to see well", 196, nullptr, MUTED);
  double alt, az;
  skyPlace(s.ra, s.dec, f.now, f.lat, f.lon, alt, az);
  if (alt > 0) snprintf(a, sizeof(a), "Radiant %s, %.0f up", astro::compass(az), alt);
  else strlcpy(a, "Radiant not up yet", sizeof(a));
  center(t, a, 214, nullptr, CYAN);
}

// ---- Aurora ----
static const char *chanceWord(const Frame &f) {
  if (!f.aurora.dark) return "No dark sky";
  if (f.aurora.chance == 2) return "Look up tonight";
  if (f.aurora.chance == 1) return f.lat < 0 ? "Low in the south" : "Low in the north";
  return "Unlikely here";
}
static void drawAurora(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  if (!f.aurora.ok) { themeRim(t); center(t, "Waiting for space weather", 124, nullptr, MUTED); return; }
  // Curtains of light. Taller with more activity, brighter with a better chance.
  const float time = (f.ms % 600000UL) / 1000.0f;
  const float kp = max(f.aurora.peak, f.aurora.now);
  const float glow = f.aurora.chance == 2 ? 1.0f : f.aurora.chance == 1 ? 0.75f : 0.45f;
  const uint16_t low = THEME == THEME_CHART ? rgb(20, 130, 90) : THEME == THEME_BRASS ? rgb(120, 220, 170) : rgb(60, 255, 140);
  const uint16_t top = THEME == THEME_CHART ? rgb(110, 60, 140) : rgb(170, 80, 220);
  const int step = THEME == THEME_CHART || THEME == THEME_MISSION ? 4 : 2;  // inked or scan lines
  for (int x = 0; x < 240; x += step) {
    const int base = 158 + lroundf(sinf(x * 0.035f + time * 0.3f) * 14 + sinf(x * 0.09f - time * 0.5f) * 5);
    const int tall = 18 + lroundf((kp * 9 + 12) * grain(x / 17.0f + time * 0.35f, time * 0.2f));
    for (int k = 0; k < 8; k++) {
      const float up = k / 8.0f;
      const uint16_t c = blend(SKY, blend(low, top, up), glow * (1.0f - up * 0.8f));
      const int y = base - (k + 1) * tall / 8;
      t.fillRect(x, y, THEME == THEME_SPACE || THEME == THEME_BRASS ? 2 : 1, tall / 8 + 1, c);
    }
  }
  // The land under the glow.
  const uint16_t land = THEME == THEME_CHART ? INK : THEME == THEME_BRASS ? rgb(14, 8, 4) : rgb(0, 0, 0);
  for (int x = 0; x < 240; x += 2) {
    const int h = 176 + lroundf(grain(x / 26.0f, 3) * 14) - (x % 14 == 0 ? 8 : 0);
    t.fillRect(x, h, 2, 240 - h, land);
  }
  themeRim(t);
  char b[16];
  snprintf(b, sizeof(b), "Kp %.1f", f.aurora.now);
  center(t, b, 55, &FreeSansBold12pt7b, INK);
  center(t, "NOW", 70, nullptr, MUTED);
  center(t, chanceWord(f), 207, &FreeSansBold9pt7b, THEME == THEME_CHART ? SKY : GOLD);
}
static void auroraLeft(Adafruit_GFX &t, const Frame &f) {
  char a[32], b[16];
  leftFrame(t, f, "AURORA");
  if (!f.aurora.ok) { center(t, "Waiting for space weather", 140, nullptr, MUTED); return; }
  if (f.aurora.dark) {
    snprintf(a, sizeof(a), "Kp %.1f", f.aurora.peak); row(t, 102, "TONIGHT", a);
    shortTime(b, sizeof(b), f.aurora.peakAt, f.look); row(t, 120, "AROUND", b);
  } else center(t, "It stays light tonight", 118, nullptr, MUTED);
  snprintf(a, sizeof(a), "Kp %.0f+", ceilf(f.aurora.need)); row(t, 138, "NEED", a);
  // The next 24 hours in three hour steps, with your threshold marked.
  const int base = 204, unit = 5;
  for (int i = 0; i < f.aurora.bars; i++) {
    const float k = f.aurora.bar[i];
    const int h = max(2, (int)lroundf(k * unit));
    t.fillRect(58 + i * 16, base - h, 11, h, k >= f.aurora.need ? GREEN : CYAN);
  }
  if (f.aurora.need <= 9) {
    const int y = base - lroundf(ceilf(f.aurora.need) * unit);
    for (int x = 54; x < 188; x += 6) t.drawFastHLine(x, y, 3, RED);
  }
  center(t, "next 24 hours", 218, nullptr, MUTED);
}
