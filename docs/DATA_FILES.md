# Data files on disk0: shortwave list, satellite catalogue, your own files

disk0 is 400 KB of SPI flash (0x39B000 .. 0x3FEFFF, 100 sectors of 4 KB) with a tiny file system; Dock 9 (work11) adds 38
sectors (148 KB) in blank gaps of the Dock's reserve (0x017000 x10, 0x1D5000 x11, 0x2CB000 x5, 0x2F4000 x11), sectors 100..136 (work12: 0x2FF000 is the SWPC forecast's). The CEC RT-950
Manager uploads files to it over the programming cable; apps read and write it with the DISK module (`cec/disk.h`).
Files the Manager uploads are **LZ4 compressed**; the Dock decompresses them while an app reads, so `disk->read`
always returns the original bytes and `info.size` is the original size.

## 1. Reading a file in an app

```c
cec_tmp_info_t fi;
uint16_t id = disk->find_name("swlist.db", &fi);   /* 0 = no such file */
uint8_t hdr[64];
if (id && disk->read(id, 0, hdr, sizeof hdr) == 64) { /* original (decompressed) bytes */ }
```

Reads may start anywhere (`off`); sequential reads of a compressed file are fastest (one 2 KB chunk is decoded at a
time). Your own files: `disk->create(CEC_TMP_APP + n, ...)`, `append`, `close` (flag `CEC_TMP_LZ4` = compress while
writing). One file can be open for writing at a time; a file is written once (replace = remove + create).

## 1b. Folders (one level)

A file named `dir/name` is in folder `dir` (the whole name, folder included, is at most 28 characters). Folder names:
1..11 characters `a-z 0-9 _ -`, at most 16 folders. A folder costs no space: it exists while it has files, or is listed
in `.dirs` (a tiny file, created only for empty folders). Examples: `gameboyrom/tetris.gb`, `msx1rom/game.rom`,
`skindata/day.bin`, `callsign.db` (root).

```c
char d[CEC_DIR_LEN + 1];
for (int i = 0; disk->dir_name(i, d); i++) { ... }              /* folders, sorted */
cec_tmp_info_t fi;
for (int i = 0; disk->dir_file("gameboyrom", i, &fi); i++) { ... }   /* its files ("" = the root) */
disk->dir_make("mydata");                                        /* 0 ok; disk->dir_remove("mydata") only when empty */
disk->create(CEC_TMP_APP, 0, 0, "mydata/scores.bin", 0);
```

The Manager's Disk0 page has a folder picker for uploads and Create / Delete folder.

## 2. File types

| type | value | file | written by | read by |
|---|---|---|---|---|
| `CEC_TMP_VOICE` | 1 | recordings | Voice Recorder | recorder, Manager |
| `CEC_TMP_DATA` | 2 | any | apps / Manager | apps |
| `CEC_TMP_MUSIC` | 3 | G.726 audio | Manager | apps |
| `CEC_TMP_FONT` | 4 | CFNT font | Manager | `font->open_file` |
| `CEC_TMP_TLE` | 5 | `sats.tle` satellite catalogue | Manager (Satellites page) | SAT module v2 (`sat->cat_*`) |
| `CEC_TMP_SWLIST` | 6 | `swlist.db` shortwave schedule | Manager (Shortwave stations page) | BCAST module (`bcast->sw_station`), the broadcast receiver |
| `CEC_TMP_DIRS` | 7 | `.dirs` empty folders | Manager / `disk->dir_make` | the DISK module |
| `CEC_TMP_SATINFO` | 8 | `satinfo.db` satellite radio channels | Manager (Satellites page, SatNOGS) | SAT module v3 |
| `CEC_TMP_REPEATERS` | 9 | `repeaters.db` | Manager (Repeaters & places) | repeater mode, alerts, apps |
| `CEC_TMP_POI` | 10 | `places.db` | Manager (Repeaters & places) | alerts, map apps |
| `CEC_TMP_CW` | 11 | `<name>.cw` | Manager (CW messages) | CW mode: hold a digit to send; Basic Skin lists them |
| `CEC_TMP_FREQDB` | 12 | `freq.fdb` | Manager (Frequency DB) | `radio->freq_info` (radio v3): what a frequency is used for |
| `CEC_TMP_FMLIST` | 13 | `fmlist.db` | Manager (FM stations) | `bcast->fm_count` / `fm_get` (bcast v3): the FM broadcast list of radio apps |
| `CEC_TMP_APP` | 16.. | free for apps | | |

## 3. `swlist.db` - shortwave broadcast schedule

Uploaded LZ4 compressed; the Dock prefers it over the old list area in SPI 0x040000. Decompressed, little endian:

```
offset 0x000  header 64 B: "SWDB", u16 version (1), u16 count, u16 nlang,
              u16 crc16-ccitt (poly 0x1021, start 0; over the language table, then the records), char date[12] ("yyyy-mm-dd"),
              char source[24], 16 B reserved (0xFF)
offset 0x040  languages: nlang x 12 B, ASCII, zero padded (nlang <= 32)
offset 0x200  records: count x 32 B, sorted by kHz (count <= 4080)
record        u16 kHz, u16 start hhmm UTC, u16 end hhmm UTC (2400 = midnight), u8 language index,
              u8 days (bit0 Monday .. bit6 Sunday, 0 = daily), u8 power kW, u8 flags (bit0 DRM), char name[22]
version 2     (Manager 0.5+, CSV column `itu`): name[19] NUL terminated + char itu[3] = the transmitter's country (EiBi code:
              USA, G, D, J, KOR, CHN ...), so radio apps can place the station on a map
places        (Manager of 2026-12-12+, version 2 lists) behind the records, at 0x200 + 32 * count: char "SWXY", u16 version 1,
              u16 count (the same), u16 crc16-ccitt of what follows this 12 byte head, u16 0, then count x { i16 lat, i16 lon } in
              1/100 degree, in the order of the records; lat 0x7FFF = unknown
```

Apps normally do not parse it: `bcast->sw_station(khz, &info)` returns the entry for a frequency; bcast v2 (Dock
2026-11-28) lists it: `sw_count()`, `sw_get(i, &cec_sw_rec_t)` (with `on_air` and `itu`), `sw_lower(khz)`, `utc_hhmm()`.
The places are not in the module:
read them from the file with `disk->read` and draw them as they are. They are the transmitter's
real coordinates (EiBi's site list) or, where EiBi has none, a place inside the country that the Manager picked: the stations of a
country stand apart and a station keeps its place. Do not use `itu` with `wmap->itu_pos` for a map: one point per country, and the
Dock up to 2026-12-12 gives only the first two letters of a three-letter code ("US", "CH") in `sw_get`.
Without a list the Dock's sample list answers (with countries). To build one
yourself, use the Manager's CSV columns `khz,start,end,language,name,days,power_kw,drm,itu,lat,lon` (template on the Manager page)
or `sdk/testgen/gen_swlist.py` (a small list for tests).

## 4. `sats.tle` - satellite catalogue

Plain text, three lines per satellite (name, TLE line 1, TLE line 2, as Celestrak publishes them), up to 160
satellites, uploaded LZ4 compressed (`CEC_TMP_TLE`). The SAT module v2 reads it in place:

```c
int n = sat->cat_count();                  /* opens "sats.tle" the first time; -1 / 0 = none */
cec_sat_t s; sat->cat_get(sat->cat_find("ISS"), &s);
cec_obs_t me; gps->here(&me);
cec_look_t lk; sat->look_set(&s, utc_now, &me, &lk);      /* azimuth / elevation / range / Doppler */
cec_pass_t p;  sat->pass_set(&s, utc_now, 24 * 3600, &me, 5, &p);
```

Sample: `samples/satlist`.

## 4b. `satinfo.db` - the satellites' radio channels

Uploaded with `sats.tle` (Manager > Satellites, "With frequencies"): every channel SatNOGS lists as active for the picked
satellites - FM repeaters (uplink + downlink), linear transponders (ranges, inverting), beacons and telemetry downlinks.
Header 16 B `{ "SATI", u16 1, u16 56, u32 count, u32 0 }`, then `cec_satinfo_t` records (56 B, `cec/types.h`) sorted by NORAD:

```c
uint32_t no = sat->norad_of(&s);                    /* SAT v3 */
for (int i = 0; i < sat->info_count(no); i++) {
    cec_satinfo_t c; sat->info_get(no, i, &c);      /* c.up_lo / c.down_lo (10 Hz), c.mode, c.kind & CEC_SATK_BEACON ... */
    uint32_t rx = sat->doppler(c.down_lo, look.rate_cms, 0), tx = sat->doppler(c.up_lo, look.rate_cms, 1);
}
```

Beacons (`kind & CEC_SATK_BEACON`) are where an automatic beacon decoder should listen.

## 4b2. CW messages (`<name>.cw`, `CEC_TMP_CW`)

Made by the Manager's *CW messages* page; one file per radio (an upload replaces the old one). Plain ASCII, one line per
message: `key|title|text`, key `0`..`9`, title up to 10 characters, text up to 63 characters of `A-Z 0-9 / ? . , =` and
space. In CW / FCW mode (main mode 3 / 4) the Dock sends the text of a digit held down (held again while sending: stop). In CW mode
the main PTT (A, the top one) is the straight key; PTT B and the mic jack do nothing. A skin
shows the list by reading the first `CEC_TMP_CW` file with `disk->read` (Basic Skin: under the VFO).

```
1|CQ|CQ CQ DE HL1ABC K
2|599|599 TU
0|TEST|TEST
```

## 4b3. Frequency DB (`freq.fdb`, `CEC_TMP_FREQDB`)

Made by the Manager's *Frequency DB* page (built-in set: IARU Region 3 band plan simplified, FT8 / FT4 / JT65 / WSPR /
PSK31 / SSTV dial frequencies, time signals, HF weather fax, aviation / marine / NOAA; editable, CSV import / export).
One file per radio. Little endian, no padding:

```
"FDB1"  u8 version 1  u8 ncat  u16 nrec
ncat x char[12]          category names, ASCII, NUL padded (11 characters)
nrec x { u32 lo_khz; u16 span_khz; u8 cat; u8 mode; }   sorted by lo_khz; span 0 = a spot; mode CEC_FDB_* (0 AM 1 FM 2 LSB 3 USB 4 CW 255 any)
```

A spot (a dial frequency) matches 1 kHz below to 3 kHz above it; a segment `[lo, lo + span)`. `radio->freq_info(f10, &out)`
(radio module v3) returns the spot first, else the narrowest segment (the firmware looks back 24 records from the
position: a segment holding more than 24 records may be missed). Basic Skin shows the name and mode at the right of the
tone / band line ("FT8 USB", "Weather fax USB"). 167 built-in entries = 1.6 KB.

## 4b4. FM broadcast list (`fmlist.db`, `CEC_TMP_FMLIST`)

Made by the Manager's *FM stations* page (a starting list for Seoul; CSV `mhz,name,info`). Little endian: `"FML1"`, u16 count,
u16 record size (32), then the records sorted by frequency: u32 kHz (98100 = 98.1 MHz), char name[20], char info[8] (ASCII,
NUL padded; info = language / city). Apps read it with `bcast->fm_get(i, &cec_fm_rec_t)`; CEC Radio lists it in STATIONS (FM), CEC FM names the
station, marks the dial and lists it in LIST.

**`fmprog.db` - the FM programme guide (work33, type `CEC_TMP_DATA`)**: the weekly schedule of the stations, imported by the Manager's
FM stations page (Import: an FM file with [stations] and [programs]) and uploaded with fmlist.db. CEC FM shows the
programme on air now / next and the day's guide. `"FMP1"`, u8 version 1, u8 record size 48, u16 count, i16 zone of the times
(minutes east of UTC), char lang[2] (ISO 639-1; texts UTF-8 unless en), u32 built; records sorted by kHz, start: u32 kHz, u8 days (bit 0 Monday), u8 genre (RDS PTY),
u16 start / end minute (local; end not after start = past midnight), char title[24], char host[14]. Read with
`disk->find_name("fmprog.db")` + `disk->read`. Title and host are ASCII / UTF-8, NUL padded (not terminated when full); at
most 3000 records; CEC FM matches a station within 40 kHz.

## 4b5. `propmap.cpf` - 27-day HF propagation forecast (CPF1)

**work12 (Dock 10):** the file lives in its own SPI sector **0x2FF000** (4 KB). The CEC Manager builds it (NOAA
SWPC 27-day outlook fetched in the background, never while connecting) and writes it on connecting when the radio's copy is
missing or N days old (default 3, Manager Settings). A `propmap.cpf` CECBridge still puts in disk0 is moved into the sector by
the Dock (when newer) and deleted. Apps read it with `dk->forecast_read`; the HF Forecast app falls back to disk0 on older Docks.

Written once a week by **CECBridge** (an ESP32 on the radio's Bluetooth) as type `CEC_TMP_DATA`,
not compressed, at most 4096 bytes; read by the HF Forecast app (HF Forecast). Little endian:

| offset | size | |
|---|---|---|
| 0 | 4 | `CPF1` |
| 4 | 1 | version 1 |
| 5..9 | 5 | days (≤ 27), regions (≤ 6), bands (8), slots per day (12), hours per slot (2) |
| 10 / 12 | 2 + 2 | home latitude / longitude × 100 (int16) |
| 14 | 6 | grid locator (ASCII, 0-padded) |
| 20 | 4 | day 0 = unix time of 00:00 UTC |
| 24 | 4 | built (unix time) |
| 28 | 2 | file size |
| 30 | 2 | CRC-16/XMODEM of bytes 32..end |
| 32 | bands | band in metres (80 40 30 20 17 15 12 10) |
| … | 8 × regions | name[4], bearing ° (u16), distance in 10 km (u16) |
| … | 4 × days | SFI (u16), Ap (u8), Kp × 10 (u8) |
| … | days × regions × bands × 3 | 12 slots × 2 bits (slot 0 in the low bits of the first byte): 0 closed, 1 poor, 2 fair, 3 good |

Level of day d, region r, band b, slot s: `p = table + ((d * regions + r) * bands + b) * 3`, `(p[0] | p[1] << 8 | p[2] << 16) >> (2 * s) & 3`.
The numbers come from a simple model (NOAA 27-day outlook → foF2 / MUF / LUF at the path's control points, Kp and polar
penalties): a planning estimate, not VOACAP.

## 4c. `repeaters.db` and `places.db`

Made by the Manager's *Repeaters & places* page (CSV import / export, LZ4 upload).
`repeaters.db`: header `{ "RPTR", 1, 52, count }` + `cec_rpt_t` (name, rx / tx frequency, position, tones, mode, power,
range). `places.db`: header `{ "PLAC", 1, 44, count }` + `cec_place_t` (name, position, alert radius, kind: SOTA, POTA,
club, repeater site, event, reference). Positions are 1e-6 degrees, `CEC_NO_POS` = unknown. Map apps can draw both;
the Dock uses them for repeater mode and its alerts. CSV columns:

```
name,rx_mhz,tx_mhz,mode,tx_tone,rx_tone,lat,lon,range_km,power,note        (tones: 88.5 or D023)
name,kind,lat,lon,radius_m,ref,no_alert
```

## 5. The LZ4 container (for tools that write disk0 themselves)

A compressed file (header flag `TMP_F_LZ4` = 1) stores: the chunks, a chunk table, a 16 byte footer.

```
chunk i     u16 L (bit 15 = stored raw), then L bytes: LZ4 block of 2048 original bytes (the last chunk: the rest)
table       u32 offset of each chunk in the file
footer      u32 "LZC1" (0x31435A4C), u32 original size, u16 chunk size (2048), u16 chunk count, u32 table offset
```

Sectors (you do not need this inside an app): every used sector = 64 byte header + 4032 bytes of payload. Header,
little endian: u16 magic 0x5446 ("TF", 0 = deleted), u16 file id, u16 sector number in the file, u16 reserved,
u32 stored size (sector 0 only; 0xFFFFFFFF while being written), u8 type, u8 param, u16 sample rate, u8 utc[6]
(yy mm dd hh mm ss), u8 app, u8 flags (1 = LZ4), char name[28], 12 bytes padding. The Manager's implementation is
`Cec.Core/Memory/TempFs.cs`.
