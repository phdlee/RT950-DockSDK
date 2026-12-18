/* cec/disk.h - module DISK: disk0, the 400 KB file area in the SPI flash (0x39B000). Files that come and go: recordings,
   ROMs, fonts the user uploads with the Manager. List / read are free; one file is written at a time. */
#ifndef CEC_DISK_H
#define CEC_DISK_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_DISK  CEC_FOURCC('D', 'S', 'K', '0')
#define CEC_DISK_VER  2u
#define CEC_DIR_LEN   11                 /* folder name: 1..11 characters a-z 0-9 _ - (one level: "roms/tetris.gb") */
#define CEC_DIR_MAX   16                 /* folders in disk0 */
#define CEC_DIR_FILE  ".dirs"            /* the list of folders that may be empty (type CEC_TMP_DIRS, one name per line); folders cost no space otherwise */

typedef struct {
    cec_mod_hdr_t h;
    int  (*count)(void);                                                /* files in disk0 */
    bool (*info)(int index, cec_tmp_info_t *out);      /* 0.. in creation order */
    bool (*find)(uint16_t id, cec_tmp_info_t *out);                     /* a file by id; false = none */
    uint16_t (*find_name)(const char *name, cec_tmp_info_t *out);   /* id, 0 = none */
    uint32_t (*free_bytes)(void);                                       /* free payload bytes */
    uint32_t (*total)(void);                                            /* size of disk0 in payload bytes */
    int  (*read)(uint16_t id, uint32_t off, void *buf, uint32_t n);     /* read n bytes at off of file id (compressed files read as the original); returns the bytes read, 0 at the end */
    uint16_t (*create)(uint8_t type, uint8_t param, uint16_t rate_hz, const char *name, uint8_t flags);   /* CEC_TMP_LZ4; 0 = no space */
    bool (*append)(const void *buf, uint32_t n);                        /* append to the file opened with create; false = disk0 full */
    bool (*close)(void);                               /* a file left open by an app is closed when it ends */
    bool (*remove)(uint16_t id);                                        /* delete a file; false = no such file */
    /* --- version 1 ends here --- */
    /* version 2: folders, one level. A file named "dir/name" is in folder "dir" (the whole name, folder included, is at most
       28 characters); a folder exists while it has files or is listed in ".dirs" (created by dir_make / the Manager). */
    int  (*dir_count)(void);                                            /* folders */
    bool (*dir_name)(int i, char out[CEC_DIR_LEN + 1]);                 /* the i-th folder (sorted by name) */
    bool (*dir_file)(const char *dir, int i, cec_tmp_info_t *out);      /* the i-th file of folder dir ("" = the files outside folders; ".dirs" is hidden); false = no more */
    int  (*dir_make)(const char *dir);                                  /* 0 ok (or exists), -1 bad name, -2 CEC_DIR_MAX folders, -3 disk0 busy / full */
    int  (*dir_remove)(const char *dir);                                /* 0 ok, -1 no such folder, -2 not empty */
    /* --- version 2 ends here --- */
} cec_disk_t;

#endif
