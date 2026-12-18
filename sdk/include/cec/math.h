/* cec/math.h - module MATH: the Dock's single precision libm (saves app flash). */
#ifndef CEC_MATH_H
#define CEC_MATH_H
#include "../cec_dock.h"

#define CEC_MOD_MATH  CEC_FOURCC('M', 'A', 'T', 'H')
#define CEC_MATH_VER  1u

typedef struct {
    cec_mod_hdr_t h;
    float (*sinf)(float);                                               /* single precision libm functions of the Dock (radians) */
    float (*cosf)(float);
    float (*sqrtf)(float);
    float (*log10f)(float);
    float (*atan2f)(float, float);
    float (*expf)(float);
    float (*powf)(float, float);
    float (*floorf)(float);
    float (*tanf)(float);
    float (*asinf)(float);
    float (*acosf)(float);
    float (*logf)(float);
    /* --- version 1 ends here --- */
} cec_math_t;

#endif
