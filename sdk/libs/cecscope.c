/* cecscope.c - spectrum / waterfall library (cecscope.h). Uses the gfx and math modules (dk_modules() first). */
#include "cecscope.h"

/* ---------------- FFT ---------------- */
void csc_fft_table(float *cs, int n)
{
    for (int k = 0; k < n / 2; k++) { float a = 6.2831853f * (float)k / (float)n; cs[k] = mathf->cosf(a); cs[n / 2 + k] = mathf->sinf(a); }
}

void csc_hann(float *x, int n, const float *cs)
{
    /* w(i) = 0.5 - 0.5 cos(2 pi i / n); cos(2 pi i / n) = cs[i] for i < n / 2, cs[n - i] for i >= n / 2 */
    for (int i = 0; i < n; i++) x[i] *= 0.5f - 0.5f * (i < n / 2 ? cs[i] : i == n / 2 ? -1.0f : cs[n - i]);
}

void csc_fft(float *re, float *im, int n, const float *cs)
{
    for (int i = 1, j = 0; i < n; i++) {                       /* bit reversal */
        int b = n >> 1;
        for (; j & b; b >>= 1) j ^= b;
        j |= b;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        int half = len >> 1, step = n / len;
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < half; k++) {
                float wr = cs[k * step], wi = -cs[n / 2 + k * step];
                int a = i + k, b = a + half;
                float tr = re[b] * wr - im[b] * wi, ti = re[b] * wi + im[b] * wr;
                re[b] = re[a] - tr; im[b] = im[a] - ti;
                re[a] += tr; im[a] += ti;
            }
    }
}

void csc_levels(const float *re, const float *im, int from, int to, uint8_t *out, float floor_db, float range_db)
{
    float k = 255.0f / range_db;
    for (int i = from; i < to; i++) {
        float p = re[i] * re[i] + im[i] * im[i] + 1e-12f;
        float v = (10.0f * mathf->log10f(p) - floor_db) * k;
        out[i - from] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
}

void csc_cols(const uint8_t *bins, int n, uint8_t *cols, int w)
{
    if (n <= 0 || w <= 0) return;
    for (int c = 0; c < w; c++) {
        if (n >= w) {                                         /* several bins per column: the strongest */
            int a = c * n / w, b = (c + 1) * n / w; if (b <= a) b = a + 1;
            uint8_t m = 0; for (int i = a; i < b && i < n; i++) if (bins[i] > m) m = bins[i];
            cols[c] = m;
        } else {                                              /* zoomed in: linear interpolation */
            int p = c * (n - 1) * 256 / (w > 1 ? w - 1 : 1), i = p >> 8, f = p & 255;
            cols[c] = (uint8_t)(i + 1 < n ? (bins[i] * (256 - f) + bins[i + 1] * f) >> 8 : bins[n - 1]);
        }
    }
}

void csc_smooth(uint8_t *disp, uint8_t *peak, const uint8_t *cols, int w, int decay, int peak_fall)
{
    for (int i = 0; i < w; i++) {
        int v = cols[i], d = disp[i];
        d = v >= d ? v : (d - decay > v ? d - decay : v);    /* fast attack, slow decay */
        disp[i] = (uint8_t)d;
        if (peak) { int p = peak[i]; p = d >= p ? d : (p - peak_fall > d ? p - peak_fall : d); peak[i] = (uint8_t)p; }
    }
}

uint8_t csc_noise(const uint8_t *cols, int w)
{
    uint16_t h[32] = {0};
    for (int i = 0; i < w; i++) h[cols[i] >> 3]++;
    int need = w / 4, acc = 0;
    for (int b = 0; b < 32; b++) { acc += h[b]; if (acc >= need) return (uint8_t)(b * 8 + 4); }
    return 0;
}

/* ---------------- colour ---------------- */
uint16_t csc_mix(uint16_t a, uint16_t b, int t)
{
    int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
    return (uint16_t)(((ar + ((br - ar) * t >> 8)) << 11) | ((ag + ((bg - ag) * t >> 8)) << 5) | (ab + ((bb - ab) * t >> 8)));
}

void csc_palette(uint16_t pal[256], int style)
{
    static const uint16_t CLASSIC[] = { RGB565(0, 0, 0), RGB565(4, 8, 48), RGB565(8, 40, 150), RGB565(0, 150, 220), RGB565(30, 220, 140),
                                        RGB565(250, 230, 40), RGB565(255, 90, 20), RGB565(255, 30, 60), RGB565(255, 255, 255) };
    static const uint16_t FIRE[] = { RGB565(0, 0, 0), RGB565(60, 0, 10), RGB565(160, 10, 10), RGB565(240, 90, 0), RGB565(255, 200, 40), RGB565(255, 255, 230) };
    static const uint16_t OCEAN[] = { RGB565(0, 0, 0), RGB565(0, 16, 60), RGB565(0, 70, 130), RGB565(0, 160, 170), RGB565(80, 230, 220), RGB565(240, 255, 255) };
    static const uint16_t SPEC[] = { RGB565(0, 90, 120), RGB565(0, 190, 170), RGB565(60, 230, 90), RGB565(240, 230, 40), RGB565(255, 140, 20), RGB565(255, 40, 50) };
    const uint16_t *s; int n;
    switch (style) {
    case CSC_PAL_FIRE: s = FIRE; n = 6; break;
    case CSC_PAL_OCEAN: s = OCEAN; n = 6; break;
    case CSC_PAL_SPECTRUM: s = SPEC; n = 6; break;
    default: s = CLASSIC; n = 9; break;
    }
    for (int i = 0; i < 256; i++) {
        int p = i * (n - 1), k = p / 255, f = (p % 255) * 256 / 255;
        pal[i] = k >= n - 1 ? s[n - 1] : csc_mix(s[k], s[k + 1], f);
    }
}

/* ---------------- spectrum ---------------- */
void csc_spec_draw(int y, int x, int w, int h, const uint8_t *cols, const uint8_t *peak, const uint16_t *pal,
                   uint16_t bg, uint16_t grid, int grid_px, int flags)
{
    gfx->fill(y, x, w, h, bg);
    if ((flags & CSC_GRID) && grid_px > 0) {
        for (int c = grid_px; c < w; c += grid_px) for (int r = 0; r < h; r += 3) gfx->fill(y + r, x + c, 1, 1, grid);
        for (int r = h / 2; r < h; r += h / 2) for (int c = 0; c < w; c += 3) gfx->fill(y + r, x + c, 1, 1, grid);
    }
    int prev = -1;
    for (int c = 0; c < w; c++) {
        int v = cols[c] * h / 255;
        if (v > h) v = h;
        if ((flags & CSC_FILL) && v > 0) {
            /* the bar: colour by height in 4 px steps, dimmer at the foot (a soft gradient look) */
            for (int r = 0; r < v; r += 4) {
                int seg = v - r < 4 ? v - r : 4;
                uint16_t col = pal[(r + seg) * 255 / h];
                if (flags & CSC_GLOW) col = csc_mix(csc_mix(col, bg, 150), col, 256 * (r + seg) / (v ? v : 1));
                gfx->fill(y + h - r - seg, x + c, 1, seg, col);
            }
        }
        if (flags & CSC_LINE) {
            int top = y + h - v - 1;
            if (prev >= 0) { int a = prev < top ? prev : top, b = prev < top ? top : prev; gfx->fill(a, x + c, 1, b - a + 1, pal[255 * v / (h ? h : 1)] | 0x2104u); }
            else gfx->fill(top, x + c, 1, 1, C_WHITE);
            prev = top;
        }
        if ((flags & CSC_PEAK) && peak) {
            int pv = peak[c] * h / 255;
            if (pv > v + 1 && pv <= h) gfx->fill(y + h - pv, x + c, 1, 1, RGB565(220, 230, 255));
        }
    }
}

/* ---------------- waterfall ---------------- */
void csc_wf_init(csc_wf_t *wf, uint8_t *mem, int w, int h)
{
    wf->buf = mem; wf->w = w; wf->h = h; wf->head = 0; wf->rows = 0; wf->bits = 8;
    if (mem) for (int i = 0; i < w * h; i++) mem[i] = 0;
}
void csc_wf_init4(csc_wf_t *wf, uint8_t *mem, int w, int h)
{
    wf->buf = mem; wf->w = w; wf->h = h; wf->head = 0; wf->rows = 0; wf->bits = 4;
    if (mem) for (int i = 0; i < w * h / 2; i++) mem[i] = 0;
}

void csc_wf_push(csc_wf_t *wf, const uint8_t *row)
{
    if (!wf->buf) return;
    wf->head = (wf->head + wf->h - 1) % wf->h;                 /* newest first: the rows run head, head + 1 ... */
    if (wf->bits == 4) {
        uint8_t *d = wf->buf + wf->head * (wf->w / 2);
        for (int i = 0; i < wf->w / 2; i++) d[i] = (uint8_t)((row[2 * i] & 0xF0) | (row[2 * i + 1] >> 4));
    } else {
        uint8_t *d = wf->buf + wf->head * wf->w;
        for (int i = 0; i < wf->w; i++) d[i] = row[i];
    }
    if (wf->rows < wf->h) wf->rows++;
}

int csc_wf_rows(const csc_wf_t *wf) { return wf->rows; }

void csc_wf_draw(const csc_wf_t *wf, int y, int x, const uint16_t *pal, uint16_t *line)
{
    if (!wf->buf) return;
    gfx->lcd_window(x, y, x + wf->w, y + wf->h);
    for (int r = 0; r < wf->h; r++) {
        int rr = (wf->head + r) % wf->h;
        if (wf->bits == 4) { const uint8_t *s = wf->buf + rr * (wf->w / 2); for (int i = 0; i < wf->w / 2; i++) { line[2 * i] = pal[(s[i] & 0xF0) | 8]; line[2 * i + 1] = pal[((s[i] & 0x0F) << 4) | 8]; } }
        else { const uint8_t *s = wf->buf + rr * wf->w; for (int i = 0; i < wf->w; i++) line[i] = pal[s[i]]; }
        gfx->lcd_push(line, (uint32_t)wf->w);
    }
}
