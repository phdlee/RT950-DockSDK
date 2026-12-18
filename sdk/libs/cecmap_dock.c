/* cecmap_dock.c - the Dock side of cecmap: list the user maps on disk0 (folder "maps" + the Airband page's "airmap.db"). */
#include "cec_sdk.h"
#include "cecmap.h"

static int dock_read(uint16_t id, uint32_t off, void *buf, uint32_t n) { return disk ? disk->read(id, off, buf, n) : 0; }

int cecmap_dock_scan(cecmap_t *out, int max)
{
    int n = 0;
    cecmap_reader(dock_read);
    if (!disk) return 0;
    cec_tmp_info_t fi;
    if (disk->h.ver >= 2) {
        for (int i = 0; n < max && disk->dir_file("maps", i, &fi); i++)
            if (cecmap_open(&out[n], fi.id, fi.name)) n++;
    }
    if (n < max) { uint16_t id = disk->find_name("airmap.db", &fi); if (id && cecmap_open(&out[n], id, "airmap.db")) n++; }
    return cecmap_sort(out, n);
}
