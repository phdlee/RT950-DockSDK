/* cec/aprs.h - module APRS: the Dock's APRS engine (AFSK 1200, beacons, stations heard, messages). Reading is free;
   send / beacon need CEC_P_TX (the Dock transmits with the user's APRS settings); changing a setting needs CEC_P_RADIO. */
#ifndef CEC_APRS_H
#define CEC_APRS_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_APRS  CEC_FOURCC('A', 'P', 'R', 'S')
#define CEC_APRS_VER  3u

typedef struct {
    cec_mod_hdr_t h;
    int  (*state)(void);                               /* CEC_APRS_* bits */
    int  (*info)(cec_aprsinfo_t *out);                                  /* beacon state: on, timing, next beacon in s, heard / unread counts; 0 ok */
    int  (*heard_count)(void);                                          /* stations in the heard list */
    bool (*heard)(int i, cec_aprs_st_t *out);                           /* station i (heard_count() - 1 = the station added last, 0 = the first; a known station keeps its place): call, position, symbol, course, speed, comment */
    int  (*msg_count)(void);                                            /* messages received */
    bool (*msg)(int i, cec_aprs_msg_t *out);                            /* message i: from, text */
    int  (*send)(const char *to, const char *text);    /* 0 queued, -1 bad, -2 APRS off, -3 busy, -4 permission */
    int  (*beacon_now)(void);                                           /* send a position beacon now: same codes as send */
    /* --- version 1 ends here --- */
    /* version 2 (Dock 2026-12-03, work19): the radio's APRS settings (Menu > APRS), stored at once. get: the value or -1;
       set / set_text: 0 ok, -1 bad, -2 not now (ON while the cross-band repeater is on; text too long), -4 permission */
    int  (*get)(int id);                                                /* CEC_AS_* */
    int  (*set)(int id, int v);                                         /* CEC_AS_*: 0 ok, -1 bad, -2 not now, -4 no permission */
    int  (*text)(int id, char *out, int n);                             /* CEC_AT_*: returns the length */
    int  (*set_text)(int id, const char *s);                            /* CALL: A-Z 0-9, 1..6; COMMENT: printable, <= 40 */
    void (*clear)(int what);                                            /* 1 the heard list, 2 the messages, 3 both */
    /* --- version 2 ends here --- */
    /* version 3 (Dock 2026-12-03 b): the last message sent (send): 0 none / sent without asking an ack (Message ack off),
       1 waiting for the ack (the Dock retries twice, 60 s apart), 2 acked, 3 rejected or no ack after the last retry.
       Since version 3 the Dock also sends acks, retries and timed beacons while the APRS app (the package that claims the
       screen "aprs") is open, not only on the main screen; a full inbox (8) drops its oldest message */
    int  (*out_state)(void);
    /* --- version 3 ends here --- */
} cec_aprs_t;

/* settings (aprs->get / set): the value range in brackets */
enum { CEC_AS_ON = 0,        /* APRS on [0..1] */
       CEC_AS_SLOT,          /* the slot APRS uses: 0 A, 1 B, 2 C (its frequency is the APRS frequency) */
       CEC_AS_SSID,          /* [0..15] */
       CEC_AS_PATH,          /* 0 none, 1 WIDE1-1, 2 WIDE1-1,WIDE2-1, 3 PATH1, 4 PATH1,PATH2 (user path, Menu) */
       CEC_AS_SYMBOL,        /* 0 person, 1 bicycle, 2 car, 3 vehicle, 4 the custom icon (Menu) */
       CEC_AS_TIMING,        /* 0 manual beacons, 1 timed */
       CEC_AS_INTERVAL,      /* 0 30 s, 1 1 min, 2 2, 3 3, 4 5, 5 10, 6 15, 7 20, 8 30, 9 60 min */
       CEC_AS_TXDELAY,       /* 0 100, 1 150, 2 200, 3 250, 4 300, 5 400, 6 500, 7 750, 8 1000 ms */
       CEC_AS_GPSPOS,        /* the beacon position: 0 the fixed one (Menu), 1 GPS */
       CEC_AS_MSGACK,        /* ask messages to be acknowledged (retries) [0..1] */
       CEC_AS_POPUP,         /* the RX popup [0..1] */
       CEC_AS_MUTE,          /* APRS mute [0..1] */
       CEC_AS_N };
enum { CEC_AT_CALL = 0, CEC_AT_COMMENT = 1 };

#endif
