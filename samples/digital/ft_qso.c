/* ft_qso.c - FT8 / FT4 QSO sequencer, see ft_qso.h */
#include "ft_qso.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

ft_qso_t g_qso;
static bool s_log_ready;

/* ---------------- message parsing ---------------- */
static int split(const char *t, char w[4][14])
{
    int n = 0;
    while (*t && n < 4) {
        while (*t == ' ') t++;
        if (!*t) break;
        int k = 0;
        while (*t && *t != ' ') { if (k < 13) w[n][k++] = *t; t++; }
        w[n][k] = 0;
        n++;
    }
    return n;
}

static bool is_grid(const char *s)
{
    return strlen(s) == 4 && s[0] >= 'A' && s[0] <= 'R' && s[1] >= 'A' && s[1] <= 'R' && s[2] >= '0' && s[2] <= '9' &&
           s[3] >= '0' && s[3] <= '9' && strcmp(s, "RR73") != 0;
}
static bool is_rpt(const char *s, int *v)        /* -12 / +05 */
{
    if ((s[0] != '-' && s[0] != '+') || s[1] < '0' || s[1] > '9') return false;
    *v = atoi(s);
    return true;
}
static bool is_rrpt(const char *s, int *v) { return s[0] == 'R' && is_rpt(s + 1, v); }

static bool callcmp(const char *a, const char *b)  /* also matches <CALL> hashed forms */
{
    if (*a == '<') a++;
    size_t n = strlen(b);
    return !strncmp(a, b, n) && (a[n] == 0 || a[n] == '>');
}

bool qso_for_me(const char *text)
{
    char w[4][14];
    return g_qso.my[0] && split(text, w) >= 2 && callcmp(w[0], g_qso.my);
}

/* ---------------- TX messages ---------------- */
static void fmt_rpt(char *o, int v) { sprintf(o, "%c%02d", v < 0 ? '-' : '+', v < 0 ? -v : v); }

static void make_tx(int n)
{
    char r[8];
    g_qso.tx_n = (uint8_t)n;
    switch (n) {
    case 1: snprintf(g_qso.tx_msg, sizeof g_qso.tx_msg, g_qso.grid[0] ? "%s %s %s" : "%s %s", g_qso.dx, g_qso.my, g_qso.grid); break;
    case 2: fmt_rpt(r, g_qso.rpt_sent); snprintf(g_qso.tx_msg, sizeof g_qso.tx_msg, "%s %s %s", g_qso.dx, g_qso.my, r); break;
    case 3: fmt_rpt(r, g_qso.rpt_sent); snprintf(g_qso.tx_msg, sizeof g_qso.tx_msg, "%s %s R%s", g_qso.dx, g_qso.my, r); break;
    case 4: snprintf(g_qso.tx_msg, sizeof g_qso.tx_msg, "%s %s RR73", g_qso.dx, g_qso.my); break;
    case 5: snprintf(g_qso.tx_msg, sizeof g_qso.tx_msg, "%s %s 73", g_qso.dx, g_qso.my); break;
    default: snprintf(g_qso.tx_msg, sizeof g_qso.tx_msg, g_qso.grid[0] ? "CQ %s %s" : "CQ %s", g_qso.my, g_qso.grid); g_qso.tx_n = 6; break;
    }
    g_qso.tries = 0;
}

static void go(uint8_t st, int n, uint32_t slot)
{
    g_qso.state = st;
    make_tx(n);
    g_qso.last_progress = slot;
}

/* ---------------- API ---------------- */
void qso_set_station(const char *my, const char *grid)
{
    snprintf(g_qso.my, sizeof g_qso.my, "%.11s", my);
    snprintf(g_qso.grid, sizeof g_qso.grid, "%.4s", grid);
}

void qso_init(const char *my, const char *grid, uint16_t audio, bool autoseq, uint8_t retries)
{
    memset(&g_qso, 0, sizeof g_qso);
    qso_set_station(my, grid);
    g_qso.audio = audio;
    g_qso.autoseq = autoseq;
    g_qso.max_tries = retries ? retries : 4;
    s_log_ready = false;
}

void qso_halt(void) { g_qso.tx_on = false; g_qso.once = false; if (g_qso.state == Q_CQ) g_qso.state = Q_IDLE; }

void qso_cq(uint32_t next_slot)
{
    g_qso.dx[0] = 0; g_qso.dxgrid[0] = 0; g_qso.logged = false;
    g_qso.parity = (uint8_t)(next_slot & 1u);
    go(Q_CQ, 6, next_slot);
    g_qso.tx_on = true; g_qso.once = false;
}

bool qso_answer(const ft_msg_t *m)
{
    char w[4][14];
    int n = split(m->text, w);
    if (n < 2 || !g_qso.my[0]) return false;
    const char *call; const char *grid = "";
    if (!strcmp(w[0], "CQ")) {                         /* CQ CALL [GRID] / CQ MOD CALL [GRID] */
        int i = n == 4 ? 2 : n == 3 && !is_grid(w[2]) ? 2 : 1;
        call = w[i]; if (i + 1 < n) grid = w[i + 1];
    } else {
        call = w[1];                                   /* TO FROM ...: work FROM */
        if (n >= 3) grid = w[2];
    }
    if (*call == '<' || !strcmp(call, g_qso.my)) return false;
    snprintf(g_qso.dx, sizeof g_qso.dx, "%.11s", call);
    g_qso.dxgrid[0] = 0;
    if (is_grid(grid)) memcpy(g_qso.dxgrid, grid, 5);
    g_qso.rpt_sent = m->snr; g_qso.rpt_rcvd = 0;
    g_qso.dx_freq = m->freq;
    g_qso.parity = (uint8_t)((m->slot + 1u) & 1u);
    g_qso.logged = false;
    int v;
    /* answering a station that already called us continues at the right step */
    if (!strcmp(w[0], g_qso.my) && n >= 3) {
        if (is_grid(w[2])) { go(Q_RPT, 2, m->slot); }
        else if (is_rrpt(w[2], &v)) { g_qso.rpt_rcvd = (int8_t)v; go(Q_RR73, 4, m->slot); }
        else if (is_rpt(w[2], &v)) { g_qso.rpt_rcvd = (int8_t)v; go(Q_RRPT, 3, m->slot); }
        else go(Q_CALL, 1, m->slot);
    } else go(Q_CALL, 1, m->slot);
    g_qso.tx_on = true; g_qso.once = false;
    return true;
}

void qso_manual(int n, uint32_t next_slot)
{
    if (n < 1 || n > 6) return;
    if (n != 6 && !g_qso.dx[0]) return;
    if (n == 6 && g_qso.state == Q_IDLE) g_qso.parity = (uint8_t)(next_slot & 1u);
    make_tx(n);
    g_qso.tx_on = true; g_qso.once = !g_qso.autoseq;
}

static void finish(void)
{
    if (!g_qso.logged) { g_qso.logged = true; s_log_ready = true; }
}

void qso_rx(const ft_msg_t *m)
{
    if (!g_qso.autoseq || !g_qso.my[0]) return;
    char w[4][14];
    int n = split(m->text, w), v;
    if (n < 3 || !callcmp(w[0], g_qso.my)) return;              /* only messages to me */
    bool from_dx = g_qso.dx[0] && callcmp(w[1], g_qso.dx);
    switch (g_qso.state) {
    case Q_CQ:                                                    /* first caller wins */
        if (*w[1] == '<') return;
        snprintf(g_qso.dx, sizeof g_qso.dx, "%.11s", w[1]);
        g_qso.dxgrid[0] = 0; if (is_grid(w[2])) memcpy(g_qso.dxgrid, w[2], 5);
        g_qso.rpt_sent = m->snr; g_qso.dx_freq = m->freq; g_qso.logged = false;
        if (is_rrpt(w[2], &v)) { g_qso.rpt_rcvd = (int8_t)v; go(Q_RR73, 4, m->slot); }
        else if (is_rpt(w[2], &v)) { g_qso.rpt_rcvd = (int8_t)v; go(Q_RRPT, 3, m->slot); }
        else go(Q_RPT, 2, m->slot);
        break;
    case Q_CALL: case Q_RRPT:
        if (!from_dx) return;
        if (is_rpt(w[2], &v)) { g_qso.rpt_rcvd = (int8_t)v; g_qso.rpt_sent = m->snr; go(Q_RRPT, 3, m->slot); }
        else if (is_rrpt(w[2], &v)) { g_qso.rpt_rcvd = (int8_t)v; go(Q_RR73, 4, m->slot); }
        else if (!strcmp(w[2], "RR73") || !strcmp(w[2], "RRR") || !strcmp(w[2], "73")) { go(Q_73, 5, m->slot); finish(); }
        break;
    case Q_RPT:
        if (!from_dx) return;
        if (is_rrpt(w[2], &v)) { g_qso.rpt_rcvd = (int8_t)v; go(Q_RR73, 4, m->slot); }
        else if (!strcmp(w[2], "RR73") || !strcmp(w[2], "RRR")) { go(Q_73, 5, m->slot); finish(); }
        break;
    case Q_RR73:
        if (!from_dx) return;
        if (!strcmp(w[2], "73") || !strcmp(w[2], "RR73")) { finish(); g_qso.state = Q_DONE; g_qso.tx_on = false; }
        else if (is_rrpt(w[2], &v)) { g_qso.tries = 0; }       /* they did not get our RR73: send it again */
        break;
    default: break;
    }
}

bool qso_tx_due(uint32_t slot, char *msg)
{
    if (!g_qso.tx_on || !g_qso.tx_msg[0]) return false;
    if ((slot & 1u) != g_qso.parity) return false;
    uint8_t limit = g_qso.state == Q_CQ ? (uint8_t)(g_qso.max_tries * 3u) : g_qso.max_tries;
    if (g_qso.autoseq && !g_qso.once) {
        if (g_qso.state == Q_73 && g_qso.tries >= 1) { g_qso.state = Q_DONE; g_qso.tx_on = false; return false; }
        if (g_qso.state == Q_RR73 && g_qso.tries >= 2) { finish(); g_qso.state = Q_DONE; g_qso.tx_on = false; return false; }
        if (g_qso.tries >= limit) { g_qso.tx_on = false; if (g_qso.state == Q_CQ) g_qso.state = Q_IDLE; return false; }
    }
    g_qso.tries++;
    strcpy(msg, g_qso.tx_msg);
    if (g_qso.once) { g_qso.once = false; g_qso.tx_on = false; }
    if (g_qso.state == Q_RR73 && g_qso.tries == 1) finish();   /* WSJT-X logs when RR73 goes out */
    return true;
}

bool qso_take_log(char *dx, char *dxgrid, int8_t *sent, int8_t *rcvd)
{
    if (!s_log_ready) return false;
    s_log_ready = false;
    strcpy(dx, g_qso.dx); strcpy(dxgrid, g_qso.dxgrid);
    *sent = g_qso.rpt_sent; *rcvd = g_qso.rpt_rcvd;
    return true;
}

const char *qso_state_name(void)
{
    static const char *const N[] = {"IDLE", "CQ", "CALL", "RPT", "R+RPT", "RR73", "73", "DONE"};
    return N[g_qso.state < 8 ? g_qso.state : 0];
}
