/*
 * multitap - a POPUP package (CPK_KIND_POPUP): radio-style multi-tap text entry drawn over whatever is on the screen.
 *
 * Keypad legend matches the radio's 3 x 4 pad:
 *   1 .,?   2 ABC   3 DEF
 *   4 GHI   5 JKL   6 MNO
 *   7 PQRS  8 TUV   9 WXYZ
 *   * del   0 spc   # mode
 * press a key again within 1 s for the next letter; * delete (hold: clear); # ABC / abc / 123; MENU done; EXIT cancel
 *
 * Opened three ways (docs/POPUP.md): from its menu icon or by holding its hotkey (#) on the main screen - then the text is
 * kept in the package's data area as a note - or by an app with dk->popup("Multitap", 0, &req): then req->buf gets the text.
 */
#include "cec_sdk.h"

static const char *const KEYS_UP[10] = { " 0", ".,?!-/@1", "ABC2", "DEF3", "GHI4", "JKL5", "MNO6", "PQRS7", "TUV8", "WXYZ9" };

/* on-screen pad: same order as the radio keypad (3 cols x 4 rows) */
static const char *const PAD_LAB[12] = {
    "1 .,?", "2 abc", "3 def",
    "4 ghi", "5 jkl", "6 mno",
    "7pqrs", "8 tuv", "9wxyz",
    "* del", "0 spc", "# mode"
};

#define BOX_Y   152
#define BOX_H   168
#define MAXLEN  40
#define PAD_X0  6
#define PAD_Y0  (BOX_Y + 54)
#define PAD_CW  74
#define PAD_CH  20
#define PAD_GAP 4
#define PAD_RGAP 2

static cec_popup_req_t *s_r;
static char s_text[MAXLEN + 1];
static int s_len, s_last = -1, s_tap, s_mode;      /* mode 0 ABC, 1 abc, 2 123 */
static uint32_t s_t;
static bool s_cursor;

static char letter(int d, int tap)
{
    const char *k = KEYS_UP[d];
    int n = (int)strlen(k);
    if (s_mode == 2) return k[n - 1];               /* digits / last symbol */
    char c = k[tap % (n - (d >= 2 ? 1 : 0))];       /* letters keys skip their digit while tapping */
    if (s_mode == 1 && c >= 'A' && c <= 'Z') c = (char)(c + 32);
    return c;
}

static void draw_pad(void)
{
    int i;
    for (i = 0; i < 12; i++) {
        int col = i % 3, row = i / 3;
        int x = PAD_X0 + col * (PAD_CW + PAD_GAP);
        int y = PAD_Y0 + row * (PAD_CH + PAD_RGAP);
        uint16_t bg = C_BLACK;
        gfx->fill(y, x, PAD_CW, PAD_CH, bg);
        gfx->text(y + 3, x + 6, PAD_LAB[i], FONT12, bg, C_WHITE);
    }
}

/* work18: no flicker - the box is painted once (begin); afterwards only what changed is drawn, and text is drawn over its
   own background (the glyph cells paint it) with just the rest of the line cleared: nothing is first erased and then painted */
static int s_tx_end = 10;                          /* where the text line's characters ended (the rest is cleared from there) */
static void draw_title(void)
{
    char b[48];
    const char *title = s_r && !s_r->standalone && s_r->buf ? "Text" : "Note";
    dk_sprintf(b, sizeof b, "%s  [%s]   ", title, s_mode == 0 ? "ABC" : s_mode == 1 ? "abc" : "123");
    gfx->text(BOX_Y + 4, 8, b, FONT16, C_DKGRAY, C_YELLOW);
}
static void draw_cursor(void)
{
    gfx->fill(BOX_Y + 46, 6, 228, 3, C_BLACK);
    if (s_cursor) gfx->fill(BOX_Y + 46, s_tx_end + 1, 12, 3, C_YELLOW);
}
static void draw_text(void)
{
    char b[48];
    int from = s_len > 16 ? s_len - 16 : 0;          /* the last 16 characters fit (FONT24 is 13 px wide) */
    int x = s_len ? gfx->text(BOX_Y + 26, 10, s_text + from, FONT24, C_BLACK, C_WHITE) : 10;
    if (x < s_tx_end + 14 || x < 234) gfx->fill(BOX_Y + 26, x, 234 - x, 20, C_BLACK);   /* what the old text had beyond */
    s_tx_end = x;
    draw_cursor();
    dk_sprintf(b, sizeof b, "%d/%d   MENU ok   EXIT cancel   ", s_len, MAXLEN);
    gfx->text(BOX_Y + 152, 8, b, FONT12, C_DKGRAY, C_GRAY);
}
static void draw(void)                             /* the whole box: once, when it opens */
{
    gfx->fill(BOX_Y, 0, 240, BOX_H, C_DKGRAY);
    gfx->hline(BOX_Y, 0, 240, C_YELLOW);
    gfx->fill(BOX_Y + 24, 6, 228, 28, C_BLACK);
    draw_title();
    draw_pad();
    draw_text();
}

static void commit(void) { s_last = -1; s_tap = 0; }

static void begin(cec_popup_req_t *r)
{
    s_r = r; s_len = 0; s_mode = 0; commit();
    if (r->buf && r->max) {                          /* an app's buffer: start with its text */
        const char *in = (const char *)r->buf;
        while (in[s_len] && s_len < MAXLEN && s_len < r->max - 1) { s_text[s_len] = in[s_len]; s_len++; }
    } else {                                         /* standalone: the note kept in the data area */
        dk->data_read(0, s_text, MAXLEN);
        while (s_len < MAXLEN && s_text[s_len] && (uint8_t)s_text[s_len] != 0xFF) s_len++;
    }
    s_text[s_len] = 0;
    dk_log("multitap: open %s '%s'", r->standalone ? "standalone" : "for an app", s_text);
    draw();
}

static int finish(void)
{
    s_text[s_len] = 0;
    if (s_r->buf && s_r->max) {
        char *o = (char *)s_r->buf; int i = 0;
        for (; i < s_len && i < s_r->max - 1; i++) o[i] = s_text[i];
        o[i] = 0;
    } else {
        char buf[MAXLEN + 1]; memset(buf, 0, sizeof buf); memcpy(buf, s_text, (size_t)s_len);
        dk->data_write(0, buf, sizeof buf);          /* once, when the user is done */
    }
    s_r->result = s_len;
    dk_log("multitap: done '%s'", s_text);
    return 1;
}

static int key(uint8_t type, uint8_t k)
{
    if (type == EV_LONG && k == K_STAR) { s_len = 0; s_text[0] = 0; commit(); draw_text(); return 0; }
    if (type != EV_PRESS) return 0;
    if (k == K_EXIT) { dk_log("multitap: cancel"); return -1; }
    if (k == K_MENU) return finish();
    if (k == K_STAR) { if (s_len) s_text[--s_len] = 0; commit(); draw_text(); return 0; }
    if (k == K_HASH) { s_mode = (s_mode + 1) % 3; commit(); draw_title(); return 0; }
    int d = keys->digit(k);
    if (d < 0) return 0;
    uint32_t now = dk->millis();
    if (d == s_last && now - s_t < 1000u && s_mode != 2 && s_len) {   /* same key again: next letter in place */
        s_tap++;
        s_text[s_len - 1] = letter(d, s_tap);
    } else if (s_len < MAXLEN) {
        s_last = d; s_tap = 0;
        s_text[s_len++] = letter(d, 0); s_text[s_len] = 0;
    }
    s_t = now;
    draw_text();
    return 0;
}

static void tick(void)
{
    uint32_t now = dk->millis();
    if (s_last >= 0 && now - s_t >= 1000u) commit();   /* the letter is fixed after 1 s */
    bool c = (now / 500u) & 1u;
    if (c != s_cursor) { s_cursor = c; draw_cursor(); }   /* the blink: only the cursor row */
}

static const cec_popup_cb_t CB = { .begin = begin, .key = key, .tick = tick };

const void *dock_main(int entry) { dk_modules(); return &CB; }
