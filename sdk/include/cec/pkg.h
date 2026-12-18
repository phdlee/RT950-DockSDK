/* cec/pkg.h - module PKG (Dock 1.8, work41): the package pool for an app manager - list the installed packages and the pool's
   free space, remove a package or empty its data area, install a package from a disk0 file, copy a package or its data area out
   to a disk0 file (to share it), and move packages one at a time to join the free space (defragment).

   The Dock keeps no RAM for this module: every call works on the caller's stack (< 1 KB) and the SPI flash. Calls that change
   the pool need CEC_P_PKG ("pkg" in package.json perms; the install screen shows it). The running app (the caller itself) and
   an active skin / resident / keyboard are never removed, moved, replaced or emptied (switch it off first).

   Power-safe order (install / move): the new copy is written with an erased magic word, read back and compared, and only then
   gets its "CPK1" magic; a move clears the old copy's magic after that. A power cut leaves either the old copy, or both (the
   same package twice: fix() removes the second), never none; a copy without its magic reads as free space.

   Indexes (0 .. count() - 1) are those of the Dock's directory; they change after remove / install / move / fix - list again.
   Get the table with DK_MOD(cec_pkg_t, CEC_MOD_PKG, 1) (dk_modules() does not fill it). */
#ifndef CEC_PKG_H
#define CEC_PKG_H
#include "../cec_dock.h"

#define CEC_MOD_PKG  CEC_FOURCC('P', 'K', 'G', '0')
#define CEC_PKG_VER  1u

/* results (< 0) */
enum { CEC_PKG_OK = 0,
       CEC_PKG_E_PERM = -1,      /* the caller has no CEC_P_PKG */
       CEC_PKG_E_ARG = -2,       /* no such package / bad address or name */
       CEC_PKG_E_BUSY = -3,      /* the running app, or an active skin / resident / keyboard */
       CEC_PKG_E_ROOM = -4,      /* no free run in the pool holds it (stat: largest) */
       CEC_PKG_E_FILE = -5,      /* no such disk0 file / it is shorter than its header says */
       CEC_PKG_E_BAD = -6,       /* not a package: magic, header version, size or CRC wrong */
       CEC_PKG_E_VERIFY = -7,    /* the copy did not read back right (left as free space) */
       CEC_PKG_E_BATT = -8,      /* move: the battery is below 30 % and not charging */
       CEC_PKG_E_DISK = -9,      /* disk0 full, or a file is being written */
       CEC_PKG_E_EXISTS = -10,   /* install: a package of this name is installed (CEC_PKG_I_REPLACE) */
       CEC_PKG_E_ROLE = -11,     /* install: another package has its role (main screen / radio / recorder) */
       CEC_PKG_E_DOCK = -12 };   /* install: it needs a newer Dock (header dock_api) */

/* install flags */
enum { CEC_PKG_I_REPLACE = 1,    /* a package of the same name is replaced (after the new one reads back right) */
       CEC_PKG_I_KEEP = 2 };     /* with REPLACE: the old one's settings sector and data area move over (like a Manager update) */

/* cec_pkg_info_t.flags */
enum { CEC_PKGF_RUNNING = 1,     /* the running app (the caller) */
       CEC_PKGF_ACTIVE = 2,      /* the active skin / resident / keyboard */
       CEC_PKGF_CRC_BAD = 4 };   /* info(): only when asked with verify = true */

typedef struct {
    uint32_t total;              /* pool bytes in the usable regions */
    uint32_t free;               /* free bytes */
    uint32_t largest;            /* the largest free run = the biggest package span that installs now */
    uint16_t count, max;         /* directory entries (live + damaged), the Dock's limit */
    uint8_t  regions, runs;      /* usable regions, free runs */
    uint8_t  damaged, dups;      /* damaged entries, live packages whose name is there twice (fix()) */
} cec_pkg_stat_t;

typedef struct {
    char     name[17], version[9], author[17];
    uint8_t  state;              /* 1 live, 2 damaged (no header: only remove works) */
    uint8_t  kind;               /* CPK_KIND_* (0xFF damaged) */
    uint8_t  flags;              /* CEC_PKGF_* */
    uint8_t  region;
    uint32_t addr;               /* SPI address */
    uint32_t span;               /* pool bytes it takes: package + settings sector + data area (4 KB units) */
    uint32_t pkg_size;           /* package bytes (= an exported package file) */
    uint32_t data_size;          /* its data area bytes */
    uint32_t perms;              /* CEC_P_* */
    uint32_t crc32;
    uint16_t cfg_bytes, role;
    uint16_t dock_api, categories;
} cec_pkg_info_t;

/* one span of the pool, in address order per region (layout) */
typedef struct {
    uint32_t addr, bytes;
    int8_t   pkg;                /* directory index, -1 = free */
    uint8_t  region, state;      /* state 0 free, 1 live, 2 damaged */
    uint8_t  flags;              /* CEC_PKGF_* of that package */
} cec_pkg_span_t;

typedef struct {
    cec_mod_hdr_t h;
    void (*stat)(cec_pkg_stat_t *out);                      /* total / free / the largest free run / counts */
    int  (*count)(void);                                    /* directory entries */
    bool (*info)(int i, cec_pkg_info_t *out, bool verify);  /* verify: also check the package CRC (reads the whole package) */
    int  (*layout)(cec_pkg_span_t *out, int max);           /* spans written (the whole pool, free runs joined); count first with out NULL */
    void (*tile)(int i, int y, int x, int size, bool selected);   /* its menu icon drawn on the LCD (size <= 58) */
    /* changes: need CEC_P_PKG */
    int  (*remove)(int i);                                  /* 0 or CEC_PKG_E_*; its key bindings go with it (like the Manager) */
    int  (*clear_data)(int i);                              /* erase its data area (settings stay); 0 or CEC_PKG_E_* */
    int  (*check_file)(const char *name, cpk_hdr_t *out);   /* a package file in disk0: header + CRC; returns its span (> 0) or CEC_PKG_E_* */
    int  (*install)(const char *name, int flags);           /* disk0 file -> pool (CEC_PKG_I_*): the new index or CEC_PKG_E_* */
    /* disk0 files: an exported package file is LZ4 stored; an old file of the name is replaced when the new one is complete */
    int  (*export_pkg)(int i, const char *name);            /* the package bytes -> a disk0 file; bytes or CEC_PKG_E_* */
    int  (*export_data)(int i, const char *name);           /* its data area -> a disk0 file (trailing 0xFF left out); bytes or CEC_PKG_E_* */
    int  (*import_data)(int i, const char *name);           /* a disk0 file -> its data area (erased first, <= data_size); bytes or CEC_PKG_E_* */
    /* Defrag: package i with its settings sector and data area to the free run that starts at dst (an address from layout(),
       0 = the best fit); 30 % battery or charging */
    int  (*move)(int i, uint32_t dst);                      /* its new index or CEC_PKG_E_* */
    /* after a power cut during install / move one name can be there twice: the older version (the same: the later copy) goes */
    int  (*fix)(void);                                      /* how many were removed */
    /* --- version 1 ends here --- */
} cec_pkg_t;

#endif
