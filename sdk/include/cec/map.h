/* cec/map.h - module MAP: a small world map drawn by the Dock - dots on 5 degree cells (75 N .. 60 S), the day / night shade
   from the UTC clock and the sun, the transmitter countries (EiBi ITU codes -> latitude / longitude) and marks. A decoration
   that places things roughly where they are, not a chart. pitch = pixels per cell (3: 216 x 81 px). */
#ifndef CEC_MAP_H
#define CEC_MAP_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_MAP    CEC_FOURCC('M', 'A', 'P', ' ')
#define CEC_MAP_VER    2u
#define CEC_MAP_COLS   72
#define CEC_MAP_ROWS   27

enum { CEC_MAP_SHADE = 1, CEC_MAP_GRID = 2, CEC_MAP_SUN = 4 };       /* draw() flags */
typedef struct { int16_t lat, lon; uint16_t color; uint8_t shape, pad; } cec_map_mark_t;   /* shape 0 diamond, 1 dot, 2 ring (selected) */

typedef struct {
    cec_mod_hdr_t h;
    /* the map at (y, x): CEC_MAP_COLS x CEC_MAP_ROWS cells of pitch px (into the open canvas too); utc_ms = ms of the day for the
       day / night shade and the sun (CEC_MAP_SHADE / SUN), doy = day of the year (the sun's latitude) */
    void (*draw)(int y, int x, int pitch, int flags, uint32_t utc_ms, int doy);
    void (*marks)(int y, int x, int pitch, const cec_map_mark_t *m, int n);   /* n marks over the map drawn at (y, x) with this dot pitch */
    bool (*xy)(int lat, int lon, int pitch, int *dx, int *dy);        /* offset of a place from the map's top left; false = off the map */
    bool (*itu_pos)(const char *itu, int *lat, int *lon);             /* an EiBi country code -> its middle (degrees) */
    /* --- version 1 ends here --- */
    /* version 2 (work30): the vector world map in the radio's SPI flash - land and lake rings and the country borders (Natural Earth
       1:110m), the airmap.db format ("AIRM", docs/MAP_FORMAT.md). The CEC RT-950 Manager writes it on connecting (with the
       SSB patch). The data as stored - the app draws it (sdk/libs/cecmap walks the items); the dot map above is the first zoom.
       Check map->h.ver >= 2 first. */
    uint32_t (*vec_size)(void);                                       /* its bytes; 0 = not in the radio (or damaged: CRC checked once) */
    int (*vec_read)(uint32_t off, void *buf, uint32_t n);             /* bytes read (buf in the app's RAM; -1 when it is not) */
    /* --- version 2 ends here --- */
} cec_map_mod_t;

#endif
