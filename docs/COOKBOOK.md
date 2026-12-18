# Cookbook

Short recipes. Signatures are in `API_REFERENCE.md`; complete working code is in the samples named with each recipe.
Coordinates: most drawing functions take `(y, x, ...)`; colours `(bg, fg)`; frequencies in 10 Hz units (`f10`,
145.500 MHz = `14550000`).

## A list menu (UP / DOWN / MENU / EXIT)

```c
static const char *ITEMS[] = { "Receive", "GPS", "Name" };
static int s_sel;

static void draw_list(void)
{
    gfx->fill(52, 0, 240, 3 * 24, C_BLACK);
    for (int i = 0; i < 3; i++)
        gfx->text(56 + i * 24, 8, ITEMS[i], FONT16, i == s_sel ? C_SEL : C_BLACK, C_WHITE);
}
static void on_key(uint8_t type, uint8_t key)
{
    if (type == EV_ENC) key = key == K_ENC_CW ? K_DOWN : K_UP;          /* the encoder moves too */
    else if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_UP)   s_sel = (s_sel + 2) % 3;
    if (key == K_DOWN) s_sel = (s_sel + 1) % 3;
    if (key == K_EXIT) { dk->quit(); return; }
    if (key == K_MENU) dk_log("open %s", ITEMS[s_sel]);
    draw_list();
}
```

## Receive a frequency and show an S-meter

```c
static uint32_t s_t;
static void start_rx(void) { radio->rx_tune(14550000, RX_FM); }      /* speaker on; released when the app ends */
static void on_tick(void)
{
    if (dk->millis() - s_t < 100) return;                               /* 10 updates a second */
    s_t = dk->millis();
    int w = radio->rx_rssi() / 2; if (w > 220) w = 220;                 /* raw ~2 per dB */
    gfx->canvas_open(10, 230, 150, 165, C_BLACK);                       /* 16 rows: fine without RAM_TOP */
    gfx->fill(152, 10, w, 12, C_GREEN);
    gfx->canvas_flush();
}
```

## GPS position (sample: `samples/gpsinfo`; `perms: ["gps"]` switches the GPS on)

```c
cec_gps_t g;
char b[40];
if (gps->get(&g) && g.fix) {
    /* never %f: it restarts the radio on Docks up to 1.8 - print 1e-6 degrees as integers (see samples/gpsinfo) */
    int32_t a = g.lat < 0 ? -g.lat : g.lat;
    dk_sprintf(b, sizeof b, "%s%ld.%05ld", g.lat < 0 ? "-" : "",
               (long)(a / 1000000), (long)((a / 10) % 100000));
} else {
    dk_sprintf(b, sizeof b, "no fix");
}
gfx->line(100, b, FONT16, C_BLACK, C_WHITE);
```

## Ask the user for text (sample: `samples/hello`, entry 2)

```c
static char s_name[11] = "N0CALL";
static const cec_input_req_t REQ = { "Call sign", s_name, sizeof s_name, CEC_TI_UPPER | CEC_TI_NOSPACE };

dk->text_input(&REQ);                        /* returns at once; the keyboard package draws over your screen */

static void on_event(uint32_t ev, uint32_t arg)
{
    if (ev == CEC_AE_INPUT_DONE) { dk_log("name %s ok=%lu", s_name, (unsigned long)arg); draw(); }
    if (ev == CEC_AE_RESUME) draw();         /* redraw after anything covered the screen */
}
static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .event = on_event };
```

## Settings and own data (sample: `samples/hello`)

```c
/* package.json: "settings": [ { "key": "level", "label": "Level", "type": "int", "min": 0, "max": 9, "default": 5 } ],
                 "data_kb": 4 */
int level = dk_cfg("level", 5);
int i = dk->cfg_find("level"); if (i >= 0) dk->cfg_set(i, level + 1);   /* rewrites a sector: only on a user action */

uint32_t runs = 0;
dk->data_read(0, &runs, sizeof runs);        /* 0xFFFFFFFF when never written */
if (runs == 0xFFFFFFFFu) runs = 0;
runs++;
dk->data_write(0, &runs, sizeof runs);       /* rare: a 4 KB erase each time */
```

`CEC_AE_CFG` arrives in `event` when the user changes a setting in System Settings while your app runs.

## A disk0 file (sample: `samples/satlist`)

```c
uint16_t id = disk->find_name("mylog.txt", NULL);
if (id) disk->remove(id);                    /* a file is written once: replace = delete + create */
if (disk->create(CEC_TMP_APP, 0, 0, "mylog.txt", 0)) {      /* CEC_TMP_LZ4 as flags for compressed */
    disk->append("hello\n", 6);
    disk->close();
}
char buf[16];
int n = disk->read(disk->find_name("mylog.txt", NULL), 0, buf, sizeof buf - 1);
buf[n > 0 ? n : 0] = 0;
```

## Play a tone on the speaker

```c
static uint32_t s_ph;
static int fill(uint16_t *dst, int n)        /* interrupt context: no drawing, no flash, no log */
{
    for (int i = 0; i < n; i++) { s_ph += 1000u * 65536u / 8000u; dst[i] = (s_ph & 0x8000u) ? 0x900 : 0x700; }
    return n;
}
audio->out_start(8000, fill);                /* 1 kHz square wave, 12 bit samples, mid 0x800 */
audio->speaker(true);
/* ... */
audio->out_stop();                           /* also done by the Dock when the app ends */
```

## Transmit (read TX_RULES.md first; sample: `samples/beacon`, `samples/digital`; `perms: ["tx"]`)

```c
if (key == K_MENU && radio->tx_allowed(14550000))          /* in on_key: only after the user asked for it */
    tx->dtmf_send("123#", 80, 80);                         /* digits, on / off ms */
```

Never transmit on your own at start-up; let the user press a key. `tx->audio_begin(f10, power, max_seconds)` sends
your `audio->out_start` audio as FM until `tx->audio_end()` (the Dock ends it at the time-out, PTT or EXIT).

## A timer without blocking

```c
static uint32_t s_next;
static void on_tick(void)
{
    uint32_t now = dk->millis();
    if ((int32_t)(now - s_next) < 0) return;
    s_next = now + 500;                      /* every 500 ms */
    /* ... */
}
```

## Fonts and images from assets (sample: `samples/bigread`)

```c
#include "assets.h"                          /* generated from assets.json (Makefile: ASSETS := assets.json) */
static cec_font_t s_f;
font->open_asset(&s_f, ASSET_T22_OFF);
font->text(&s_f, 80, 10, "Grüße 안녕", C_WHITE, C_BLACK);            /* only the glyphs in "range" */
gfx->asset_img(200, 0, ASSET_LOGO_W, ASSET_LOGO_H, ASSET_LOGO_OFF, ASSET_LOGO_LEN);
```

## Helper libraries

APRS / AX.25 frames, POCSAG, scanning, DSP, CRC, distance / Maidenhead: `sdk/libs` (SDK_GUIDE section 4b). Add
`sdk/libs/dockc.c` to the component and `-I../../sdk/libs`.

## CW / RTTY / WEFAX / time stations with the Dock's decoders (sample: `samples/hfdecsvc`)

```c
static uint8_t mem[240 / 2 * 112 + 1024] __attribute__((aligned(8)));   /* app RAM; WEFAX: the 240 x 112 picture */
radio->rx_tune(f10, RX_DSB);                         /* or the Si4732 (bcast): CW / USB / LSB, AM for time stations */
hfdec->start(CEC_HF_CW, mem, sizeof mem, 0, 0);      /* CEC_HF_RTTY, CEC_HF_WEFAX (w, h), CEC_HF_TIME */
hfdec->set(CEC_HFP_SHIFT, 450);                      /* RTTY shift; CEC_HFP_BAUD 5000 = 50 Bd; WEFAX CEC_HFP_LPM 60 */
/* tick: */
char b[48]; int n = hfdec->text(b, sizeof b - 1);   /* new characters ('\n' new line) */
cec_hf_state_t s; hfdec->state(&s);                  /* tone, WPM / baud, SNR; TIME: t_valid, t_hh:t_mm:t_ss, station */
hfdec->draw(y, 0, 240, 112, 0);                      /* WEFAX: only the new rows; it scrolls up when full */
hfdec->stop();
```
A time station lock (TIME) also sets the slot clock of the `decode` module for the next 2 hours (no GPS needed for FT8).

## An FT8 / FT4 QSO with the Dock's QSO service (app: CEC Digital; `perms: ["tx", "radio", "gps"]`)

```c
decode->start(CEC_DEC_FT8, pool, sizeof pool, keep);
radio->rx_tune(2107400u, RX_DSB);                    /* 21.074 MHz, the BK4829 */
decode->qso_begin(2107400u, 1500, true, 4);          /* -5 = no call sign set in the radio */
decode->qso_cq();                                    /* or decode->qso_answer(&line) for a decoded CQ */
cec_qso_state_t q; decode->qso_state(&q);            /* q.dx, q.state (CEC_QS_*), q.tx_msg, q.tx_now, q.progress */
decode->qso_halt();                                  /* EXIT / PTT: stop at once */
```
While decoding, `decode->wf_live(132, 170, CEC_PAL_CLASSIC)` shows a live waterfall with the call signs (Dock v3; the LCD
scrolls, no app RAM); `decode->wf_live(0, 0, 0)` when the view changes - the band is the app's again.
The Dock transmits in our slots (0.5 s in) only with a slot clock and only on the 17 / 15 / 12 / 10 m bands, and logs the
QSO in the radio's QSO log. A crystal error per band: pass a smaller `audio_hz` (`qso_dial`), as CEC Digital does.
Below 30 MHz CEC Digital receives on the Si4732 instead (`bcast->power_up(SI_USB, 2)`, SSB_MODE 3 kHz, `tune` + `bfo`,
`radio->rx_off()`): the decode service takes whatever the receiver plays; the QSO service still transmits on the BK4829 and the Dock
takes the Si4732 off the antenna for each transmission. Mute it meanwhile (`set_prop(0x4001, 3)` while `qso_state().tx_now`).

## DMR / D-STAR signalling with the Dock's DV decoder (app: DV Scanner; `perms: ["radio"]`)

```c
static uint8_t pool[15360] __attribute__((aligned(8)));   /* app RAM: dv->mem_bytes() (decoder 6.3 KB + audio ring 8 KB) */
static cec_dv_ev_t ev[4];                                 /* app RAM too: the Dock checks the buffers (not the stack) */
dv->start(pool, sizeof pool);                            /* -3: decode / hfdec runs */
radio->rx_tune(43345000u, RX_FM);                        /* after start: the speaker stays muted (CEC_DVP_MONITOR 1 = on) */
/* tick: */
int n = dv->events(ev, 4);                               /* CEC_DVK_CALL: ev.src -> ev.dst (CEC_DVF_GROUP = TG), D-STAR ev.from -> ev.to;
                                                            ALIAS / TEXT: ev.text */
cec_dv_state_t s; dv->state(&s);                         /* s.proto, s.active (bit 0 TS1, 1 TS2, 2 D-STAR), s.src[], s.alias[], s.sig */
int8_t sc[128]; dv->scope(sc, 128);                      /* the last symbols, +-96 outer / +-32 inner levels (static buffer) */
dv->stop();
```
Draw little per tick (the Dock decodes in the main loop from a 340 ms ring: DV Scanner draws one screen part a tick).
Test without a radio: `python -I sdk/testgen/gen_dv.py x.wav` (DMR, D-STAR, YSF, P25), then `audio_set_rx` + `set_rf_signal`
in a test.

## StandAlone: the processor for your app only (Dock 5)

```c
if (dk->version >= 5) dk->standalone(true);              /* a game, an emulator, a timing-critical loop, register tests */
/* ... the Dock leaves the radio chips, CAT, GPS, modules, residents alone; keys, PTT, your tick and audio IRQs go on ... */
dk->standalone(false);                                   /* or just quit: it ends with the app */
```
Registers you write with `radio->bk_write` stay as they are (no receive task re-applies them). No CAT meanwhile: the Manager
and `docktest` log reading wait until it is off. A battery check every 10 s still runs; an empty battery turns it off.

## Receiver audio through the MCU (`perms: ["radio", "audio"]`)

```c
audio->in_start(in_cb);                 /* ADC PA2, 9600 Hz, blocks of 2048 (interrupt context: no drawing) */
audio->out_start(9600, out_fill);       /* DAC -> speaker (PC12 low), 12 bit, mid 0x800 */
audio->speaker(true);
radio->rx_tune(f10, RX_FM);             /* the source; turn it down: radio->bk_write(chip_of(f10), 0x48, 0xB000 | g2 << 4 | dac) */
```
`in_cb` filters / shifts / amplifies into a ring, `out_fill` empties it (about 0.3 s latency with 2048 sample blocks). The
BK4829 AF output feeds both the ADC and the speaker amplifier: lower REG_48 until the direct audio is quiet and raise the MCU
gain (show the ADC level on the screen to find that point).

## CW contacts with the Dock's keyer and decoders (app: CEC CW; `perms: ["radio", "tx", "bcast", "audio"]`)

```c
cec_vfo_cfg_t v; radio->vfo_get(cur, &v); v.mod = 3;      /* the selected slot in CW (3) or FCW (4): the keyer sends on it */
radio->vfo_set(cur, &v, CEC_VF_MOD | CEC_VF_FREQ);
tx->cw_keyer(CEC_CWK_ON);                                /* tx v2: paddles of the CW settings, TX Ready, side tone; PTT stays the app's */
tx->cw_send("CQ CQ DE K1ABC K");                         /* a message (PTT / MENU in the app); tx->cw_abort() stops it */
cec_cw_state_t cs; tx->cw_state(&cs);                    /* cs.tx, cs.sending, cs.sent (the last characters), cs.wpm, cs.tone */
tx->cw_set(22, 650);                                     /* the radio's CW speed / tone (saved) */

static uint8_t mem[5632] __attribute__((aligned(8)));     /* hfdec v2 CWM: up to 4 signals at once */
hfdec->start(CEC_HF_CWM, mem, sizeof mem, 4, 0);
cec_hf_chan_t ch[4]; hfdec->chans(ch, 4);                /* ch[i].id (0 = free), tone_hz, speed (WPM x 10), sync */
char t[48]; int n = hfdec->chan_text(i, t, sizeof t);    /* channel i's new characters */
```
The keyer runs in the Dock's 1 ms interrupt and StandAlone while it sends: CAT pauses (the Manager, `docktest` log reading),
and with Paddle "Jack only" / "Side + Jack" the cable's UART is the key input while the keyer is on (tests: `{"setting":
"Paddle", "value": "Side keys"}` first). Below 18 MHz the slot cannot take the frequency: turn the keyer off (receive only).
The CWM scan runs at 9600 Hz (300..2500 Hz, 20 Hz bins); a channel is let go 8 s after its signal stops.
`sdk/testgen/gen_cw.py` makes a WAV with several CW signals for `audio_set_rx`.

## A satellite station (app: CEC SAT; `perms: ["radio", "gps", "audio"]`; data: sats.tle + satinfo.db from the Manager)

```c
int n = sat->cat_count();                                  /* the catalogue (disk0 sats.tle) */
cec_sat_t s; sat->cat_get(i, &s); uint32_t no = sat->norad_of(&s);
int32_t la, lo, al; sat->sub_set(&s, now, &la, &lo, &al);  /* v4: the ground point (a world map: wmap->xy) */
cec_look_t l; sat->look_set(&s, now, &obs, &l);           /* az / el x10, range, range rate */
cec_pass_t p; sat->pass_set(&s, now, 6 * 3600, &obs, 5, &p);   /* ~0.1 s CPU per 6 h: one satellite a tick */
cec_satinfo_t ci; sat->info_get(no, 0, &ci);              /* its channels; sat->doppler(ci.down_lo, l.rate_cms, 0) */
cec_resv_pass_t r = { .norad = no, .aos = p.aos, .los = p.los, .entry = 1, .max_el = p.max_el, .score = 60 };
strncpy(r.name, name, 15); sat->resv_pass(&r);            /* v5: the Dock calls entry 1 at this pass (dk->launch_arg() = no); it computes nothing itself */
tlm->start(CEC_TLM_AX25_1200, mem, sizeof mem);            /* telemetry frames: tlm->state(), tlm->frame(0, &f) */
```
Tune the slot with `radio->vfo_set` (rx = downlink, tx = uplink by offset / dir: up to 600 MHz since 2026-11-30, a V / U split).
Two components (a browser and a tracker) give each screen the whole app RAM; `dk->launch("CEC SAT", 1, norad)` switches.
Test data: `sdk/testgen/gen_sat.py` (a TEST-SAT over the emulator's position one minute after it runs) and the
`{"disk0": {...}}` docktest step.

