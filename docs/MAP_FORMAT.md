# Map and airport files (`airmap.db`, `maps/<name>.db`, `airports.db`)

disk0 files made by the CEC RT-950 Manager (pages **Maps** and **Airband**), uploaded LZ4 compressed as type `CEC_TMP_DATA` (2). Apps
read them with `disk->find_name` / `disk->read` (the Dock decompresses); `sdk/libs/cecmap` walks the map files for you. The world
map (Natural Earth 1:110m land, lakes, borders) has the same `airmap.db` format and is in the radio's SPI flash: read it with
`wmap->vec_read` (module MAP v2). All numbers little endian.

## airports.db

```
0    char  magic[4]  "AIR1"
4    u16   version   1
6    u16   napt      airports
8    u32   nfreq     frequencies
12   u32   off_grid  64
16   u32   off_pos
20   u32   off_apt
24   u32   off_freq
28   char  date[12]  "yyyy-mm-dd" of the OurAirports data
40   char  source[16] "OurAirports"
56   i16   lat0, lon0, lat1, lon1    bounding box of the airports, 1/100 degree

grid 18 x 36 cells of 10 x 10 degrees (row 0 = -90..-80 lat, column 0 = -180..-170 lon): {u16 first, u16 count}
     the airports are sorted by cell (row * 36 + column), then large / medium / small, then ident
pos  napt x 6 B: i16 lat, i16 lon (1/100 degree), u8 type (0 large 1 medium 2 small), u8 nfreq
apt  napt x 64 B:
     0  i32 lat, i32 lon (1e-6 degree)
     8  u32 ffirst      index of its first frequency
     12 u8 nfreq, u8 type, i16 elevation (ft)
     16 char ident[8]   "RKSI"  (ICAO / local code, NUL padded)
     24 char iata[4]    "ICN"
     28 char cc[2]      ISO country "KR"
     30 u16 kinds       bit k = it has a frequency of kind k
     32 char name[20]   "Incheon Intl" (International -> Intl, Airport dropped ...)
     52 char city[12]   "Seoul"
freq nfreq x 20 B, by airport, then kind, then frequency:
     0  u32 f10         10 Hz units (118.100 MHz = 11810000; 8.33 kHz channels exact to 10 Hz)
     4  u16 airport index
     6  u8 kind         0 ATIS 1 DEL 2 GND 3 TWR 4 APP 5 DEP 6 CTR 7 INFO 8 UNICOM 9 OTHER
     7  u8 mod          0 AM, 1 FM
     8  char label[12]  OurAirports description ("SEOUL APP") or the type
```

Kinds from the OurAirports `type` column: ATIS / AWOS / ASOS / D-ATIS -> ATIS; CLD / CLNC / DEL / CLR -> DEL; GND / RMP / APRON
/ RAMP -> GND; TWR / TOWER / A/D -> TWR; APP / ARR / APP/DEP / TCA / RDR / GCA / PAR -> APP; DEP -> DEP; CTR / CNTR / ACC / ARTC
-> CTR; AFIS / A/G / INFO / FIS / RDO / RADIO / FSS -> INFO; UNIC / UNICOM / CTAF / ATF / A/A / MF -> UNICOM; the rest OTHER.

## airmap.db

```
0    char  magic[4]  "AIRM"
4    u16   version   1
6    u16   nitems
8    u32   npts
12   i32   lat0, lon0, lat1, lon1   the area, 1e-4 degree
28   char  detail[8] "10m" / "50m" / "110m"
36   char  date[12]
48   16 B  reserved
64   items: { u8 kind (0 land ring, 1 lake ring, 2 border line), u8 flags, u16 npts,
              i16 lat0, lon0, lat1, lon1 (1/100 degree, the item's box),
              i32 lat, i32 lon (1e-4 degree, the first point),
              (npts - 1) x { i16 dlat, i16 dlon } (1e-4 degree from the previous point) }
```

Rings are closed implicitly (the last point joins the first); land and lake rings are filled even-odd together (a lake is a
hole). Rings are clipped to the area; long steps are split so every step fits in i16.

### Version 2: user maps (Manager > Maps, disk0 `maps/<name>.db`)

The same file with three additions. A version 1 reader reads the items alike: every line is then drawn as a border.

```
4    u16   version   2
28   char  detail[8] "10m" / "50m", "+osm" when OpenStreetMap layers are in it
48   u32   off_places   the place names (0 = none)
52   u16   nplaces
54   u16   layers       bit 0 land, 1 lakes, 2 borders, 3 rivers, 4 railways, 5 motorways, 6 main roads, 7 secondary roads,
                        8 streets, 9 place names
items     a line's flags byte is its class: 0 border, 1 river / canal, 2 railway, 3 motorway, 4 main road (trunk / primary),
          5 secondary (secondary / tertiary), 6 street (residential / unclassified); lines are ordered least important first
places    nplaces x { i32 lat, i32 lon (1e-4 degree), u8 rank (0 = most important; OSM city 2, town 5, village 8, suburb 9;
          Natural Earth scalerank), u8 len, char name[len] (ASCII) }, sorted by rank
```

Sources: land, lakes and borders Natural Earth 1:10m / 1:50m; roads, rivers, railways and places OpenStreetMap (Overpass)
for small areas (streets up to 0.3 square degrees, secondary roads 4, the rest 9), else Natural Earth 1:10m. Apps read the
files with `sdk/libs/cecmap` (find the map at a point, walk the items and places).
