#pragma once
// Satellite positions and pass prediction, using the SGP4 model (Hopperpop's
// library in lib/Sgp4). Orbit data comes from CelesTrak.
#include <Arduino.h>
#include <Sgp4.h>
#include "astro.h"

struct SatDef { uint32_t id; const char *name; };
static const SatDef SATS[] = {{25544, "ISS"}, {48274, "TIANGONG"}, {20580, "HUBBLE"},
                              {27386, "ENVISAT"}, {25994, "TERRA"}, {49260, "LANDSAT 9"}};
static constexpr int BUILT_IN = sizeof(SATS) / sizeof(SATS[0]);
static constexpr int MAX_SATS = BUILT_IN + 1;  // one of the owner's choosing

struct Tle {
  uint32_t id = 0;
  char name[13] = "";
  char l1[71] = "", l2[71] = "";
  uint32_t fetched = 0;  // unix time
};

struct SatNow {
  bool ok = false, sunlit = false;
  float el = -90, az = 0, range = 0, altitude = 0, lat = 0, lon = 0, speed = 0;
};

struct Pass {
  bool found = false, visible = false;
  time_t start = 0, peak = 0, end = 0;
  float peakEl = 0, startAz = 0, peakAz = 0, endAz = 0;
  static constexpr int POINTS = 17;
  float el[POINTS] = {}, az[POINTS] = {};
  char name[13] = "";
};

static bool tleLineOk(const char *s, char first) {
  if (strlen(s) != 69 || s[0] != first || s[1] != ' ') return false;
  int sum = 0;
  for (int i = 0; i < 68; i++) sum += isdigit((uint8_t)s[i]) ? s[i] - '0' : s[i] == '-' ? 1 : 0;
  return s[68] - '0' == sum % 10;
}

// Age of the orbit data itself, in days, read from the epoch in line one.
static double tleAgeDays(const Tle &t, time_t now) {
  char b[16];
  memcpy(b, t.l1 + 18, 2); b[2] = 0;
  const int yy = atoi(b), year = yy < 57 ? 2000 + yy : 1900 + yy;
  memcpy(b, t.l1 + 20, 12); b[12] = 0;
  const double day = atof(b);
  const long days = (year - 1970) * 365L + (year - 1969) / 4;
  return (double)now / 86400.0 - (days + day - 1.0);
}

// Is a point this far up lit by the Sun, or inside the Earth's shadow?
static bool inSunlight(time_t t, double lat, double lon, double altKm) {
  // Where the Sun is straight overhead, from its altitude at two places.
  const astro::Position s = astro::position(astro::SUN, t, 0, 0);
  // At latitude 0, longitude 0: convert altitude and azimuth to Earth-fixed axes.
  const double el = s.alt * astro::D2R, az = s.az * astro::D2R;
  const double sx = sin(el), sy = cos(el) * sin(az), sz = cos(el) * cos(az);
  const double r = 6371.0 + altKm, la = lat * astro::D2R, lo = lon * astro::D2R;
  const double x = r * cos(la) * cos(lo), y = r * cos(la) * sin(lo), z = r * sin(la);
  const double along = x * sx + y * sy + z * sz;
  if (along >= 0) return true;
  return r * r - along * along > 6371.0 * 6371.0;
}

class Tracker {
public:
  bool load(const Tle &t) {
    ok_ = false;
    if (!tleLineOk(t.l1, '1') || !tleLineOk(t.l2, '2')) return false;
    char a[130] = {}, b[130] = {};  // the library edits what it is given
    strlcpy(a, t.l1, sizeof(a));
    strlcpy(b, t.l2, sizeof(b));
    sat_.line1[0] = 0;
    sat_.init(t.name, a, b);
    ok_ = true;
    return true;
  }
  void site(double lat, double lon) { lat_ = lat; lon_ = lon; sat_.site(lat, lon, 0); }
  SatNow at(time_t t, bool wantLight = true) {
    SatNow n;
    if (!ok_) return n;
    sat_.findsat((unsigned long)t);
    if (sat_.satrec.error || !isfinite(sat_.satEl)) return n;
    n.ok = true;
    n.el = sat_.satEl; n.az = sat_.satAz; n.range = sat_.satDist;
    n.altitude = sat_.satAlt; n.lat = sat_.satLat; n.lon = sat_.satLon;
    n.speed = sqrt(398600.4418 / (6371.0 + n.altitude));
    if (wantLight) n.sunlit = inSunlight(t, n.lat, n.lon, n.altitude);
    return n;
  }
  // The next pass reaching at least 10 degrees. With visibleOnly, it must be
  // dark on the ground while the satellite is in sunlight.
  Pass next(time_t from, int hours, bool visibleOnly, void (*pause)() = nullptr) {
    Pass p;
    if (!ok_) return p;
    const time_t stop = from + hours * 3600L;
    time_t t = from;
    int steps = 0;
    while (t < stop) {
      SatNow n = at(t, false);
      if (!n.ok) return p;
      if (pause && ++steps % 100 == 0) pause();
      if (n.el <= 0) {
        // Far below the horizon it cannot rise for a while, so stride over.
        t += n.el < -30 ? 240 : 40;
        continue;
      }
      time_t start = t;
      while (start > from - 1200 && at(start - 10, false).el > 0) start -= 10;
      time_t end = t;
      while (end < start + 1800 && at(end + 10, false).el > 0) end += 10;
      // For visible passes, keep only the stretch you can actually see: ten
      // degrees or more up, dark on the ground and the satellite in sunlight.
      time_t peak = start, first = 0, last = 0;
      float best = -90;
      for (time_t k = start; k <= end; k += 10) {
        const SatNow m = at(k, false);
        if (visibleOnly &&
            !(m.el >= 10 && astro::position(astro::SUN, k, lat_, lon_).alt < -6 && inSunlight(k, m.lat, m.lon, m.altitude)))
          continue;
        if (!first) first = k;
        last = k;
        if (m.el > best) { best = m.el; peak = k; }
      }
      const time_t horizonEnd = end;
      if (visibleOnly && first) { start = first; end = last; }
      if (best >= 10 && end > from && (!visibleOnly || last - first >= 60)) {
        p.found = true; p.visible = visibleOnly; p.start = start; p.peak = peak; p.end = end; p.peakEl = best;
        for (int i = 0; i < Pass::POINTS; i++) {
          SatNow m = at(start + (end - start) * i / (Pass::POINTS - 1), false);
          p.el[i] = m.el; p.az[i] = m.az;
        }
        p.startAz = p.az[0]; p.endAz = p.az[Pass::POINTS - 1]; p.peakAz = at(peak, false).az;
        strlcpy(p.name, sat_.satName, sizeof(p.name));
        return p;
      }
      t = horizonEnd + 60;
    }
    return p;
  }
  bool ok() const { return ok_; }
private:
  Sgp4 sat_;
  bool ok_ = false;
  double lat_ = 0, lon_ = 0;
};
