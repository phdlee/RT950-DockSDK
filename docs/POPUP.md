# Pop-up apps (`popup` kind, Dock version 2)

A popup is a small app that the Dock loads **on demand** and draws **over the current screen**: the main screen, or a
running app. A keyboard is one example; others are a quick note, a calculator, a call-sign lookup, a frequency picker,
a QSO logger an app asks for a line, a confirmation box.

| | |
|---|---|
| package / component kind | `"kind": "popup"` (`CPK_KIND_POPUP` = 4) |
| slot | the keyboard's: 12 KB code, 1 KB RAM. An active keyboard package is unloaded while the popup is open and put back afterwards |
| callbacks | `cec_popup_cb_t { begin, key, tick, exit }` (`cec_dock.h`) |
| opened by | 1. its menu icon (`"menu": true`), 2. its **hotkey**: hold the key on the main screen (`"hotkey": "#"`, `0-9 * #` or a key name), 3. an app: `dk->popup("Pkg", entry, &req)` |
| ends | `key()` returns 1 (done) or -1 (cancelled); EXIT held 1 s also ends it |

## The contract

```c
static cec_popup_req_t *s_r;
static void begin(cec_popup_req_t *r)            /* draw your box; leave the rest of the screen alone */
{
    s_r = r;                                     /* r->standalone: 1 = menu / hotkey, 0 = an app called you */
    gfx->fill(180, 0, 240, 140, C_DKGRAY);       /* r->arg, r->buf / r->max: what the caller passed */
}
static int key(uint8_t type, uint8_t k)          /* every key while you are open */
{
    if (type != EV_PRESS) return 0;
    if (k == K_EXIT) return -1;                  /* cancelled */
    if (k == K_MENU) { s_r->result = 42; return 1; }   /* done: fill result / buf first */
    return 0;                                    /* go on */
}
static const cec_popup_cb_t CB = { .begin = begin, .key = key };
const void *dock_main(int entry) { dk_modules(); return &CB; }
```

The calling app:

```c
static char buf[24];
static cec_popup_req_t req;                      /* must stay valid until the popup is done: static */
req.buf = buf; req.max = sizeof buf;
dk->popup("Multitap", 0, &req);                  /* 0 started, -1 not installed / load failed, -2 busy */
/* your key / tick pause; then: */
static void on_event(uint32_t ev, uint32_t arg)
{
    if (ev == CEC_AE_POPUP_DONE) { /* arg 1 = done, 0 = cancelled; redraw (the Dock cleared the screen) */ }
}
```

Opened from the menu or the hotkey, there is no caller: `req->standalone = 1`, `buf` is NULL; keep results in your data
area (`dk->data_write`) or settings. When it closes, the Dock redraws the screen underneath.

Rules: small and quick (it shares 12 KB / 1 KB with keyboards), no `dk->text_input` inside a popup (the keyboard is
unloaded meanwhile), draw directly or with a small canvas (over an app the canvas has 16 rows).

`package.json`:

```json
{ "name": "Multitap", "kind": "popup", "data_kb": 4,
  "components": [ { "kind": "popup", "bin": "build/popup.bin" }, { "kind": "app", "bin": "build/caller.bin" } ],
  "entries": [ { "name": "Note", "comp": 0, "id": 0, "menu": true, "hotkey": "#" },
               { "name": "Caller", "comp": 1, "id": 0, "menu": true } ] }
```

Makefile: `popup_KIND := popup`. Sample: `samples/multitap` (radio keypad multi-tap letters: 2 ABC ... 9 WXYZ, 1
punctuation, 0 space, `*` delete, `#` ABC / abc / 123) with an app that calls it.
