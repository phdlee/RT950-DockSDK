/* compat_internal.h - for compat_api.c / compat.c only: the Dock SDK with the module pointers, plus the old ABI layouts */
#ifndef COMPAT_INTERNAL_H
#define COMPAT_INTERNAL_H
#include "cec_sdk.h"            /* without CEC_COMPAT: the module pointers gfx, radio ... are visible here */
/* the old layouts (cec_app.h without its CEC_COMPAT switch: include it after cec_sdk.h) */
#define CEC_COMPAT_INTERNAL 1
#include "cec_app.h"
extern const cec_api_t g_compat_api;
#endif
