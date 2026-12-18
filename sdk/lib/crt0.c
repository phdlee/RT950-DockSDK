/*
 * crt0.c - start-up of every Dock component (linked first; do not edit it in an app).
 * Holds the 64 byte component header (sdk/tools/mkcpk.py fills sizes / CRC) and the start() the Dock calls:
 * copies .data, clears .bss, keeps the Dock pointer, then calls the component's dock_main(entry), whose return value
 * is the callback table of its kind (cec_app_cb_t / cec_skin_cb_t / cec_res_cb_t / cec_input_cb_t).
 */
#include "cec_sdk.h"

extern uint32_t _sidata[], _sdata[], _edata[], _sbss[], _ebss[];
extern char _ram_size[];

const cec_dock_t *dk;

/* the kind of this component (dock.mk: <comp>_KIND := app | skin | resident | input | popup -> -DCDK_KIND_BUILD=0..4) */
#ifndef CDK_KIND_BUILD
#define CDK_KIND_BUILD 0
#endif
#if CDK_KIND_BUILD == 1
#define CDK_EXEC CDK_SKIN_BASE
#elif CDK_KIND_BUILD == 2
#define CDK_EXEC CDK_RES_BASE
#elif CDK_KIND_BUILD == 3 || CDK_KIND_BUILD == 4                 /* input, popup: the same slot */
#define CDK_EXEC CDK_INPUT_BASE
#else
#define CDK_EXEC CDK_APP_BASE
#endif

static const void *cdk_start(const cec_dock_t *d, int entry)
{
    uint32_t *s = _sidata, *p = _sdata;
    while (p < _edata) *p++ = *s++;
    for (p = _sbss; p < _ebss; p++) *p = 0;
    dk = d;
    return dock_main(entry);
}

__attribute__((section(".cdk_header"), used))
const cdk_comp_t cdk_header = {
    .magic = CCMP_MAGIC,
    .hdr_ver = CCMP_HDR_VER,
    .dock_api = CEC_DOCK_VERSION,
    .exec_base = CDK_EXEC,
    .start = cdk_start,
    .ram_base = (uint32_t)_sdata,
    .ram_size = (uint32_t)_ram_size,
    .kind = CDK_KIND_BUILD,
};
