/* cecgeo.h - positions for radio apps: distance, bearing, destination point, Maidenhead locators, formatting. Open source SDK, header only, single precision
   float (fast on the radio's FPU; about 10 m accuracy over 1000 km). Needs sinf / cosf / sqrtf / atan2f (cec_appkit.h or <math.h>). Degrees, metres. */
#ifndef CECGEO_H
#define CECGEO_H
#include <stdint.h>
#include <stdio.h>
#ifndef CEC_APP_H
#include <math.h>
#endif

#define CEC_EARTH_R 6371000.0f
#define CEC_DEG2RAD 0.017453292f
#define CEC_RAD2DEG 57.29578f

/* great circle distance (haversine) */
static inline float cec_geo_dist_m(float lat1, float lon1, float lat2, float lon2)
{
    float p1 = lat1 * CEC_DEG2RAD, p2 = lat2 * CEC_DEG2RAD, dp = (lat2 - lat1) * CEC_DEG2RAD, dl = (lon2 - lon1) * CEC_DEG2RAD;
    float sdp = sinf(dp * 0.5f), sdl = sinf(dl * 0.5f);
    float a = sdp * sdp + cosf(p1) * cosf(p2) * sdl * sdl;
    if (a > 1.0f) a = 1.0f;
    return 2.0f * CEC_EARTH_R * atan2f(sqrtf(a), sqrtf(1.0f - a));
}
/* initial bearing from point 1 to point 2, 0..360 (true north) */
static inline float cec_geo_bearing(float lat1, float lon1, float lat2, float lon2)
{
    float p1 = lat1 * CEC_DEG2RAD, p2 = lat2 * CEC_DEG2RAD, dl = (lon2 - lon1) * CEC_DEG2RAD;
    float y = sinf(dl) * cosf(p2), x = cosf(p1) * sinf(p2) - sinf(p1) * cosf(p2) * cosf(dl);
    float b = atan2f(y, x) * CEC_RAD2DEG;
    return b < 0.0f ? b + 360.0f : b;
}
/* the point reached from (lat, lon) going dist_m on the initial bearing */
static inline void cec_geo_dest(float lat, float lon, float bearing, float dist_m, float *lat2, float *lon2)
{
    float d = dist_m / CEC_EARTH_R, b = bearing * CEC_DEG2RAD, p1 = lat * CEC_DEG2RAD;
    float sp2 = sinf(p1) * cosf(d) + cosf(p1) * sinf(d) * cosf(b);
    if (sp2 > 1.0f) sp2 = 1.0f; else if (sp2 < -1.0f) sp2 = -1.0f;
    float p2 = atan2f(sp2, sqrtf(1.0f - sp2 * sp2));
    float l2 = lon * CEC_DEG2RAD + atan2f(sinf(b) * sinf(d) * cosf(p1), cosf(d) - sinf(p1) * sp2);
    *lat2 = p2 * CEC_RAD2DEG;
    float lo = l2 * CEC_RAD2DEG;
    while (lo > 180.0f) lo -= 360.0f;
    while (lo < -180.0f) lo += 360.0f;
    *lon2 = lo;
}
/* Maidenhead locator (4, 6 or 8 characters) -> the centre of the square. Returns 0 on a malformed locator. */
static inline int cec_grid_to_latlon(const char *g, float *lat, float *lon)
{
    int n = 0; while (g[n]) n++;
    if (n != 4 && n != 6 && n != 8) return 0;
    char a = g[0] >= 'a' ? (char)(g[0] - 32) : g[0], b = g[1] >= 'a' ? (char)(g[1] - 32) : g[1];
    if (a < 'A' || a > 'R' || b < 'A' || b > 'R' || g[2] < '0' || g[2] > '9' || g[3] < '0' || g[3] > '9') return 0;
    float lo = -180.0f + (a - 'A') * 20.0f + (g[2] - '0') * 2.0f, la = -90.0f + (b - 'A') * 10.0f + (g[3] - '0') * 1.0f, w = 2.0f, h = 1.0f;
    if (n >= 6) {
        char c = g[4] >= 'a' ? (char)(g[4] - 32) : g[4], d = g[5] >= 'a' ? (char)(g[5] - 32) : g[5];
        if (c < 'A' || c > 'X' || d < 'A' || d > 'X') return 0;
        w = 2.0f / 24.0f; h = 1.0f / 24.0f; lo += (c - 'A') * w; la += (d - 'A') * h;
    }
    if (n == 8) {
        if (g[6] < '0' || g[6] > '9' || g[7] < '0' || g[7] > '9') return 0;
        w /= 10.0f; h /= 10.0f; lo += (g[6] - '0') * w; la += (g[7] - '0') * h;
    }
    *lon = lo + w * 0.5f; *lat = la + h * 0.5f;
    return 1;
}
/* position -> locator with len 4, 6 or 8 characters (out must hold len + 1 bytes) */
static inline void cec_latlon_to_grid(float lat, float lon, char *out, int len)
{
    float lo = lon + 180.0f, la = lat + 90.0f;
    if (lo < 0) { lo = 0; }
    if (la < 0) { la = 0; }
    if (lo >= 360.0f) { lo = 359.9999f; }
    if (la >= 180.0f) { la = 179.9999f; }
    int f1 = (int)(lo / 20.0f), f2 = (int)(la / 10.0f);
    out[0] = (char)('A' + f1); out[1] = (char)('A' + f2);
    lo -= f1 * 20.0f; la -= f2 * 10.0f;
    int s1 = (int)(lo / 2.0f), s2 = (int)la;
    out[2] = (char)('0' + s1); out[3] = (char)('0' + s2);
    lo -= s1 * 2.0f; la -= s2;
    if (len >= 6) {
        int u1 = (int)(lo * 12.0f), u2 = (int)(la * 24.0f);
        if (u1 > 23) { u1 = 23; }
        if (u2 > 23) { u2 = 23; }
        out[4] = (char)('a' + u1); out[5] = (char)('a' + u2);
        lo -= u1 / 12.0f; la -= u2 / 24.0f;
        if (len >= 8) { int e1 = (int)(lo * 120.0f), e2 = (int)(la * 240.0f); if (e1 > 9) e1 = 9; if (e2 > 9) e2 = 9; out[6] = (char)('0' + e1); out[7] = (char)('0' + e2); }
    }
    out[len >= 8 ? 8 : len >= 6 ? 6 : 4] = 0;
}
/* "37 33.99N" style text: degrees and decimal minutes; axis 0 = latitude (N / S), 1 = longitude (E / W). Returns buf. */
static inline char *cec_geo_fmt_dm(char *buf, size_t n, float deg, int axis)
{
    char h = axis ? (deg < 0 ? 'W' : 'E') : (deg < 0 ? 'S' : 'N');
    if (deg < 0) deg = -deg;
    int d = (int)deg, m100 = (int)((deg - (float)d) * 6000.0f + 0.5f);      /* integers only: no float formatting (the radio's printf and floats do not mix in every build) */
    if (m100 >= 6000) { m100 -= 6000; d++; }
    snprintf(buf, n, axis ? "%03d %02d.%02d%c" : "%02d %02d.%02d%c", d, m100 / 100, m100 % 100, h);
    return buf;
}
#endif
