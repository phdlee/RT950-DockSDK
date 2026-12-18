/* PC test of cecmap: maps made here byte by byte (the Manager's format), read back. Optional: a file from the Manager as argv[1]. */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "../cecmap.h"

static int fails;
#define CHECK(c, ...) do { if (c) printf("  ok   "); else { printf("  FAIL "); fails++; } printf(__VA_ARGS__); printf("\n"); } while (0)

static uint8_t files[4][4096]; static uint32_t sizes[4];
static uint8_t *big; static uint32_t big_n;
static int rd(uint16_t id, uint32_t off, void *buf, uint32_t n)
{
    const uint8_t *f = id == 99 ? big : files[id]; uint32_t sz = id == 99 ? big_n : sizes[id];
    if (off >= sz) return 0;
    if (off + n > sz) n = sz - off;
    memcpy(buf, f + off, n); return (int)n;
}
static void w16(uint8_t *p, int v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void w32(uint8_t *p, int32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }

/* a map of box (lat0, lon0, lat1, lon1) 1e-4 degree: a land square, a motorway line of 3 points, two places (version 2) */
static void make(int id, int ver, int32_t la0, int32_t lo0, int32_t la1, int32_t lo1)
{
    uint8_t *b = files[id]; memset(b, 0, sizeof files[id]);
    memcpy(b, "AIRM", 4); w16(b + 4, ver); w16(b + 6, 2); w32(b + 8, 7);
    w32(b + 12, la0); w32(b + 16, lo0); w32(b + 20, la1); w32(b + 24, lo1); memcpy(b + 28, "10m+osm", 7);
    uint8_t *p = b + 64;
    /* land ring: 4 points */
    p[0] = 0; p[1] = 0; w16(p + 2, 4); w16(p + 4, la0 / 100); w16(p + 6, lo0 / 100); w16(p + 8, la1 / 100); w16(p + 10, lo1 / 100);
    w32(p + 12, la0); w32(p + 16, lo0);
    w16(p + 20, la1 - la0); w16(p + 22, 0); w16(p + 24, 0); w16(p + 26, lo1 - lo0); w16(p + 28, la0 - la1); w16(p + 30, 0);
    p += 32;
    /* a motorway: 3 points */
    p[0] = 2; p[1] = CECMAP_C_MOTORWAY; w16(p + 2, 3); w32(p + 12, la0 + 10); w32(p + 16, lo0 + 10);
    w16(p + 20, 100); w16(p + 22, 200); w16(p + 24, -50); w16(p + 26, 300);
    p += 28;
    uint32_t items_end = (uint32_t)(p - b);
    if (ver >= 2) {
        w32(b + 48, (int32_t)items_end); w16(b + 52, 2); w16(b + 54, 1 << CECMAP_L_LAND | 1 << CECMAP_L_MOTORWAY | 1 << CECMAP_L_PLACES);
        w32(p, la0 + 5); w32(p + 4, lo0 + 5); p[8] = 2; p[9] = 5; memcpy(p + 10, "Seoul", 5); p += 15;
        w32(p, la0 + 7); w32(p + 4, lo0 + 7); p[8] = 9; p[9] = 7; memcpy(p + 10, "Mapo-gu", 7); p += 17;
    }
    sizes[id] = (uint32_t)(p - b);
}

int main(int argc, char **argv)
{
    cecmap_reader(rd);
    make(0, 2, 375300, 1269500, 376000, 1270500);      /* a city */
    make(1, 2, 330000, 1245000, 387000, 1300000);      /* a country */
    make(2, 1, 300000, 1200000, 450000, 1450000);      /* a version 1 map (the Airband page) */
    memcpy(files[3], "NOPE", 4); sizes[3] = 64;

    cecmap_t m[4]; int n = 0;
    CHECK(cecmap_open(&m[n], 0, "maps/seoul.db"), "open v2"); n++;
    CHECK(cecmap_open(&m[n], 1, "maps/korea.db"), "open v2 large"); n++;
    CHECK(cecmap_open(&m[n], 2, "airmap.db"), "open v1"); n++;
    cecmap_t bad; CHECK(!cecmap_open(&bad, 3, "maps/x.db"), "not a map");
    CHECK(!strcmp(m[0].name, "seoul") && !strcmp(m[2].name, "airmap") && !strcmp(m[0].detail, "10m+osm"), "names %s %s, detail %s", m[0].name, m[2].name, m[0].detail);
    CHECK(m[0].ver == 2 && m[0].nplaces == 2 && m[0].layers & (1 << CECMAP_L_MOTORWAY) && m[2].ver == 1 && m[2].nplaces == 0 && m[2].off_places == 0, "header fields");

    cecmap_sort(m, n);
    CHECK(m[0].id == 2 && m[1].id == 1 && m[2].id == 0, "sorted largest first: %d %d %d", m[0].id, m[1].id, m[2].id);
    CHECK(cecmap_best(m, n, 375600, 1270000, 0) == 2, "best at Seoul = the city map");
    CHECK(cecmap_best(m, n, 351000, 1290000, 0) == 1, "best at Busan = the country map");
    CHECK(cecmap_best(m, n, 420000, 1400000, 0) == 0, "best at Hokkaido = the v1 map");
    CHECK(cecmap_best(m, n, 100000, 1000000, 0) == -1, "best at sea far away = none");
    CHECK(cecmap_best(m, n, 375301, 1270000, 100) == 1, "margin: the edge of the city map goes to the country");
    CHECK(cecmap_meets(&m[2], 375000, 1270000, 376000, 1280000) && !cecmap_meets(&m[2], 380000, 1270000, 390000, 1280000), "meets a box");

    /* items */
    cecmap_it_t it; cecmap_item_t im; uint32_t po; int k = 0, land = 0, mw = 0;
    for (cecmap_items(&it, &m[2]); cecmap_next(&it, &im, &po); k++) {
        int16_t d[8]; int got = cecmap_deltas(&m[2], po, d, im.npts - 1);
        int32_t la = im.lat, lo = im.lon;
        for (int j = 0; j < got; j++) { la += d[2 * j]; lo += d[2 * j + 1]; }
        if (im.kind == CECMAP_K_LAND) land = la == 375300 && lo == 1270500;           /* the last point (the ring closes itself) */
        if (im.kind == CECMAP_K_LINE && im.cls == CECMAP_C_MOTORWAY) mw = la == 375300 + 60 && lo == 1269500 + 510;
    }
    CHECK(k == 2 && land && mw, "items: %d, the ring and the motorway walk back to their points", k);
    /* places */
    cecmap_pit_t pi; cecmap_place_t pl; int np = 0; char names[64] = "";
    for (cecmap_places(&pi, &m[2]); cecmap_next_place(&pi, &pl); np++) { strcat(names, pl.name); strcat(names, ","); }
    CHECK(np == 2 && !strcmp(names, "Seoul,Mapo-gu,"), "places: %s", names);
    for (cecmap_places(&pi, &m[0]), np = 0; cecmap_next_place(&pi, &pl); np++) ;
    CHECK(np == 0, "v1: no places");

    /* a map file from the Manager (MapsVerify writes seoul.db): every item and place walks to the end of the file */
    if (argc > 1) {
        FILE *f = fopen(argv[1], "rb");
        if (f) {
            fseek(f, 0, SEEK_END); big_n = (uint32_t)ftell(f); fseek(f, 0, SEEK_SET);
            big = malloc(big_n); if (fread(big, 1, big_n, f) != big_n) big_n = 0; fclose(f);
            cecmap_t fm; CHECK(cecmap_open(&fm, 99, argv[1]), "Manager file %s: %s %s, %u items, %u places", argv[1], fm.name, fm.detail, fm.nitems, fm.nplaces);
            int cls[CECMAP_C_N] = { 0 }, items = 0; uint32_t end = 0;
            for (cecmap_items(&it, &fm); cecmap_next(&it, &im, &po); items++) { if (im.kind == CECMAP_K_LINE && im.cls < CECMAP_C_N) cls[im.cls]++; end = po + (uint32_t)(im.npts - 1) * 4u; }
            CHECK(items > 0 && (fm.off_places ? end == fm.off_places : end == big_n), "Manager file: %d items end at %u (places at %u)", items, end, fm.off_places);
            printf("       lines by class: border %d river %d rail %d motorway %d main %d secondary %d minor %d\n", cls[0], cls[1], cls[2], cls[3], cls[4], cls[5], cls[6]);
            for (cecmap_places(&pi, &fm), np = 0; cecmap_next_place(&pi, &pl); np++) if (np < 5) printf("       place %s (rank %d)\n", pl.name, pl.rank);
            CHECK(np == fm.nplaces && pi.off == big_n, "Manager file: %d places end at the end of the file", np);
            free(big);
        }
    }
    printf(fails ? "%d FAILED\n" : "ALL OK\n", fails);
    return fails ? 1 : 0;
}
