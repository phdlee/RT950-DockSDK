/* cec/gps.h - module GPS: position, time, satellites, NMEA, own station data. */
#ifndef CEC_GPS_H
#define CEC_GPS_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_GPS  CEC_FOURCC('G', 'P', 'S', ' ')
#define CEC_GPS_VER  2u

typedef struct {
    cec_mod_hdr_t h;
    bool (*get)(cec_gps_t *out);                       /* false = no data yet */
    bool (*info)(cec_gps_info_t *out);                                  /* fix quality: 2D / 3D, satellites used / in view, DOP x100; false = GPS off */
    int  (*sats)(cec_gps_sat_t *buf, int max);                          /* satellites in view (PRN, elevation, azimuth, SNR, used); returns the count */
    void (*nmea)(void (*cb)(const char *line));       /* every sentence to cb (main loop); NULL = off; cleared at app end */
    bool (*utc)(cec_utc_t *out);                       /* GPS time + millis since the sentence */
    bool (*is_on)(void);                                                /* the GPS module is powered */
    void (*power)(bool on);                            /* CEC_P_GPS apps get it on automatically */
    const char *(*my_call)(void);                      /* own call sign, "" = none */
    bool (*my_grid)(char out[5]);                                       /* own 4 character Maidenhead locator; false = unknown */
    int  (*here)(cec_obs_t *out);                      /* 0 ok, -1 no position (since Dock 1.2: the radio's position, see where) */
    /* --- version 1 ends here --- */
    /* version 2 (work4, Dock 1.2): the radio keeps its own clock and position - not only the GPS. The clock is set by any source
       (GPS, the Manager, a Bluetooth CAT client, an app, the Sleep Mode) and runs until power off; utc() / get() time fields are this
       clock. The position: live GPS fix > last GPS fix (SPI) > the Manager's position > the APRS fixed position. */
    bool (*clock)(cec_clock_t *out);                                    /* false = no time known since power on */
    bool (*clock_set)(uint32_t unix_s, uint16_t ms, uint8_t src);      /* an app that knows the time (a decoded time signal: CEC_CLK_RF, else CEC_CLK_APP) */
    bool (*where)(cec_where_t *out);                                    /* false = no position at all */
    int  (*where_set)(int32_t lat_e6, int32_t lon_e6, int16_t alt_m, bool save);   /* an app's position (CEC_WH_APP); save = also to SPI. 0 ok, -1 bad */
    /* --- version 2 ends here --- */
} cec_gps_mod_t;

#endif
