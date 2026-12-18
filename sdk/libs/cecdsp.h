/* cecdsp.h - small DSP building blocks for audio apps (open source SDK, header only, float, no heap): biquad filters, Goertzel tone detector, DC blocker,
   windowed sinc FIR design, Hann window, radix-2 FFT. Written for the radio's 9600 Hz receiver audio (api->audio_in_start) but rate independent.
   Needs sinf / cosf / sqrtf / atan2f (cec_appkit.h or <math.h>). */
#ifndef CECDSP_H
#define CECDSP_H
#include <stdint.h>
#include <string.h>
#ifndef CEC_APP_H
#include <math.h>
#endif
#define CEC_PI 3.14159265f

/* ---- biquad (RBJ cookbook), direct form 1 ---- */
typedef struct { float b0, b1, b2, a1, a2, x1, x2, y1, y2; } cec_biquad_t;
enum { CEC_BQ_LOWPASS, CEC_BQ_HIGHPASS, CEC_BQ_BANDPASS, CEC_BQ_NOTCH };
static inline void cec_biquad_design(cec_biquad_t *q, int type, float fc, float fs, float Q)
{
    float w = 2.0f * CEC_PI * fc / fs, c = cosf(w), s = sinf(w), al = s / (2.0f * Q), a0 = 1.0f + al, b0, b1, b2;
    switch (type) {
    case CEC_BQ_LOWPASS:  b0 = (1.0f - c) * 0.5f; b1 = 1.0f - c; b2 = b0; break;
    case CEC_BQ_HIGHPASS: b0 = (1.0f + c) * 0.5f; b1 = -(1.0f + c); b2 = b0; break;
    case CEC_BQ_BANDPASS: b0 = al; b1 = 0.0f; b2 = -al; break;                      /* constant 0 dB peak gain */
    default:              b0 = 1.0f; b1 = -2.0f * c; b2 = 1.0f; break;
    }
    q->b0 = b0 / a0; q->b1 = b1 / a0; q->b2 = b2 / a0; q->a1 = -2.0f * c / a0; q->a2 = (1.0f - al) / a0;
    q->x1 = q->x2 = q->y1 = q->y2 = 0.0f;
}
static inline float cec_biquad(cec_biquad_t *q, float x)
{
    float y = q->b0 * x + q->b1 * q->x1 + q->b2 * q->x2 - q->a1 * q->y1 - q->a2 * q->y2;
    q->x2 = q->x1; q->x1 = x; q->y2 = q->y1; q->y1 = y;
    return y;
}

/* ---- DC blocker (one pole high pass, r near 1: 0.995 at 9600 Hz = 7.7 Hz corner) ---- */
typedef struct { float r, x1, y1; } cec_dcblock_t;
static inline void cec_dcblock_init(cec_dcblock_t *d, float r) { d->r = r; d->x1 = d->y1 = 0.0f; }
static inline float cec_dcblock(cec_dcblock_t *d, float x) { float y = x - d->x1 + d->r * d->y1; d->x1 = x; d->y1 = y; return y; }

/* ---- Goertzel: the power of one frequency over a block of n samples ---- */
typedef struct { float coeff, s1, s2; int n, count; } cec_goertzel_t;
static inline void cec_goertzel_init(cec_goertzel_t *g, float freq, float fs, int n)
{
    g->coeff = 2.0f * cosf(2.0f * CEC_PI * freq / fs); g->s1 = g->s2 = 0.0f; g->n = n; g->count = 0;
}
/* returns 1 when a block is complete; *power = |X|^2 / n^2 (a full scale sine of amplitude A reads A^2 / 4) */
static inline int cec_goertzel(cec_goertzel_t *g, float x, float *power)
{
    float s = x + g->coeff * g->s1 - g->s2; g->s2 = g->s1; g->s1 = s;
    if (++g->count < g->n) return 0;
    float p = g->s1 * g->s1 + g->s2 * g->s2 - g->coeff * g->s1 * g->s2;
    *power = p / ((float)g->n * (float)g->n);
    g->s1 = g->s2 = 0.0f; g->count = 0;
    return 1;
}

/* ---- FIR design (windowed sinc, Hann) and a ring buffer filter ---- */
static inline void cec_fir_lowpass(float *taps, int n, float fc, float fs)        /* n odd is best; unity gain at DC */
{
    float c = (float)(n - 1) * 0.5f, sum = 0.0f, wc = 2.0f * CEC_PI * fc / fs;
    for (int i = 0; i < n; i++) {
        float k = (float)i - c, h = k == 0.0f ? wc / CEC_PI : sinf(wc * k) / (CEC_PI * k);
        float w = 0.5f - 0.5f * cosf(2.0f * CEC_PI * (float)i / (float)(n - 1));
        taps[i] = h * w; sum += taps[i];
    }
    for (int i = 0; i < n; i++) taps[i] /= sum;
}
typedef struct { const float *taps; float *hist; int n, pos; } cec_fir_t;           /* hist: n floats of your own memory */
static inline void cec_fir_init(cec_fir_t *f, const float *taps, float *hist, int n) { f->taps = taps; f->hist = hist; f->n = n; f->pos = 0; memset(hist, 0, sizeof(float) * (size_t)n); }
static inline float cec_fir(cec_fir_t *f, float x)
{
    f->hist[f->pos] = x;
    float y = 0.0f; int p = f->pos;
    for (int i = 0; i < f->n; i++) { y += f->taps[i] * f->hist[p]; if (--p < 0) p = f->n - 1; }
    if (++f->pos >= f->n) f->pos = 0;
    return y;
}

/* ---- FFT: in place radix-2, n a power of two (<= 1024), re / im arrays; hann window helper ---- */
static inline void cec_hann(float *x, int n) { for (int i = 0; i < n; i++) x[i] *= 0.5f - 0.5f * cosf(2.0f * CEC_PI * (float)i / (float)(n - 1)); }
static inline void cec_fft(float *re, float *im, int n)
{
    for (int i = 1, j = 0; i < n; i++) {                 /* bit reversal */
        int bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j]; re[j] = t; t = im[i]; im[i] = im[j]; im[j] = t; }
    }
    for (int len = 2; len <= n; len <<= 1) {
        float ang = -2.0f * CEC_PI / (float)len;
        for (int i = 0; i < n; i += len)
            for (int k = 0; k < len / 2; k++) {
                float wr = cosf(ang * (float)k), wi = sinf(ang * (float)k);
                int a = i + k, b = i + k + len / 2;
                float xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr;
                re[b] = re[a] - xr; im[b] = im[a] - xi; re[a] += xr; im[a] += xi;
            }
    }
}
#endif
