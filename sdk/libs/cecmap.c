/* cecmap.c - user maps on disk0 (see cecmap.h). Pure C99, no heap. */
#include "cecmap.h"

static cecmap_read_t s_rd;
void cecmap_reader(cecmap_read_t rd) { s_rd = rd; }

static bool rd(uint16_t id, uint32_t off, void *b, uint32_t n)
{
    uint8_t *o = (uint8_t *)b;
    int r = s_rd ? s_rd(id, off, b, n) : 0;
    if (r < (int)n) { for (uint32_t i = r > 0 ? (uint32_t)r : 0u; i < n; i++) o[i] = 0; return false; }
    return true;
}
static uint16_t u16(const uint8_t *p) { return (uint16_t)(p[0] | p[1] << 8); }
static uint32_t u32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

bool cecmap_open(cecmap_t *m, uint16_t id, const char *name)
{
    uint8_t h[64];
    if (!rd(id, 0, h, 64) || h[0] != 'A' || h[1] != 'I' || h[2] != 'R' || h[3] != 'M') return false;
    m->id = id; m->ver = u16(h + 4); m->nitems = u16(h + 6);
    m->lat0 = (int32_t)u32(h + 12); m->lon0 = (int32_t)u32(h + 16); m->lat1 = (int32_t)u32(h + 20); m->lon1 = (int32_t)u32(h + 24);
    for (int i = 0; i < 7; i++) m->detail[i] = (char)h[28 + i];
    m->detail[7] = 0;
    m->off_places = m->ver >= 2 ? u32(h + 48) : 0; m->nplaces = m->ver >= 2 ? u16(h + 52) : 0; m->layers = m->ver >= 2 ? u16(h + 54) : 0;
    /* the name: "maps/seoul.db" -> "seoul" */
    const char *s = name ? name : "";
    for (const char *q = s; *q; q++) if (*q == '/') s = q + 1;
    int k = 0;
    while (s[k] && s[k] != '.' && k < (int)sizeof m->name - 1) { m->name[k] = s[k]; k++; }
    m->name[k] = 0;
    return m->lat1 > m->lat0 && m->lon1 > m->lon0;
}

uint64_t cecmap_area(const cecmap_t *m) { return (uint64_t)(uint32_t)(m->lat1 - m->lat0) * (uint64_t)(uint32_t)(m->lon1 - m->lon0); }

int cecmap_sort(cecmap_t *m, int n)
{
    for (int i = 1; i < n; i++) { cecmap_t t = m[i]; int j = i; while (j > 0 && cecmap_area(&m[j - 1]) < cecmap_area(&t)) { m[j] = m[j - 1]; j--; } m[j] = t; }
    return n;
}
bool cecmap_contains(const cecmap_t *m, int32_t lat, int32_t lon) { return lat >= m->lat0 && lat <= m->lat1 && lon >= m->lon0 && lon <= m->lon1; }
bool cecmap_meets(const cecmap_t *m, int32_t lat0, int32_t lon0, int32_t lat1, int32_t lon1)
{
    return !(lat1 < m->lat0 || lat0 > m->lat1 || lon1 < m->lon0 || lon0 > m->lon1);
}
int cecmap_best(const cecmap_t *m, int n, int32_t lat, int32_t lon, int32_t margin)
{
    int best = -1;
    for (int i = 0; i < n; i++) {
        if (lat < m[i].lat0 + margin || lat > m[i].lat1 - margin || lon < m[i].lon0 + margin || lon > m[i].lon1 - margin) continue;
        if (best < 0 || cecmap_area(&m[i]) < cecmap_area(&m[best])) best = i;
    }
    return best;
}

void cecmap_items(cecmap_it_t *it, const cecmap_t *m) { it->m = m; it->off = 64; it->left = m->nitems; }
bool cecmap_next(cecmap_it_t *it, cecmap_item_t *item, uint32_t *pts_off)
{
    while (it->left) {
        it->left--;
        if (!rd(it->m->id, it->off, item, sizeof *item)) { it->left = 0; return false; }
        uint32_t body = it->off + (uint32_t)sizeof *item;
        it->off = body + (uint32_t)(item->npts ? item->npts - 1u : 0u) * 4u;
        if (item->npts < 2) continue;
        *pts_off = body;
        return true;
    }
    return false;
}
int cecmap_deltas(const cecmap_t *m, uint32_t pts_off, int16_t *d, int k) { return rd(m->id, pts_off, d, (uint32_t)k * 4u) ? k : 0; }

void cecmap_places(cecmap_pit_t *it, const cecmap_t *m) { it->m = m; it->off = m->off_places; it->left = m->off_places ? m->nplaces : 0; }
bool cecmap_next_place(cecmap_pit_t *it, cecmap_place_t *p)
{
    if (!it->left) return false;
    uint8_t h[10];
    if (!rd(it->m->id, it->off, h, 10)) { it->left = 0; return false; }
    p->lat = (int32_t)u32(h); p->lon = (int32_t)u32(h + 4); p->rank = h[8];
    uint8_t len = h[9] > 31 ? 31 : h[9];
    rd(it->m->id, it->off + 10, p->name, len); p->name[len] = 0;
    it->off += 10u + h[9]; it->left--;
    return true;
}
