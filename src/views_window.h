#pragma once
// Apollo computer theme: the right screen is a spacecraft window.

static void windowFrame(Adafruit_GFX &t) {
  for (int y = 0; y < 240; y++) {
    const float dy = y - 119.5f;
    const int in = fabsf(dy) < 111 ? (int)sqrtf(111.0f * 111 - dy * dy) : 0;
    for (int x = 0; x < 240; x++) {
      if (in && x > 120 - in && x < 119 + in) { x = 118 + in; continue; }
      const float r = hypotf(x - 119.5f, dy);
      if (r >= 111) t.drawPixel(x, y, r < 113 ? rgb(20, 20, 20) : r < 115 ? rgb(175, 178, 170) : rgb(98, 102, 96));
    }
  }
  for (int i = 0; i < 16; i++) {
    const float a = i * PI / 8 + PI / 16;
    const int x = 120 + lroundf(cosf(a) * 117), y = 120 + lroundf(sinf(a) * 117);
    t.fillCircle(x, y, 2, rgb(200, 202, 194));
  }
}
static const uint16_t SIGHT = rgb(255, 196, 60);
// The sighting reticle doubles as a sky map: centre is overhead, ring is the horizon.
static void reticle(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  t.drawCircle(120, 120, 94, blend(0, SIGHT, 0.6f));
  t.drawCircle(120, 120, 47, blend(0, SIGHT, 0.45f));
  for (int k = -84; k <= 84; k += 12) {
    t.drawFastVLine(120 + k, 117, 7, blend(0, SIGHT, 0.55f));
    t.drawFastHLine(117, 120 + k, 7, blend(0, SIGHT, 0.55f));
  }
  center(t, "N", 23, nullptr, SIGHT);
  center(t, "S", 225, nullptr, SIGHT);
  center(t, "E", 123, nullptr, SIGHT, 220);
  center(t, "W", 123, nullptr, SIGHT, 20);
}
static void craft(Adafruit_GFX &t, int x, int y) {
  t.fillRect(x - 17, y - 3, 11, 7, rgb(70, 110, 200));
  t.fillRect(x + 7, y - 3, 11, 7, rgb(70, 110, 200));
  t.drawFastHLine(x - 8, y, 17, rgb(200, 200, 200));
  t.fillCircle(x, y, 4, rgb(255, 255, 255));
}
static void windowRadar(Adafruit_GFX &t, const Frame &f) {
  reticle(t, f);
  int up = 0;
  for (int i = 0; i < f.satCount; i++) {
    if (!f.sat[i].ok || f.sat[i].el <= 0) continue;
    up++;
    int x, y;
    skyPoint(f.sat[i].el, f.sat[i].az, x, y);
    if (i == f.lead) craft(t, x, y);
    else t.fillCircle(x, y, 3, f.sat[i].sunlit ? SIGHT : CYAN);
    label(t, f.satName[i], i == f.lead ? x + 14 : x, y - (i == f.lead ? 8 : 0), INK);
  }
  if (!f.haveOrbits) center(t, "WAITING FOR ORBITS", 160, nullptr, SIGHT);
  else if (!up) center(t, "NO CONTACT", 160, nullptr, SIGHT);
}
static void windowPass(Adafruit_GFX &t, const Frame &f) {
  reticle(t, f);
  if (!f.pass.found) { center(t, "NO PASS YET", 160, nullptr, SIGHT); return; }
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
  float u = f.ms ? (f.ms % 5000) / 5000.0f : 0.5f;
  if (f.now >= f.pass.start && f.now <= f.pass.end) u = (float)(f.now - f.pass.start) / max(1L, (long)(f.pass.end - f.pass.start));
  const float p = u * (Pass::POINTS - 1);
  const int i = min((int)p, Pass::POINTS - 2);
  int x0, y0, x1, y1;
  skyPoint(max(0.0f, f.pass.el[i]), f.pass.az[i], x0, y0);
  skyPoint(max(0.0f, f.pass.el[i + 1]), f.pass.az[i + 1], x1, y1);
  craft(t, x0 + lroundf((x1 - x0) * (p - i)), y0 + lroundf((y1 - y0) * (p - i)));
  char a[32];
  snprintf(a, sizeof(a), "LOOK %s, THEN %s", astro::compass(f.pass.startAz), astro::compass(f.pass.endAz));
  t.fillRect(120 - (int)strlen(a) * 3 - 4, 190, strlen(a) * 6 + 8, 12, SKY);
  center(t, a, 199, nullptr, SIGHT);
}
// The Moon with a landing-point scale etched on the glass.
static void windowMoon(Adafruit_GFX &t, const Frame &f) {
  drawMoon(t, f);
  const uint16_t c = rgb(120, 255, 150);
  for (int y = 44; y < 190; y += 6) t.drawFastVLine(72, y, 3, c);
  for (int i = 0; i <= 6; i++) {
    const int y = 54 + i * 22;
    t.drawFastHLine(66, y, 13, c);
    char b[4];
    snprintf(b, sizeof(b), "%d", i * 10);
    center(t, b, y + 3, nullptr, c, 54);
  }
}
// The weather floating above the Earth's horizon.
static void windowWeather(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  BandCanvas &band = static_cast<BandCanvas &>(t);
  const float drift = (f.ms % 3600000UL) / 2500.0f;
  for (int y = 150; y < 240; y++) {
    if (!band.has(y)) continue;
    for (int x = 0; x < 240; x++) {
      const float r = hypotf(x - 120, y - 330);
      if (r >= 178) continue;
      const float n = grain((x + drift) / 22.0f, y / 12.0f);
      t.drawPixel(x, y, r > 172 ? rgb(120, 200, 255) : n > 0.62f ? rgb(235, 240, 250) : blend(rgb(10, 60, 150), rgb(30, 120, 200), n));
    }
  }
  if (!weatherFresh(f)) { center(t, "NO WEATHER DATA", 120, nullptr, MUTED); return; }
  weatherIcon(t, f, skyOf(f.wx.code), 120, 62);
  bigDegrees(t, lroundf(f.wx.temp), 136, &FreeSansBold24pt7b, INK);
}
