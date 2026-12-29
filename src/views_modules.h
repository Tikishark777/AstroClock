#pragma once
// Constellations, the Sun's day and the Apollo computer's data pages.

// ---- Constellations ----
static const Star *brightest(const Figure &g) {
  const Star *best = &STARS[g.star];
  for (int i = g.star + 1; i < g.star + g.stars; i++)
    if (STARS[i].mag < best->mag) best = &STARS[i];
  return best;
}
static void drawSkymap(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  themeRim(t);
  if (f.skymap.figure < 0) { center(t, "Working", 124, nullptr, MUTED); return; }
  const Figure &g = FIGURES[f.skymap.figure];
  // Drawn as you would see it facing that way, with straight up at the top.
  const float a0 = f.skymap.az * astro::D2R, h0 = f.skymap.alt * astro::D2R;
  const float cx = sinf(a0) * cosf(h0), cy = cosf(a0) * cosf(h0), cz = sinf(h0);
  float px[64], py[64], far = 0.01f;
  const int n = g.stars < 64 ? g.stars : 64;
  for (int i = 0; i < n; i++) {
    double alt, az;
    skyPlace(STARS[g.star + i].ra / 100.0, STARS[g.star + i].dec / 100.0, f.skymap.when, f.lat, f.lon, alt, az);
    const float a = az * astro::D2R, h = alt * astro::D2R;
    const float x = sinf(a) * cosf(h), y = cosf(a) * cosf(h), z = sinf(h);
    float depth = x * cx + y * cy + z * cz;
    depth = depth < 0.2f ? 0.2f : depth;
    px[i] = (x * cosf(a0) - y * sinf(a0)) / depth;
    py[i] = (-x * sinf(a0) * sinf(h0) - y * cosf(a0) * sinf(h0) + z * cosf(h0)) / depth;
    far = max(far, sqrtf(px[i] * px[i] + py[i] * py[i]));
  }
  const float scale = 66.0f / far;
  auto sx = [&](int i) { return 120 + (int)lroundf(px[i] * scale); };
  auto sy = [&](int i) { return 116 - (int)lroundf(py[i] * scale); };
  for (int i = g.line; i < g.line + g.lines; i++)
    t.drawLine(sx(STAR_LINES[i][0]), sy(STAR_LINES[i][0]), sx(STAR_LINES[i][1]), sy(STAR_LINES[i][1]), blend(SKY, GOLD, 0.7f));
  for (int i = 0; i < n; i++) {
    const int mag = STARS[g.star + i].mag;
    const int r = mag < 10 ? 4 : mag < 22 ? 3 : mag < 33 ? 2 : 1;
    const bool glint = f.ms && mag < 22 && (f.ms / 500 + i) % 13 == 0;
    if (THEME == THEME_ATLAS && mag < 22) spark(t, sx(i), sy(i), r + (glint ? 4 : 2), INK);
    else {
      t.fillCircle(sx(i), sy(i), r, INK);
      if (glint) spark(t, sx(i), sy(i), r + 3, INK);
    }
  }
  for (int i = 0; i < n; i++) {
    const char *name = STARS[g.star + i].name;
    if (!name) continue;
    const int w = strlen(name) * 6;
    int x = sx(i) + 7, y = sy(i) + 4;
    if (x + w > 196) x = sx(i) - 7 - w;
    t.setFont(nullptr);
    t.setTextColor(CYAN);
    t.setCursor(x, y);
    t.print(name);
  }
  char b[32];
  if (f.skymap.later) {
    char when[16];
    shortTime(when, sizeof(when), f.skymap.when, f.look);
    snprintf(b, sizeof(b), "AT %s", when);
  } else strlcpy(b, "UP NOW", sizeof(b));
  center(t, b, 32, nullptr, MUTED);
  center(t, g.name, 207, THEME == THEME_ATLAS ? &FreeSerif9pt7b : &FreeSansBold9pt7b, GOLD);
}
static void skymapLeft(Adafruit_GFX &t, const Frame &f) {
  char a[32];
  leftFrame(t, f, "CONSTELLATION");
  if (f.skymap.figure < 0) { center(t, "Working", 140, nullptr, MUTED); return; }
  const Figure &g = FIGURES[f.skymap.figure];
  center(t, g.name, 118, titleFont(), INK);
  row(t, 128, "FACE", astro::compass(f.skymap.az));
  snprintf(a, sizeof(a), "%.0f deg", f.skymap.alt); row(t, 148, "UP", a);
  const Star *s = brightest(g);
  snprintf(a, sizeof(a), "%.1f", s->mag / 10.0); row(t, 168, "MAG", a);
  center(t, "Brightest star", 192, nullptr, MUTED);
  center(t, s->name ? s->name : g.name, 206, nullptr, CYAN);
}

// ---- The Sun's day ----
static void drawHorizon(Adafruit_GFX &t, const Frame &f) {
  stars(t, f.ms);
  themeRim(t);
  const SunDay &d = f.sunday;
  if (!d.midnight) { center(t, "Working", 124, nullptr, MUTED); return; }
  // The Sun's height from midnight to midnight, above and below the horizon.
  const int left = 40, width = 160, ground = 120;
  auto yOf = [&](float alt) {
    const float v = alt > 70 ? 70 : alt < -60 ? -60 : alt;
    return ground - (int)lroundf(v * 0.85f);
  };
  const uint16_t day = blend(SKY, GOLD, 0.25f), deep = blend(SKY, CYAN, 0.18f);
  for (int x = 0; x <= width; x++) {
    const float p = x * (DAY_POINTS - 1.0f) / width;
    const int i = p >= DAY_POINTS - 1 ? DAY_POINTS - 2 : (int)p;
    const float alt = d.alt[i] + (d.alt[i + 1] - d.alt[i]) * (p - i);
    const int y = yOf(alt);
    if (y < ground) t.drawFastVLine(left + x, y, ground - y, day);
    else t.drawFastVLine(left + x, ground, y - ground + 1, deep);
    t.fillRect(left + x, y - 1, 2, 2, alt > 0 ? GOLD : CYAN);
  }
  t.drawFastHLine(30, ground, 180, INK);
  float u = (float)(f.now - d.midnight) / 86400.0f;
  u = u < 0 ? 0 : u > 1 ? 1 : u;
  const int nx = left + lroundf(u * width), ny = yOf(f.body[astro::SUN].alt);
  t.fillCircle(nx, ny, 9, SKY);
  t.fillCircle(nx, ny, 7, f.body[astro::SUN].alt > -0.833 ? GOLD : CYAN);
  t.drawCircle(nx, ny, 9, INK);
  center(t, sunPhase(f.body[astro::SUN].alt, SUN_RISING), 46, titleFont(), INK);
  if (d.next) {
    char b[32], when[16];
    shortTime(when, sizeof(when), d.next, f.look);
    center(t, "next", 184, nullptr, MUTED);
    snprintf(b, sizeof(b), "%s %s", d.nextName, when);
    center(t, b, 199, nullptr, GOLD);
  }
}
static void horizonLeft(Adafruit_GFX &t, const Frame &f) {
  char a[32];
  leftFrame(t, f, "SOLAR HORIZON");
  const SunDay &d = f.sunday;
  if (d.next) {
    snprintf(a, sizeof(a), "%s in", d.nextName);
    center(t, a, 110, nullptr, MUTED);
    countdownText(a, sizeof(a), (long)(d.next - f.now));
    center(t, a, 128, titleFont(), CYAN);
  }
  shortTime(a, sizeof(a), d.rise, f.look); row(t, 136, "RISE", a, 50);
  shortTime(a, sizeof(a), d.golden, f.look); row(t, 153, "GOLD", a, 50);
  shortTime(a, sizeof(a), d.set, f.look); row(t, 170, "SET", a, 50);
  shortTime(a, sizeof(a), d.dark, f.look); row(t, 187, "DARK", a, 50);
}

// ---- Apollo computer pages ----
static long clockDigits(time_t when) {
  struct tm v;
  localtime_r(&when, &v);
  return v.tm_hour * 100L + v.tm_min;
}
static void put(Dsky &d, int i, const char *label, long value, bool have = true) {
  d.label[i] = label;
  d.value[i] = value;
  d.have[i] = have;
}
static void agcData(Adafruit_GFX &t, int view, const Frame &f) {
  Dsky d;
  char foot[32] = "";
  d.prog = view;
  char when[12];
  shortTime(when, sizeof(when), f.now, f.look);
  if (view == VIEW_RADAR) {
    const bool have = f.lead >= 0 && f.sat[f.lead].ok;
    d.title = have ? f.satName[f.lead] : "SATELLITES";
    d.noun = 44;
    const SatNow s = have ? f.sat[f.lead] : SatNow();
    put(d, 0, "KM HIGH", lroundf(s.altitude), have);
    put(d, 1, "M/SEC", lroundf(s.speed * 1000), have);
    put(d, 2, "KM AWAY", lroundf(s.range), have);
    if (have) strlcpy(foot, s.el > 0 ? "ABOVE YOU" : "BELOW HORIZON", sizeof(foot));
    else strlcpy(foot, "WAITING FOR DATA", sizeof(foot));
  } else if (view == VIEW_PASS) {
    d.title = f.pass.found ? f.pass.name : "NEXT PASS";
    d.noun = 33;
    long s = f.pass.found ? (long)(f.pass.start - f.now) : 0;
    s = s < 0 ? 0 : s;
    put(d, 0, "HR", s / 3600, f.pass.found);
    put(d, 1, "MIN", s / 60 % 60, f.pass.found);
    put(d, 2, "SEC", (s % 60) * 100, f.pass.found);
    strlcpy(foot, f.pass.found ? (f.now >= f.pass.start ? "OVERHEAD NOW" : "TIME TO PASS") : "NO PASS YET", sizeof(foot));
  } else if (view == VIEW_MOON) {
    d.title = "THE MOON";
    d.noun = 61;
    put(d, 0, "% LIT", lroundf(f.moon.lit * 100));
    put(d, 1, "TO FULL", lround((f.fullMoon - f.now) / 86400.0), f.fullMoon > 0);
    put(d, 2, "TO NEW", lround((f.newMoon - f.now) / 86400.0), f.newMoon > 0);
    strlcpy(foot, f.moon.name, sizeof(foot));
  } else if (view == VIEW_PLANETS) {
    d.title = "PLANETS";
    d.noun = 62;
    put(d, 0, "VENUS", lround(f.body[astro::VENUS].alt));
    put(d, 1, "MARS", lround(f.body[astro::MARS].alt));
    put(d, 2, "JUPITER", lround(f.body[astro::JUPITER].alt));
    strlcpy(foot, "DEGREES UP", sizeof(foot));
  } else if (view == VIEW_SUN || view == VIEW_HORIZON) {
    d.title = view == VIEW_SUN ? "THE SUN" : "DAYLIGHT";
    d.noun = view == VIEW_SUN ? 38 : 39;
    if (view == VIEW_SUN) {
      put(d, 0, "RISE", clockDigits(f.sunRise), f.sunRise > 0);
      put(d, 1, "SET", clockDigits(f.sunSet), f.sunSet > 0);
      put(d, 2, "DEG UP", lround(f.body[astro::SUN].alt));
      strlcpy(foot, "TIMES ARE 24 HOUR", sizeof(foot));
    } else {
      long s = f.sunday.next ? (long)(f.sunday.next - f.now) : 0;
      s = s < 0 ? 0 : s;
      put(d, 0, "HR", s / 3600, f.sunday.next > 0);
      put(d, 1, "MIN", s / 60 % 60, f.sunday.next > 0);
      put(d, 2, "SEC", (s % 60) * 100, f.sunday.next > 0);
      snprintf(foot, sizeof(foot), "TO %s", f.sunday.nextName);
    }
  } else if (view == VIEW_CLOSEUP) {
    const astro::Position &p = f.body[f.planet];
    d.title = astro::BODY_NAMES[f.planet];
    d.noun = 63;
    put(d, 0, "M KM", lround(p.dist * 149.598));
    put(d, 1, "LT MIN", lround(p.dist * 8.317));
    put(d, 2, "DEG UP", lround(p.alt));
    strlcpy(foot, p.alt > 0 ? "ABOVE HORIZON" : "BELOW HORIZON", sizeof(foot));
  } else if (view == VIEW_WEATHER) {
    const bool have = weatherFresh(f);
    d.title = "WEATHER";
    d.noun = 64;
    put(d, 0, f.wx.metric ? "DEG C" : "DEG F", lroundf(f.wx.temp), have);
    put(d, 1, f.wx.metric ? "KM/H" : "MPH", lroundf(f.wx.wind), have);
    put(d, 2, "% HUMID", f.wx.humidity, have);
    strlcpy(foot, have ? SKY_WORDS[skyOf(f.wx.code)] : "NO DATA", sizeof(foot));
  } else if (view == VIEW_STARS) {
    const bool have = f.night.ok && f.night.dark;
    d.title = "STARGAZING";
    d.noun = 65;
    put(d, 0, "SCORE", f.night.score, have);
    put(d, 1, "% CLOUD", f.night.cloud, have);
    put(d, 2, "% MOON", f.night.moonLit, have);
    strlcpy(foot, have ? scoreWord(f.night.score) : "NO DATA", sizeof(foot));
  } else if (view == VIEW_METEORS) {
    const bool have = f.meteor.which >= 0;
    d.title = "METEORS";
    d.noun = 66;
    double alt = 0, az = 0;
    if (have) skyPlace(SHOWERS[f.meteor.which].ra, SHOWERS[f.meteor.which].dec, f.now, f.lat, f.lon, alt, az);
    put(d, 0, "DAYS", have ? max(0L, daysUntil(f.meteor.peak, f.now)) : 0, have);
    put(d, 1, "PER HR", have ? SHOWERS[f.meteor.which].rate : 0, have);
    put(d, 2, "DEG UP", lround(alt), have);
    if (have) strlcpy(foot, SHOWERS[f.meteor.which].name, sizeof(foot));
  } else if (view == VIEW_AURORA) {
    d.title = "AURORA";
    d.noun = 67;
    put(d, 0, "KP X10", lroundf(f.aurora.now * 10), f.aurora.ok);
    put(d, 1, "TONIGHT", lroundf(f.aurora.peak * 10), f.aurora.ok && f.aurora.dark);
    put(d, 2, "NEEDED", lroundf(ceilf(f.aurora.need) * 10), f.aurora.ok);
    strlcpy(foot, f.aurora.ok ? chanceWord(f) : "NO DATA", sizeof(foot));
  } else if (view == VIEW_SKYMAP) {
    const bool have = f.skymap.figure >= 0;
    d.title = have ? FIGURES[f.skymap.figure].name : "CONSTELLATION";
    d.noun = 68;
    put(d, 0, "AZIMUTH", lround(f.skymap.az), have);
    put(d, 1, "DEG UP", lround(f.skymap.alt), have);
    put(d, 2, "IN VIEW", f.skymap.visible, have);
    if (have) snprintf(foot, sizeof(foot), "FACE %s", astro::compass(f.skymap.az));
  }
  // The time sits above the title; the address shows below just after starting.
  d.when = when;
  if (f.address[0]) strlcpy(foot, f.address, sizeof(foot));
  for (char *c = foot; *c; c++) *c = toupper(*c);
  dskyDraw(t, f, d, foot);
}
static void agcLamps(Adafruit_GFX &t, const Frame &f) {
  t.fillScreen(rgb(62, 66, 60));
  themeRim(t);
  static const struct { const char *a, *b; uint16_t bit; bool amber; } LAMPS[10] = {
      {"UPLINK", "ACTY", LAMP_UPLINK, false}, {"TEMP", nullptr, LAMP_TEMP, true}, {"NO ATT", nullptr, LAMP_NOATT, false},
      {"GIMBAL", "LOCK", 0, true},            {"STBY", nullptr, LAMP_STBY, false}, {"PROG", nullptr, LAMP_PROG, true},
      {"KEY REL", nullptr, 0, false},         {"ALT", nullptr, LAMP_ALT, true},    {"OPR ERR", nullptr, LAMP_OPR, false},
      {"TRACKER", nullptr, LAMP_TRACKER, true}};
  const uint16_t dark = rgb(150, 150, 135), white = rgb(236, 240, 210);
  for (int i = 0; i < 10; i++) {
    const int x = i % 2 ? 122 : 56, y = 50 + (i / 2) * 27;
    const bool lit = f.lamps & LAMPS[i].bit;
    t.fillRoundRect(x, y, 62, 23, 3, !lit ? dark : LAMPS[i].amber ? GOLD : white);
    center(t, LAMPS[i].a, LAMPS[i].b ? y + 10 : y + 15, nullptr, SKY, x + 31);
    if (LAMPS[i].b) center(t, LAMPS[i].b, y + 20, nullptr, SKY, x + 31);
  }
  center(t, "APOLLO", 39, nullptr, white);
  center(t, "DSKY", 201, nullptr, white);
}
