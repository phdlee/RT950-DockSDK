/*
 * ft_qso.h - FT8 / FT4 QSO sequencer (CECRT950ProNew), the WSJT-X standard exchange:
 *
 *   answering a CQ:  DX: CQ DX GRID   -> TX1  DX MY GRID
 *                    DX: MY DX -12    -> TX3  DX MY R-08      (our report = SNR of their signal)
 *                    DX: MY DX RR73   -> TX5  DX MY 73        -> logged
 *   calling CQ:      TX6 CQ MY GRID
 *                    DX: MY DX GRID   -> TX2  DX MY -08
 *                    DX: MY DX R-12   -> TX4  DX MY RR73      -> logged after RR73 (a later 73 or nothing)
 * We transmit in the other slot parity than the station we work. With auto on, every step follows the decodes;
 * otherwise the user picks TX1..TX6 (one transmission each). A message sent ft_retry times without an answer
 * stops the transmitter (CQ: 3 x as many).
 * Portable C (also built on the PC by tools/dighost/qso_host.c).
 */
#ifndef FT_QSO_H
#define FT_QSO_H
#include <stdint.h>
#include <stdbool.h>

enum { Q_IDLE = 0, Q_CQ, Q_CALL, Q_RPT, Q_RRPT, Q_RR73, Q_73, Q_DONE };

typedef struct {
    char text[36];
    int8_t snr;
    uint16_t freq;          /* audio Hz */
    uint32_t slot;          /* slot number (parity = slot & 1) */
} ft_msg_t;

typedef struct {
    uint8_t state;
    bool tx_on;             /* transmitter enabled */
    bool autoseq;
    bool once;              /* manual: send tx_msg in the next own slot, then stop */
    uint8_t parity;         /* our TX slot parity */
    uint8_t tries, max_tries;
    char my[12], grid[5];
    char dx[12], dxgrid[5];
    int8_t rpt_sent, rpt_rcvd;
    uint16_t audio;         /* our TX audio offset Hz */
    uint16_t dx_freq;
    char tx_msg[36];
    uint8_t tx_n;           /* 1..6 = the WSJT-X message number of tx_msg */
    uint32_t last_progress; /* slot of the last state change */
    bool logged;
} ft_qso_t;
extern ft_qso_t g_qso;

void qso_init(const char *my, const char *grid, uint16_t audio, bool autoseq, uint8_t retries);
void qso_set_station(const char *my, const char *grid);
void qso_cq(uint32_t next_slot);                 /* start calling CQ in the parity of next_slot */
bool qso_answer(const ft_msg_t *m);              /* work the sender of m (a CQ or any message with its call) */
void qso_manual(int n, uint32_t next_slot);      /* queue TX n (1..6) once */
void qso_halt(void);
void qso_rx(const ft_msg_t *m);                  /* every decode of a received slot */
/* at the start of slot `slot`: true = transmit msg in this slot */
bool qso_tx_due(uint32_t slot, char *msg);
bool qso_for_me(const char *text);               /* message addressed to my call */
/* a QSO finished: returns true once (then fills the log record fields) */
bool qso_take_log(char *dx, char *dxgrid, int8_t *sent, int8_t *rcvd);
const char *qso_state_name(void);

#endif
