#pragma once
// Sun, Moon and planet positions, worked out on the clock itself.
// Method: Paul Schlyter's low precision formulas (good to a few arcminutes).
#include <math.h>
#include <time.h>

namespace astro {
static constexpr double D2R = 0.017453292519943295, R2D = 57.29577951308232;
static inline double wrap360(double a) { a = fmod(a, 360.0); return a < 0 ? a + 360.0 : a; }

enum Body { SUN, MOON, MERCURY, VENUS, MARS, JUPITER, SATURN, BODY_COUNT };
static const char *const BODY_NAMES[BODY_COUNT] = {"Sun", "Moon", "Mercury", "Venus", "Mars", "Jupiter", "Saturn"};

struct Position {
  double alt = 0, az = 0;       // degrees, azimuth from north through east
  double lon = 0, lat = 0;      // geocentric ecliptic longitude and latitude
  double dist = 0;              // from Earth: AU (Earth radii for the Moon)
  double helioLon = 0, helioR = 0;  // planets only
};

struct Orbit { double N, i, w, a, e, M; };

// d is days since 1999-12-31 00:00 UTC.
static inline double dayNumber(time_t t) { return (double)t / 86400.0 - 10956.0; }

static Orbit elements(Body b, double d) {
  switch (b) {
    case MERCURY: return {48.3313 + 3.24587e-5 * d, 7.0047 + 5.00e-8 * d, 29.1241 + 1.01444e-5 * d, 0.387098, 0.205635 + 5.59e-10 * d, 168.6562 + 4.0923344368 * d};
    case VENUS: return {76.6799 + 2.46590e-5 * d, 3.3946 + 2.75e-8 * d, 54.8910 + 1.38374e-5 * d, 0.723330, 0.006773 - 1.302e-9 * d, 48.0052 + 1.6021302244 * d};
    case MARS: return {49.5574 + 2.11081e-5 * d, 1.8497 - 1.78e-8 * d, 286.5016 + 2.92961e-5 * d, 1.523688, 0.093405 + 2.516e-9 * d, 18.6021 + 0.5240207766 * d};
    case JUPITER: return {100.4542 + 2.76854e-5 * d, 1.3030 - 1.557e-7 * d, 273.8777 + 1.64505e-5 * d, 5.20256, 0.048498 + 4.469e-9 * d, 19.8950 + 0.0830853001 * d};
    case SATURN: return {113.6634 + 2.38980e-5 * d, 2.4886 - 1.081e-7 * d, 339.3939 + 2.97661e-5 * d, 9.55475, 0.055546 - 9.499e-9 * d, 316.9670 + 0.0334442282 * d};
    case MOON: return {125.1228 - 0.0529538083 * d, 5.1454, 318.0634 + 0.1643573223 * d, 60.2666, 0.054900, 115.3654 + 13.0649929509 * d};
    default: return {0, 0, 282.9404 + 4.70935e-5 * d, 1.0, 0.016709 - 1.151e-9 * d, 356.0470 + 0.9856002585 * d};
  }
}

// Position in the orbit, turned into ecliptic x, y, z.
static void orbitXYZ(const Orbit &o, double &x, double &y, double &z) {
  const double M = wrap360(o.M) * D2R, e = o.e;
  double E = M + e * sin(M) * (1.0 + e * cos(M));
  for (int k = 0; k < 6; k++) E -= (E - e * sin(E) - M) / (1.0 - e * cos(E));
  const double xv = o.a * (cos(E) - e), yv = o.a * sqrt(1.0 - e * e) * sin(E);
  const double v = atan2(yv, xv), r = hypot(xv, yv);
  const double N = o.N * D2R, i = o.i * D2R, l = v + o.w * D2R;
  x = r * (cos(N) * cos(l) - sin(N) * sin(l) * cos(i));
  y = r * (sin(N) * cos(l) + cos(N) * sin(l) * cos(i));
  z = r * sin(l) * sin(i);
}

static Position position(Body b, time_t t, double latDeg, double lonDeg) {
  const double d = dayNumber(t);
  const Orbit sunOrbit = elements(SUN, d);
  double xs, ys, zs;
  orbitXYZ(sunOrbit, xs, ys, zs);
  const double Ls = wrap360(sunOrbit.w + sunOrbit.M), Ms = wrap360(sunOrbit.M);
  Position p;
  double x = xs, y = ys, z = zs;
  if (b == MOON) {
    const Orbit m = elements(MOON, d);
    orbitXYZ(m, x, y, z);
    double lon = atan2(y, x) * R2D, lat = atan2(z, hypot(x, y)) * R2D, r = sqrt(x * x + y * y + z * z);
    const double Mm = wrap360(m.M), Lm = wrap360(m.N + m.w + m.M);
    const double D = (Lm - Ls) * D2R, F = (Lm - m.N) * D2R, A = Mm * D2R, S = Ms * D2R;
    lon += -1.274 * sin(A - 2 * D) + 0.658 * sin(2 * D) - 0.186 * sin(S) - 0.059 * sin(2 * A - 2 * D) -
           0.057 * sin(A - 2 * D + S) + 0.053 * sin(A + 2 * D) + 0.046 * sin(2 * D - S) + 0.041 * sin(A - S) -
           0.035 * sin(D) - 0.031 * sin(A + S) - 0.015 * sin(2 * F - 2 * D) + 0.011 * sin(A - 4 * D);
    lat += -0.173 * sin(F - 2 * D) - 0.055 * sin(A - F - 2 * D) - 0.046 * sin(A + F - 2 * D) +
           0.033 * sin(F + 2 * D) + 0.017 * sin(2 * A + F);
    r += -0.58 * cos(A - 2 * D) - 0.46 * cos(2 * D);
    x = r * cos(lon * D2R) * cos(lat * D2R);
    y = r * sin(lon * D2R) * cos(lat * D2R);
    z = r * sin(lat * D2R);
  } else if (b != SUN) {
    double xh, yh, zh;
    orbitXYZ(elements(b, d), xh, yh, zh);
    double lon = atan2(yh, xh) * R2D, lat = atan2(zh, hypot(xh, yh)) * R2D;
    const double r = sqrt(xh * xh + yh * yh + zh * zh);
    if (b == JUPITER || b == SATURN) {  // the two giants tug on each other
      const double Mj = wrap360(elements(JUPITER, d).M) * D2R, Msa = wrap360(elements(SATURN, d).M) * D2R;
      if (b == JUPITER)
        lon += -0.332 * sin(2 * Mj - 5 * Msa - 67.6 * D2R) - 0.056 * sin(2 * Mj - 2 * Msa + 21 * D2R) +
               0.042 * sin(3 * Mj - 5 * Msa + 21 * D2R) - 0.036 * sin(Mj - 2 * Msa) + 0.022 * cos(Mj - Msa) +
               0.023 * sin(2 * Mj - 3 * Msa + 52 * D2R) - 0.016 * sin(Mj - 5 * Msa - 69 * D2R);
      else {
        lon += 0.812 * sin(2 * Mj - 5 * Msa - 67.6 * D2R) - 0.229 * cos(2 * Mj - 4 * Msa - 2 * D2R) +
               0.119 * sin(Mj - 2 * Msa - 3 * D2R) + 0.046 * sin(2 * Mj - 6 * Msa - 69 * D2R) +
               0.014 * sin(Mj - 3 * Msa + 32 * D2R);
        lat += -0.020 * cos(2 * Mj - 4 * Msa - 2 * D2R) + 0.018 * sin(2 * Mj - 6 * Msa - 49 * D2R);
      }
    }
    p.helioLon = wrap360(lon);
    p.helioR = r;
    x = r * cos(lon * D2R) * cos(lat * D2R) + xs;
    y = r * sin(lon * D2R) * cos(lat * D2R) + ys;
    z = r * sin(lat * D2R);
  }
  p.lon = wrap360(atan2(y, x) * R2D);
  p.lat = atan2(z, hypot(x, y)) * R2D;
  p.dist = sqrt(x * x + y * y + z * z);
  const double ecl = (23.4393 - 3.563e-7 * d) * D2R;
  const double ye = y * cos(ecl) - z * sin(ecl), ze = y * sin(ecl) + z * cos(ecl);
  const double ra = atan2(ye, x), dec = atan2(ze, hypot(x, ye));
  const double ut = fmod((double)t, 86400.0) / 3600.0;
  const double lst = wrap360(Ls + 180.0 + ut * 15.0 + lonDeg) * D2R;
  const double ha = lst - ra, lat = latDeg * D2R;
  p.alt = asin(sin(lat) * sin(dec) + cos(lat) * cos(dec) * cos(ha)) * R2D;
  p.az = wrap360(atan2(sin(ha), cos(ha) * sin(lat) - tan(dec) * cos(lat)) * R2D + 180.0);
  if (b == MOON) p.alt -= asin(1.0 / sqrt(x * x + y * y + z * z)) * R2D * cos(p.alt * D2R);  // parallax
  return p;
}

// Next time the body rises (up=true) or sets within a day and a bit; 0 if it does not.
static time_t nextCrossing(Body b, time_t from, double lat, double lon, bool up) {
  const double horizon = b == MOON || b == SUN ? -0.833 : -0.567;
  double before = position(b, from, lat, lon).alt - horizon;
  for (time_t t = from + 600; t <= from + 26 * 3600; t += 600) {
    const double after = position(b, t, lat, lon).alt - horizon;
    if (up ? (before < 0 && after >= 0) : (before >= 0 && after < 0))
      return t - 600 + (time_t)(600.0 * before / (before - after));
    before = after;
  }
  return 0;
}

struct MoonInfo {
  double elongation = 0;  // 0 new, 90 first quarter, 180 full
  double lit = 0;         // 0..1
  const char *name = "";
};
static MoonInfo moonInfo(time_t t) {
  MoonInfo m;
  m.elongation = wrap360(position(MOON, t, 0, 0).lon - position(SUN, t, 0, 0).lon);
  m.lit = (1.0 - cos(m.elongation * D2R)) / 2.0;
  static const char *const NAMES[8] = {"New moon", "Waxing crescent", "First quarter", "Waxing gibbous",
                                       "Full moon", "Waning gibbous", "Last quarter", "Waning crescent"};
  const double e = m.elongation;
  int i;
  if (e < 8 || e >= 352) i = 0;
  else if (e < 82) i = 1;
  else if (e < 98) i = 2;
  else if (e < 172) i = 3;
  else if (e < 188) i = 4;
  else if (e < 262) i = 5;
  else if (e < 278) i = 6;
  else i = 7;
  m.name = NAMES[i];
  return m;
}
// Next new (target 0) or full (target 180) moon.
static time_t nextPhase(time_t from, double target) {
  auto gap = [&](time_t t) { return wrap360(moonInfo(t).elongation - target); };
  time_t a = from;
  double ga = gap(a);
  for (int i = 0; i < 40 * 4; i++) {
    const time_t b = a + 6 * 3600;
    const double gb = gap(b);
    if (gb < ga) return a + (time_t)(6 * 3600 * (360.0 - ga) / (360.0 - ga + gb));
    a = b;
    ga = gb;
  }
  return 0;
}
// How much of Mercury or Venus is sunlit as seen from here, 0..1.
static double litFraction(const Position &planet, const Position &sun) {
  const double r = planet.helioR, d = planet.dist, R = sun.dist;
  return (1.0 + (r * r + d * d - R * R) / (2.0 * r * d)) / 2.0;
}
// How far Saturn's rings are tipped toward us, in degrees.
static double ringTilt(const Position &saturn) {
  const double i = 28.06 * D2R, node = 169.89 * D2R, l = saturn.lon * D2R, b = saturn.lat * D2R;
  return asin(sin(i) * cos(b) * sin(l - node) - cos(i) * sin(b)) * R2D;
}
static inline const char *compass(double az) {
  static const char *const P[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return P[((int)floor(wrap360(az) / 45.0 + 0.5)) % 8];
}
}  // namespace astro
