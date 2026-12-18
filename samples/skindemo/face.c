/*
 * skindemo / face.c - the SKIN component: draws parts of the Dock's main screen (CEC_SCR_MAIN). Every part it does not
 * want is handed back to the Dock's own drawing with skin->classic(e).
 * Here: the frequency panel of each VFO gets an amber "LCD" look; everything else stays classic.
 */
#include "cec_sdk.h"

#define AMBER  RGB565(255, 176, 0)
#define DARK   RGB565(24, 16, 0)

static void panel(int v)
{
    cec_vfo_info_t i; skin->vfo(v, &i);
    int y = 0x31 + 0x59 * v;                     /* the classic panel rows of VFO A / B / C (ui_main.c panel_y) */
    char b[16];
    unsigned long f = i.rx_f10 / 100u;           /* kHz */
    dk_sprintf(b, sizeof b, "%3lu.%03lu", f / 1000u, f % 1000u);
    gfx->canvas_open(38, 240, y, y + 36, DARK);
    gfx->rect(y, 38, 200, 36, i.selected ? AMBER : RGB565(90, 60, 0));
    gfx->text(y + 6, 50, b, FONT24, DARK, AMBER);
    gfx->text(y + 10, 180, i.ch_mode ? "MR" : "VFO", FONT16, DARK, AMBER);
    gfx->canvas_flush();
}

/* the Dock draws the main screen as FACE_ALL (everything), FACE_VFO (one VFO block) or single parts; inside classic() no
   further events come, so the skin draws its panels after the classic drawing of the bigger parts */
static void draw(const cec_face_ev_t *e)
{
    bool main = e->screen == CEC_SCR_MAIN && e->ui_mode == 0;
    if (main && e->part == FACE_PANEL) { panel(e->vfo); return; }
    skin->classic(e);
    if (!main) return;
    if (e->part == FACE_VFO) panel(e->vfo);
    else if (e->part == FACE_ALL || e->part == FACE_PANELS) { for (int v = 0; v < 3; v++) panel(v); }
}

static void on_exit(void) { dk_log("skin off"); }

static const cec_skin_cb_t CB = { .draw = draw, .exit = on_exit, .screens = 1u << CEC_SCR_MAIN };

const void *dock_main(int entry)
{
    dk_modules();
    dk_log("skin on (entry %d)", entry);
    return &CB;
}
