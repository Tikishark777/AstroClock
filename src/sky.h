#pragma once
// Weather, stargazing, meteor shower and aurora figures. No drawing here.
#include <math.h>
#include <stdint.h>
#include <time.h>
#include "astro.h"

static constexpr int WX_HOURS = 36, WX_DAYS = 4, KP_SLOTS = 24;

struct Weather {
  bool ok = false, metric = false, isDay = true;
  time_t fetched = 0;
  float temp = 0, feels = 0, wind = 0;
  int humidity = 0, windDir = 0, code = 0, cloud = 0;
  int hours = 0, days = 0;
  uint32_t hTime[WX_HOURS] = {};
  uint8_t hCloud[WX_HOURS] = {}, hRain[WX_HOURS] = {}, hHumid[WX_HOURS] = {};
  uint32_t dTime[WX_DAYS] = {};
  int16_t high[WX_DAYS] = {}, low[WX_DAYS] = {};
  uint8_t dCode[WX_DAYS] = {}, dRain[WX_DAYS] = {};
};

// World Meteorological Organization weather codes, as Open-Meteo sends them.
enum Sky { SKY_CLEAR, SKY_PARTLY, SKY_CLOUDY, SKY_FOG, SKY_RAIN, SKY_SNOW, SKY_STORM };
static Sky skyOf(int code) {
  if (code >= 95) return SKY_STORM;
  if ((code >= 71 && code <= 77) || code == 85 || code == 86) return SKY_SNOW;
  if (code >= 51) return SKY_RAIN;
  if (code >= 45) return SKY_FOG;
  if (code == 3) return SKY_CLOUDY;
  return code == 2 ? SKY_PARTLY : SKY_CLEAR;
}
static const char *const SKY_WORDS[7] = {"Clear", "Partly cloudy", "Cloudy", "Fog", "Rain", "Snow", "Storms"};

// ---- Stargazing ----
struct Night {
  bool ok = false;     // there is a forecast
  bool dark = false;   // and it gets properly dark
  int score = 0, cloud = 0, moonLit = 0;
  bool moonUp = false;
  time_t best = 0, from = 0, to = 0;
};
static const char *scoreWord(int s) { return s >= 80 ? "Excellent" : s >= 60 ? "Good" : s >= 40 ? "Fair" : s >= 20 ? "Poor" : "Stay in"; }

// Rates the coming night (or what is left of this one), hour by hour. Cloud
// matters most, then moonlight, rain and damp air. The best hour counts.
static Night rateNight(const Weather &w, time_t now, double lat, double lon) {
  Night n;
  if (!w.ok || now - w.fetched > 6 * 3600) return n;
  for (int i = 0; i < w.hours; i++) {
    const time_t start = w.hTime[i];
    if (start + 3600 <= now) continue;
    n.ok = true;
    const time_t mid = start + 1800;
    if (astro::position(astro::SUN, mid, lat, lon).alt > -12) {
      if (n.dark) break;
      continue;
    }
    const double moonAlt = astro::position(astro::MOON, mid, lat, lon).alt;
    const double lit = astro::moonInfo(mid).lit;
    double s = 100.0 * pow(1.0 - w.hCloud[i] / 100.0, 1.4);
    if (moonAlt > 0) s *= 1.0 - 0.6 * lit * fmin(1.0, 0.3 + moonAlt / 40.0);
    s *= 1.0 - w.hRain[i] / 200.0;
    if (w.hHumid[i] > 85) s *= 1.0 - (w.hHumid[i] - 85) / 60.0;
    const int score = (int)lround(s);
    if (!n.dark) n.from = start > now ? start : now;
    n.to = start + 3600;
    if (!n.dark || score > n.score) {
      n.score = score;
      n.best = start > now ? start : now;
      n.cloud = w.hCloud[i];
      n.moonLit = (int)lround(lit * 100);
      n.moonUp = moonAlt > 0;
    }
    n.dark = true;
  }
  return n;
}

// ---- Meteor showers ----
// Peak solar longitude (J2000) and radiant from the IMO 2027 working list.
// The longitude barely moves from year to year, so the dates stay right.
struct Shower { const char *name; float peak, ra, dec; int rate; };
static const Shower SHOWERS[] = {
    {"Quadrantids", 283.15f, 230, 49, 80}, {"Lyrids", 32.32f, 271, 34, 18},     {"Eta Aquariids", 45.5f, 338, -1, 50},
    {"Delta Aquariids", 128.0f, 340, -16, 25}, {"Perseids", 140.0f, 48, 58, 110}, {"Draconids", 195.4f, 263, 56, 5},
    {"Orionids", 208.0f, 95, 16, 20},      {"South Taurids", 223.0f, 52, 15, 7}, {"Leonids", 235.27f, 152, 22, 15},
    {"Geminids", 262.2f, 112, 33, 150},    {"Ursids", 270.7f, 217, 76, 10}};
static constexpr int SHOWER_COUNT = sizeof(SHOWERS) / sizeof(SHOWERS[0]);

static double solarLongitude(time_t t) {
  // The Sun formula gives longitude of date; take off precession since 2000.
  return astro::wrap360(astro::position(astro::SUN, t, 0, 0).lon - 3.8246e-5 * (t / 86400.0 - 10957.5));
}
static time_t peakAfter(const Shower &s, time_t from) {
  time_t t = from + (time_t)(astro::wrap360(s.peak - solarLongitude(from)) / 0.98565 * 86400.0);
  for (int i = 0; i < 3; i++) {
    double off = astro::wrap360(s.peak - solarLongitude(t));
    if (off > 180) off -= 360;
    t += (time_t)(off / 0.98565 * 86400.0);
  }
  return t;
}
// Where a fixed point of the star sphere stands in your sky.
static void skyPlace(double ra, double dec, time_t t, double lat, double lon, double &alt, double &az) {
  const double lst = astro::wrap360(280.46061837 + 360.98564736629 * (t / 86400.0 - 10957.5) + lon);
  const double h = (lst - ra) * astro::D2R, p = lat * astro::D2R, d = dec * astro::D2R;
  alt = asin(sin(p) * sin(d) + cos(p) * cos(d) * cos(h)) * astro::R2D;
  az = astro::wrap360(atan2(-cos(d) * sin(h), sin(d) * cos(p) - cos(d) * sin(p) * cos(h)) * astro::R2D);
}
struct Meteors {
  int which = -1;
  time_t peak = 0, best = 0;  // best is 0 if the radiant never clears the horizon in the dark
  int moonLit = 0;
};
static Meteors nextShower(time_t now, double lat, double lon) {
  Meteors m;
  for (int i = 0; i < SHOWER_COUNT; i++) {
    const time_t p = peakAfter(SHOWERS[i], now - 18 * 3600);
    if (m.which < 0 || p < m.peak) { m.which = i; m.peak = p; }
  }
  const Shower &s = SHOWERS[m.which];
  m.moonLit = (int)lround(astro::moonInfo(m.peak).lit * 100);
  // The dark hour nearest the peak with the radiant well up.
  long nearest = 0;
  for (int h = -24; h <= 24; h++) {
    const time_t t = (m.peak / 3600 + h) * 3600;
    if (t + 3600 < now || astro::position(astro::SUN, t, lat, lon).alt > -12) continue;
    double alt, az;
    skyPlace(s.ra, s.dec, t, lat, lon, alt, az);
    if (alt < 20) continue;
    const long off = labs((long)(t - m.peak));
    if (!m.best || off < nearest) { m.best = t; nearest = off; }
  }
  return m;
}

// ---- Aurora ----
struct KpForecast {
  int count = 0;
  time_t fetched = 0;
  uint32_t start[KP_SLOTS] = {};  // each covers three hours
  float kp[KP_SLOTS] = {};
};
// Seconds since 1970 for a UTC time such as 2026-12-28T21:00:00.
static time_t utcTime(const char *s) {
  int y, m, d, h, mi;
  if (!s || sscanf(s, "%d-%d-%dT%d:%d", &y, &m, &d, &h, &mi) != 5) return 0;
  y -= m <= 2;
  const long era = y / 400, yoe = y - era * 400;
  const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long days = era * 146097 + yoe * 365 + yoe / 4 - yoe / 100 + doy - 719468;
  return (time_t)days * 86400 + h * 3600 + mi * 60;
}
// Latitude measured from the magnetic pole, which is what the aurora follows.
static double magneticLatitude(double lat, double lon) {
  const double p = lat * astro::D2R, pole = 80.8 * astro::D2R;
  return asin(sin(p) * sin(pole) + cos(p) * cos(pole) * cos((lon + 72.7) * astro::D2R)) * astro::R2D;
}
// The southern edge of the glow overhead, after NOAA's published guide.
static double auroraEdge(double kp) { return 66.5 - 2.04 * kp; }
// 0 unlikely, 1 perhaps low toward the pole, 2 perhaps overhead.
static int auroraChance(double kp, double magLat) {
  const double m = fabs(magLat);
  return m >= auroraEdge(kp) ? 2 : m >= auroraEdge(kp) - 5.0 ? 1 : 0;
}
struct Aurora {
  bool ok = false, dark = false;
  float now = 0, peak = 0;  // peak is the highest in dark hours of the next day
  time_t peakAt = 0;
  int chance = 0;
  float need = 9;           // Kp needed to see anything from here
  int bars = 0;
  float bar[8] = {};
};
static Aurora readAurora(const KpForecast &k, time_t now, double lat, double lon) {
  Aurora a;
  const double mag = magneticLatitude(lat, lon);
  a.need = fmax(0.0, (66.5 - 5.0 - fabs(mag)) / 2.04);
  if (!k.count || now - k.fetched > 6 * 3600) return a;
  for (int i = 0; i < k.count; i++) {
    const time_t from = k.start[i], to = from + 3 * 3600;
    if (to <= now) continue;
    if (from <= now) { a.now = k.kp[i]; a.ok = true; }
    if (a.bars < 8) a.bar[a.bars++] = k.kp[i];
    if (from > now + 24 * 3600) continue;
    for (time_t t = from + 1800; t < to; t += 3600) {
      if (t < now || astro::position(astro::SUN, t, lat, lon).alt > -9) continue;
      if (!a.dark || k.kp[i] > a.peak) { a.peak = k.kp[i]; a.peakAt = from > now ? from : now; }
      a.dark = true;
    }
  }
  a.chance = a.dark ? auroraChance(a.peak, mag) : 0;
  return a;
}
