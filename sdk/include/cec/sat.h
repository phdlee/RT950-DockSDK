/* cec/sat.h - module SAT: satellite tracking (SGP4 on stored TLEs), waypoints, distance / bearing. Writes need CEC_P_CHWRITE. */
#ifndef CEC_SAT_H
#define CEC_SAT_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_SAT  CEC_FOURCC('S', 'A', 'T', ' ')
#define CEC_SAT_VER  5u

enum { CEC_RESV_ONCE = 1, CEC_RESV_INTERVAL = 2 };
/* work31 (v4 only): resv_add(..., flags | CEC_RESV_SCORE(n), ...) - the minimum score. Since v5 (work7) resv_add is refused: use
   resv_pass with a pass the app computed */
#define CEC_RESV_SCORE(n) (((n) & 0xFF) << 8)
typedef struct { uint32_t norad; char name[16]; uint8_t flags, entry, min_score, pad; } cec_resv_t;   /* a pass reservation (v4); min_score (work31): 0..100 */
/* v5 (work7, 2026-12-09): a reservation is ONE pass the app has already computed (AOS / LOS / highest elevation / score are the
   app's numbers): the Dock computes no satellite at all - it only compares the clock with AOS. Interval ("every pass") and the
   minimum score are gone (they made the Dock predict passes all the time). One reservation a satellite (a new one replaces it);
   it is dropped after its alert, on EXIT of the card, or when its LOS is over. */
typedef struct { uint32_t norad; char name[16]; uint32_t aos, los; uint8_t entry, max_el, score, pad; } cec_resv_pass_t;   /* 32 bytes */

typedef struct {
    cec_mod_hdr_t h;
    int  (*get)(int i, cec_sat_t *out);                          /* slots 0..15; 0 ok, -1 empty */
    int  (*put)(int i, const char *name, const char *l1, const char *l2);   /* i < 0: first free; slot or < 0 */
    int  (*del)(int i);                                                 /* delete stored satellite slot i (CEC_P_CHWRITE) */
    int  (*look)(int i, uint32_t utc, const cec_obs_t *obs, cec_look_t *out); /* where stored satellite i is at utc (unix seconds) from obs: azimuth / elevation x10, range m, range rate cm/s; 0 ok */
    int  (*next_pass)(int i, uint32_t from_utc, int window_s, const cec_obs_t *obs, int min_el, cec_pass_t *out); /* the next pass of stored satellite i after from_utc within window_s (0 = a day) above min_el degrees: 0 found, 1 none, -1 error (~0.3 s CPU) */
    int  (*wp_get)(int i, cec_wp_t *out);                        /* slots 0..63 */
    int  (*wp_put)(int i, const cec_wp_t *w);                           /* store waypoint i (i < 0 = first free; CEC_P_CHWRITE); returns the slot */
    int  (*wp_del)(int i);                                              /* delete waypoint i */
    int  (*nav_calc)(const cec_obs_t *from, int32_t lat_e6, int32_t lon_e6, cec_nav_t *out); /* distance (m) and true bearing x10 from an observer to a position */
    /* --- version 1 ends here --- */
    /* the satellite catalogue in disk0: a TLE text file the Manager uploads (Satellites page: recommended amateur / weather / any
       Celestrak group; "sats.tle", type CEC_TMP_TLE, LZ4 compressed). Read in place, any number of satellites up to 160 indexed. */
    int  (*cat_open)(const char *file);                          /* NULL / "" = the default file; returns the satellite count, -1 none */
    int  (*cat_count)(void);                                     /* satellites in the current catalogue (opens the default the first time) */
    int  (*cat_file)(char *out29);                               /* its disk0 file name; returns the count */
    int  (*cat_get)(int i, cec_sat_t *out);                      /* 0 ok */
    int  (*cat_find)(const char *name_or_norad);                 /* index: a part of the name (any case) or the 5 digit NORAD number; -1 */
    int  (*look_set)(const cec_sat_t *s, uint32_t utc, const cec_obs_t *obs, cec_look_t *out);              /* any TLE set */
    int  (*pass_set)(const cec_sat_t *s, uint32_t from_utc, int window_s, const cec_obs_t *obs, int min_el, cec_pass_t *out); /* the next pass of any TLE set (e.g. from cat_get): same codes as next_pass */
    /* --- version 2 ends here --- */
    /* version 3: radio channels of the satellites (disk0 "satinfo.db" the Manager uploads with sats.tle, from SatNOGS):
       uplink / downlink / mode / beacons, and Doppler. norad: the catalogue number (TLE line 1 columns 3-7). */
    int  (*info_count)(uint32_t norad);                          /* channels of this satellite, 0 = none (or no satinfo.db) */
    int  (*info_get)(uint32_t norad, int i, cec_satinfo_t *out); /* 0 ok, -1 none */
    uint32_t (*doppler)(uint32_t f10, int32_t rate_cms, int uplink);   /* the frequency to tune: downlink f*(1 - v/c), uplink f*(1 + v/c); rate_cms from look_set (positive = moving away) */
    uint32_t (*norad_of)(const cec_sat_t *s);                    /* the catalogue number of a TLE set */
    /* --- version 3 ends here --- */
    /* --- version 3 ends here --- */
    /* version 4 (Dock 2026-11-30+, work12): the ground point for a map, and pass reservations. A reservation calls the app back:
       from AOS - the Alerts "Before AOS" time a card with a 10 s countdown shows on any screen (not in StandAlone, not in TX);
       MENU or the end of the countdown starts the app's `entry` with the NORAD number as its launch argument (dk->launch_arg),
       EXIT cancels (and deletes the reservation). Once = gone after its alert. (v4 interval / resv_add: refused since v5) */
    int  (*sub_set)(const cec_sat_t *s, uint32_t utc, int32_t *lat_e6, int32_t *lon_e6, int32_t *alt_m);   /* 0 ok */
    int  (*resv_add)(uint32_t norad, const char *name, int flags, int entry);   /* v4; since v5 always -3 (use resv_pass) */
    int  (*resv_del)(uint32_t norad);                            /* 0 ok, -1 none */
    int  (*resv_get)(int i, cec_resv_t *out);                    /* slots 0..7: 0 ok, -1 free */
    int  (*resv_find)(uint32_t norad);                           /* its slot, -1 none */
    /* --- version 4 ends here --- */
    /* version 5 (work7): resv_add answers -3 (the Dock no longer predicts passes); resv_get still reads a reservation (flags ONCE,
       min_score = its score). */
    int  (*resv_pass)(const cec_resv_pass_t *p);                 /* reserve this pass for the calling app: slot, -1 bad (no AOS / over), -2 full (8) */
    int  (*resv_pass_get)(int i, cec_resv_pass_t *out);          /* slots 0..7: 0 ok, -1 free */
    /* --- version 5 ends here --- */
} cec_sat_mod_t;

#endif
