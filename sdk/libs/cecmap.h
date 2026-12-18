/*
 * cecmap.h - user maps for CEC apps: the vector maps the CEC RT-950 Manager writes to disk0 (page Maps: folder "maps/",
 * and the Airband page's "airmap.db"). Zoom policy of the Dock (SDK_GUIDE, module wmap): the dot map first, the Dock's vector
 * world map up to x32, past that only where the user put a map of his own - this library finds it and reads it.
 *
 * Format: airmap.db "AIRM" (docs/MAP_FORMAT.md). Version 2 adds, compatible with version 1 readers:
 *   items   kind 0 land ring, 1 lake ring, 2 line; a line's flags byte is its class CECMAP_C_* (version 1: always 0 = border)
 *   header  48: u32 offset of the place names (0 = none), 52: u16 places, 54: u16 layers (bit k = CECMAP_L_*)
 *   places  { i32 lat, i32 lon (1e-4 degree), u8 rank (0 = most important), u8 len, char name[len] (ASCII) } sorted by rank
 *
 * Pure C99, no heap, no RAM of its own: you give the reader (cecmap_reader) and the tables. On the Dock add cecmap_dock.c too
 * and include "cec_sdk.h" before this header: cecmap_dock_scan() lists disk0 and sets the reader.
 *
 *   static cecmap_t maps[8];
 *   int n = cecmap_dock_scan(maps, 8);                                // the user's maps on disk0, largest first
 *   int k = cecmap_best(maps, n, lat_e4, lon_e4, 0);                  // the finest one at a point (or -1)
 *   cecmap_it_t it; cecmap_item_t m; uint32_t pts;
 *   for (cecmap_items(&it, &maps[k]); cecmap_next(&it, &m, &pts); )  // every item; points: m.lat / m.lon then (npts - 1) deltas
 *       ... cecmap_deltas(&maps[k], pts, buf, 64) ...
 */
#ifndef CECMAP_H
#define CECMAP_H
#include <stdint.h>
#include <stdbool.h>

enum { CECMAP_K_LAND = 0, CECMAP_K_LAKE = 1, CECMAP_K_LINE = 2 };
enum { CECMAP_C_BORDER = 0, CECMAP_C_RIVER, CECMAP_C_RAIL, CECMAP_C_MOTORWAY, CECMAP_C_MAIN, CECMAP_C_SECONDARY, CECMAP_C_MINOR, CECMAP_C_N };
enum { CECMAP_L_LAND = 0, CECMAP_L_LAKES, CECMAP_L_BORDERS, CECMAP_L_RIVERS, CECMAP_L_RAIL, CECMAP_L_MOTORWAY, CECMAP_L_MAIN,
       CECMAP_L_SECONDARY, CECMAP_L_MINOR, CECMAP_L_PLACES };

/* the reader of a file: n bytes at off of file id into buf, returns the bytes read (the Dock: disk->read) */
typedef int (*cecmap_read_t)(uint16_t id, uint32_t off, void *buf, uint32_t n);

typedef struct {
    uint16_t id;                       /* the file */
    uint16_t ver;                      /* 1 or 2 */
    int32_t  lat0, lon0, lat1, lon1;   /* the area, 1e-4 degree */
    uint16_t nitems, layers;           /* layers: bit CECMAP_L_* (version 1: 0) */
    uint32_t off_places;               /* 0 = no place names */
    uint16_t nplaces;
    char     detail[8];                /* "10m", "50m+osm" ... */
    char     name[22];                 /* "seoul" (maps/seoul.db), "airmap" */
} cecmap_t;

/* an item header as stored (20 bytes): box in 1/100 degree, the first point in 1e-4 degree */
typedef struct { uint8_t kind, cls; uint16_t npts; int16_t lat0, lon0, lat1, lon1; int32_t lat, lon; } cecmap_item_t;
typedef struct { const cecmap_t *m; uint32_t off; uint16_t left; } cecmap_it_t;
typedef struct { int32_t lat, lon; uint8_t rank; char name[32]; } cecmap_place_t;
typedef struct { const cecmap_t *m; uint32_t off; uint16_t left; } cecmap_pit_t;

void cecmap_reader(cecmap_read_t rd);                          /* set once (cecmap_dock_scan does it) */
bool cecmap_open(cecmap_t *m, uint16_t id, const char *name);  /* read a map's header; false = not a map */
int  cecmap_sort(cecmap_t *m, int n);                          /* largest area first (draw them in this order: the finest ends on top) */
uint64_t cecmap_area(const cecmap_t *m);                       /* (1e-4 degree)^2 */
bool cecmap_contains(const cecmap_t *m, int32_t lat, int32_t lon);
bool cecmap_meets(const cecmap_t *m, int32_t lat0, int32_t lon0, int32_t lat1, int32_t lon1);   /* the area meets this box */
int  cecmap_best(const cecmap_t *m, int n, int32_t lat, int32_t lon, int32_t margin);           /* the smallest map holding the point (margin inside), -1 none */

void cecmap_items(cecmap_it_t *it, const cecmap_t *m);
bool cecmap_next(cecmap_it_t *it, cecmap_item_t *item, uint32_t *pts_off);   /* false at the end; pts_off: where the deltas start */
int  cecmap_deltas(const cecmap_t *m, uint32_t pts_off, int16_t *d, int k);   /* k deltas {dlat, dlon} into d[2k]; returns k read */

void cecmap_places(cecmap_pit_t *it, const cecmap_t *m);
bool cecmap_next_place(cecmap_pit_t *it, cecmap_place_t *p);

#ifdef CEC_SDK_H
/* the Dock: every map on disk0 (folder "maps" and "airmap.db"), sorted largest first; sets the reader. Returns how many. */
int  cecmap_dock_scan(cecmap_t *out, int max);
#endif
#endif
