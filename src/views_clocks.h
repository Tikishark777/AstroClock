#pragma once
// One clock face for each theme. Included by views.h.

static void sunLine(Adafruit_GFX &t, const Frame &f, int y) {
  char when[16], line[32];
  const bool up = f.body[astro::SUN].alt > -0.833;
  shortTime(when, sizeof(when), up ? f.sunSet : f.sunRise, f.look);
  snprintf(line, sizeof(line), "%s %s", up ? "Sunset" : "Sunrise", when);
  center(t, line, y, nullptr, MUTED);
}
// A starburst for the atlas.
static void spark(Adafruit_GFX &t, int x, int y, int r, uint16_t color) {
  t.drawFastHLine(x - r, y, 2 * r + 1, color);
  t.drawFastVLine(x, y - r, 2 * r + 1, color);
  t.fillCircle(x, y, r / 3, color);
}
static void clockHud(Adafruit_GFX &t, const Frame &f) {
  stars(t, 0);
  struct tm tmv;
  localtime_r(&f.now, &tmv);
  for (int i = 0; i < 72; i++) spoke(t, i / 72.0f, i % 6 ? 112 : 108, 117, i % 6 ? RING : CYAN);
  for (int k = 0; k < 4; k++) arcBand(t, 0.02f + k * 0.25f, 0.23f + k * 0.25f, 103, k % 2 ? 1 : 3, k % 2 ? RING : CYAN);
  // The thick ring fills once a minute.
  arcBand(t, 0, 1, 96, 4, blend(SKY, RING, 0.6f));
  arcBand(t, 0, (tmv.tm_sec + 1) / 60.0f, 96, 4, rgb(30, 130, 190));
  t.drawFastHLine(48, 80, 144, RING);
  t.drawFastHLine(48, 148, 144, RING);
  t.fillRect(48, 78, 18, 3, CYAN);
  t.fillRect(174, 147, 18, 3, CYAN);
  center(t, "ORBITAL TIME", 66, nullptr, CYAN);
  bigTime(t, f, 134);
  char b[40];
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  center(t, b, 166, nullptr, INK);
  if (f.address[0]) center(t, f.address, 182, nullptr, GREEN);
  else if (f.pass.found && f.pass.start > f.now) {
    const long s = (long)(f.pass.start - f.now);
    snprintf(b, sizeof(b), "%.8s T-%02ld:%02ld:%02ld", f.pass.name, s / 3600 % 100, s / 60 % 60, s % 60);
    center(t, b, 182, nullptr, GOLD);
  } else sunLine(t, f, 182);
  t.drawTriangle(120, 192, 113, 204, 127, 204, CYAN);
}
static void clockAtlas(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  themeRim(t);
  static const uint8_t P[][2] = {{70, 56}, {92, 40}, {112, 54}, {136, 36}, {164, 52}};  // Cassiopeia
  for (int i = 0; i < 4; i++) t.drawLine(P[i][0], P[i][1], P[i + 1][0], P[i + 1][1], GOLD);
  for (auto &p : P) spark(t, p[0], p[1], 4, INK);
  center(t, "Cassiopeia", 76, &FreeSerifItalic9pt7b, GOLD);
  bigTime(t, f, 134);
  t.drawFastHLine(62, 148, 48, GOLD);
  t.drawFastHLine(130, 148, 48, GOLD);
  spark(t, 120, 148, 5, GOLD);
  struct tm tmv;
  localtime_r(&f.now, &tmv);
  char b[24];
  strftime(b, sizeof(b), "%A", &tmv);
  center(t, b, 171, &FreeSerif9pt7b, INK);
  strftime(b, sizeof(b), "%B %e", &tmv);
  center(t, b, 192, &FreeSerifItalic9pt7b, GOLD);
  if (f.address[0]) center(t, f.address, 208, nullptr, GREEN);
}
static void clockChart(Adafruit_GFX &t, const Frame &f) {
  stars(t, 0);
  themeRim(t);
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
static void clockMinimal(Adafruit_GFX &t, const Frame &f) {
  stars(t, 0);
  struct tm tmv;
  localtime_r(&f.now, &tmv);
  t.drawCircle(120, 120, 104, RING);
  const float a = tmv.tm_sec / 60.0f * 2 * PI;
  t.fillCircle(120 + lroundf(sinf(a) * 104), 120 - lroundf(cosf(a) * 104), 6, INK);
  bigTime(t, f, 134);
  char b[24];
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  center(t, b, 170, nullptr, MUTED);
  if (f.address[0]) center(t, f.address, 192, nullptr, MUTED);
}
static void clockProgram(Adafruit_GFX &t, const Frame &f) {
  stars(t, 0);
  const uint16_t black = rgb(28, 26, 24), orange = rgb(226, 96, 32);
  t.drawCircle(120, 120, 118, black);
  t.drawCircle(120, 120, 119, black);
  for (int i = 0; i < 60; i++) {
    const int w = i % 5 ? 0 : 1;
    for (int k = -w; k <= w; k++) spoke(t, i / 60.0f + k * 0.0018f, i % 5 ? 108 : 99, 117, black);
  }
  t.fillRect(58, 56, 124, 7, orange);
  t.fillRect(54, 66, 132, 4, CYAN);
  center(t, "MISSION CLOCK", 88, nullptr, INK);
  t.fillRoundRect(46, 98, 148, 56, 6, black);
  char b[24];
  timeText(b, sizeof(b), f.now, f.look);
  center(t, b, 144, &FreeSansBold24pt7b, SKY);
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  center(t, b, 176, &FreeSansBold9pt7b, INK);
  if (f.address[0]) center(t, f.address, 196, nullptr, GREEN);
  else {
    t.fillCircle(96, 193, 6, orange);
    t.fillCircle(120, 193, 6, CYAN);
    t.drawCircle(144, 193, 6, black);
  }
}
// The whole face follows the real height of the Sun.
static void clockHorizon(Adafruit_GFX &t, const Frame &f) {
  const float alt = f.body[astro::SUN].alt;
  uint16_t top, low, land;
  horizonColours(alt, SUN_RISING, top, low, land);
  gradient(t, top, low, 0);
  const bool bright = alt > 14;
  if (alt < -8) {
    uint32_t r = 99;
    for (int i = 0; i < 80; i++) {
      r ^= r << 13; r ^= r >> 17; r ^= r << 5;
      t.drawPixel(r % 240, (r >> 9) % 160, rgb(230, 235, 255));
    }
  }
  if (alt > -4) {  // the Sun crosses from left to right between rise and set
    float share = 0.5f;
    if (f.sunday.rise && f.sunday.set > f.sunday.rise) share = (float)(f.now - f.sunday.rise) / (f.sunday.set - f.sunday.rise);
    share = share < 0 ? 0 : share > 1 ? 1 : share;
    const int x = 52 + lroundf(share * 136);
    int y = 166 - lroundf(alt * 1.6f);
    y = y < 110 ? 110 : y > 172 ? 172 : y;
    if (!bright) t.fillCircle(x, y, 29, blend(low, rgb(255, 190, 90), 0.45f));
    t.fillCircle(x, y, 18, bright ? rgb(255, 236, 140) : rgb(255, 196, 88));
  } else if (f.body[astro::MOON].alt > 0) moonDisc(t, 168, 116, 16, f.moon.elongation, f.lat < 0);
  if (f.clouds > 35) {
    const uint16_t c = blend(low, rgb(255, 255, 255), alt > 0 ? 0.75f : 0.18f);
    t.fillCircle(56, 128, 11, c);
    t.fillCircle(70, 122, 15, c);
    t.fillCircle(84, 129, 10, c);
    t.fillRect(56, 128, 29, 11, c);
  }
  for (int x = 0; x < 240; x++) {
    const int h = 166 + lroundf(sinf(x * 0.028f + 1) * 10 + sinf(x * 0.07f) * 4);
    t.drawFastVLine(x, h, 240 - h, land);
    const int h2 = 188 + lroundf(sinf(x * 0.02f + 3) * 9);
    t.drawFastVLine(x, h2, 240 - h2, blend(land, 0, 0.45f));
  }
  char b[24];
  timeText(b, sizeof(b), f.now, f.look);
  center(t, b, 82, &FreeSansBold24pt7b, bright ? rgb(8, 24, 64) : rgb(255, 255, 255));
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  center(t, b, 100, nullptr, bright ? rgb(8, 24, 64) : rgb(230, 230, 245));
  center(t, f.address[0] ? f.address : sunPhase(alt, SUN_RISING), 209, &FreeSansBold9pt7b, rgb(245, 240, 230));
}

// ---- Apollo Guidance Computer: the astronauts' display and keyboard ----
enum Lamp { LAMP_UPLINK = 1, LAMP_TEMP = 2, LAMP_NOATT = 4, LAMP_STBY = 8, LAMP_PROG = 16, LAMP_ALT = 32, LAMP_OPR = 64, LAMP_TRACKER = 128 };
// One seven segment digit. A negative value leaves it dark.
static void segments(Adafruit_GFX &t, int x, int y, int w, int h, int digit) {
  static const uint8_t M[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
  const uint8_t m = digit < 0 ? 0 : M[digit];
  const int k = w < 11 ? 2 : 3, half = h / 2;
  const int R[7][4] = {{x + k, y, w - 2 * k, k}, {x + w - k, y + k, k, half - k}, {x + w - k, y + half, k, h - half - k},
                       {x + k, y + h - k, w - 2 * k, k}, {x, y + half, k, h - half - k}, {x, y + k, k, half - k}, {x + k, y + half - 1, w - 2 * k, k}};
  for (int i = 0; i < 7; i++) t.fillRect(R[i][0], R[i][1], R[i][2], R[i][3], (m >> i) & 1 ? INK : RING);
}
// A sign or digit string. Spaces leave a dark digit.
static void readout(Adafruit_GFX &t, int x, int y, const char *s, int w, int h) {
  for (; *s; s++, x += w + 4) {
    if (*s == '+' || *s == '-') {
      t.fillRect(x, y + h / 2 - 1, w - 2, 3, INK);
      if (*s == '+') t.fillRect(x + (w - 2) / 2 - 1, y + h / 2 - 6, 3, 13, INK);
    } else segments(t, x, y, w, h, *s >= '0' && *s <= '9' ? *s - '0' : -1);
  }
}
struct Dsky {
  const char *title = "";
  const char *when = "";  // the time, above the title when given
  int prog = 0, verb = 16, noun = 0;
  long value[3] = {};
  bool have[3] = {};
  const char *label[3] = {"", "", ""};
};
static constexpr int DSKY_DROP = 8;  // lowers the whole computer face
static void dskyTag(Adafruit_GFX &t, int cx, int y, const char *s) {
  t.fillRect(cx - 22, y, 44, 11, INK);
  center(t, s, y + 9, nullptr, SKY, cx);
}
static void dskyDraw(Adafruit_GFX &t, const Frame &f, const Dsky &d, const char *foot) {
  t.fillScreen(SKY);
  themeRim(t);
  char title[32];
  strlcpy(title, d.title, sizeof(title));
  for (char *c = title; *c; c++) *c = toupper(*c);
  if (d.when[0]) center(t, d.when, 21 + DSKY_DROP, nullptr, INK);
  center(t, title, (d.when[0] ? 31 : 30) + DSKY_DROP, nullptr, GOLD);
  const bool busy = !f.ms || (f.ms / 700) % 3 == 0;
  t.fillRect(70, 40 + DSKY_DROP, 38, 24, busy ? INK : RING);
  center(t, "COMP", 51 + DSKY_DROP, nullptr, SKY, 89);
  center(t, "ACTY", 61 + DSKY_DROP, nullptr, SKY, 89);
  char b[12];
  dskyTag(t, 151, 34 + DSKY_DROP, "PROG");
  snprintf(b, sizeof(b), "%02d", d.prog);
  readout(t, 140, 47 + DSKY_DROP, b, 10, 19);
  dskyTag(t, 89, 70 + DSKY_DROP, "VERB");
  snprintf(b, sizeof(b), "%02d", d.verb);
  readout(t, 77, 83 + DSKY_DROP, b, 10, 19);
  dskyTag(t, 151, 70 + DSKY_DROP, "NOUN");
  snprintf(b, sizeof(b), "%02d", d.noun);
  readout(t, 139, 83 + DSKY_DROP, b, 10, 19);
  for (int i = 0; i < 3; i++) {
    const int y = 108 + DSKY_DROP + i * 25;
    t.fillRect(50, y - 2, 140, 2, INK);
    if (d.have[i]) {
      long v = labs(d.value[i]);
      snprintf(b, sizeof(b), "%c%05ld", d.value[i] < 0 ? '-' : '+', v > 99999 ? 99999 : v);
    } else strcpy(b, "      ");
    readout(t, 52, y + 3, b, 12, 18);
    t.setFont(nullptr);
    t.setTextColor(MUTED);
    t.setCursor(152, y + 9);
    t.print(d.label[i]);
  }
  center(t, foot, 197 + DSKY_DROP, nullptr, INK);
}
// The computer's clock: verb 16, noun 36 shows hours, minutes and seconds.
static void agcClock(Adafruit_GFX &t, const Frame &f) {
  struct tm tmv;
  localtime_r(&f.now, &tmv);
  Dsky d;
  d.title = "MISSION TIME";
  d.noun = 36;
  int h = tmv.tm_hour;
  if (!f.look.clock24) h = h % 12 ? h % 12 : 12;
  d.value[0] = h;
  d.value[1] = tmv.tm_min;
  d.value[2] = tmv.tm_sec * 100;
  d.have[0] = d.have[1] = d.have[2] = true;
  d.label[0] = "HR"; d.label[1] = "MIN"; d.label[2] = "SEC";
  char b[24];
  dateText(b, sizeof(b), f.now, f.look.dateStyle);
  dskyDraw(t, f, d, f.address[0] ? f.address : b);
}
static void drawSpaceClock(Adafruit_GFX &t, const Frame &f) {
  switch (THEME) {
    case THEME_HUD: clockHud(t, f); break;
    case THEME_ATLAS: clockAtlas(t, f); break;
    case THEME_CHART: clockChart(t, f); break;
    case THEME_MINIMAL: clockMinimal(t, f); break;
    case THEME_PROGRAM: clockProgram(t, f); break;
    case THEME_HORIZON: clockHorizon(t, f); break;
    case THEME_AGC: agcClock(t, f); break;
    default: clockDeepSpace(t, f);
  }
}
