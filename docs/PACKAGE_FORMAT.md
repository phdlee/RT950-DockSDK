# Dock package format (CPK1) and the package pool

Everything here is defined in `sdk/include/cec_dock.h` (structures) and built by `sdk/tools/mkcpk.py`.

## 1. A package

One install = one package = one pool entry. A package has:

* a **kind** (what the package manager shows): `app`, `skin`, `resident`, `input` (keyboard), `popup`
* 1..7 **components**: executable images, each linked for the execution slot of its kind
* 1..16 **entries**: launch points. Each entry is one icon in the main menu (or a screen of a skin) and names a
  component and an entry id (`dock_main(id)`). Entries can have their own icon and colours.
* 0..32 **settings** with their storage (a settings sector behind the package)
* an optional **data area** (`data_kb`, up to 64 KB) and read-only **assets**

Typical shapes:

| package | components | entries |
|---|---|---|
| a simple app | app | 1 (menu) |
| a suite (e.g. "Digital": FT8, FT4, WSPR) | app | 3 (menu), ids 0 / 1 / 2 |
| a skin with its own menu and an "about" screen | skin + app | skin entry (activate), app entry `screen: launcher`, app entry `screen: 51` |
| a background service | resident | 1 (activate / switch off) |
| a keyboard | input | 1 (activate / switch off) |

## 2. Layout in the SPI flash

```
pool entry  = [ package (pkg_size, 4 KB aligned) ][ settings sector, 4 KB, only when cfg_bytes > 0 ][ data area, data_kb KB ]
package     = [ cpk_hdr_t 256 B ][ cpk_entry_t x nentry ][ cpk_set_t x nset ][ string pool ][ component 0 ] ... [ icons: 800 B glyph or 6728 B colour each ][ assets ]
component   = [ cdk_comp_t 64 B ][ code + rodata + .data initial values ]            (plain)
            = [ cdk_comp_t 64 B, flags CCMP_F_LZ4 ][ one LZ4 block of the rest ]    (packed; unpacked while it is copied to the slot)
```

All offsets in the header are relative to the package start and 4-byte aligned. `crc32` covers `pkg_size` bytes with
the CRC field zero; each component has its own CRC (stored form) and, when packed, the CRC of the unpacked image.

### cpk_hdr_t (256 bytes)

| off | field | |
|---|---|---|
| 0 | magic `CPK1` (0x314B5043) | `0` = deleted entry (its span is free); `0xFFFFFFFF` over a sane header = an on-radio install / move that never got its magic (Dock 1.8, module PKG writes the magic last): free too |
| 4 | hdr_ver (1), dock_api | lowest `cec_dock_t.version` the package needs (package.json `dock_api`; each component has the same number) |
| 8 | pkg_size | |
| 12 | crc32 | |
| 16 | name[16], version[8], author[16], desc[64] | the name is the key (update = same name) |
| 120 | kind, role | `CPK_KIND_*`, `CPK_ROLE_*` (one package per role) |
| 124 | cfg_bytes, data_kb | settings value block size (8 + values, <= 4096), data area |
| 128 | perms | `CEC_P_*` |
| 132 | ncomp, nentry, nset, flags | `CPK_F_AUTOSTART` |
| 136 | icon_fg, icon_bg, icon_off | package icon: 40 x 40, 4 bit coverage, 800 B; with flag `CPK_F_ICON_RGB` (0x02 in `flags` at 135) 58 x 58 RGB565 LE, 6728 B |
| 144 | asset_off, asset_size | |
| 152 | entry_off, set_off, str_off, str_size | tables |
| 168 | comp[7] = {off, size, kind} | 12 bytes each |
| 252 | categories, about_off | see "Dock 2 additions" |

### cpk_entry_t (28 bytes)

`name[16]`, `comp`, `id` (passed to `dock_main`), `screen` (`0xFF` none, `0..50` replaces that Dock screen while this
package is the active skin, `51..254` a screen of the package), `flags` (`CPK_EF_MENU` icon in the main menu,
`CPK_EF_ADVANCED` in System Settings instead, `CPK_EF_ICON_RGB` 0x04: the entry icon is 58 x 58 RGB565), `icon_fg`, `icon_bg` (0/0 = package colours), `icon_off` (0 = package icon).

### cpk_set_t (52 bytes) and the value block

`key[12]`, `label[20]`, `type` (`bool int enum text freq`), `flags` (`CPK_SF_SYSTEM` shown in System Settings > Apps,
`CPK_SF_READONLY`), `off` (in the value block), `def`, `min`, `max`, `opts` (string pool offset: enum labels
`"A|B|C"`, the unit of an int, the default of a text), `size` (text bytes incl. NUL), `step`.

The settings sector starts with `"CVAL"`, `u16 size (= cfg_bytes)`, `u16 generation`, then the values at
`8 + off` (int32 little endian, or text). An erased sector, a foreign one or one of another size reads as the
defaults; the first write initialises it. The app (`dk->cfg_get/set/text`) and System Settings > Apps use the same
code, so both always show the same value. **Update keeps the sector** (the installer copies it);
when the new version has a different `cfg_bytes`, the values go back to the defaults.

### cdk_comp_t (64 bytes)

`magic CCMP`, `hdr_ver 1`, `dock_api`, `image_size` (stored), `crc32`, `exec_base` (the slot), `start`
(`const void *start(const cec_dock_t *dk, int entry)`), `ram_base/ram_size` (inside the RAM window of the kind), `kind`,
`flags`, `raw_size/raw_crc32` (LZ4). `sdk/lib/crt0.c` provides it; `start` copies `.data`, clears `.bss`, keeps `dk`
and returns `dock_main(entry)`.

## 3. Execution slots and RAM windows

| kind | flash slot | size | RAM window | size |
|---|---|---|---|---|
| app | 0x080D0000 | 108 KB | 0x20001E00 (LCD canvas tail, lent) | 30 KB |
| skin | 0x080F0800 | 48 KB | 0x20016600 | 3 KB |
| resident | 0x080EB000 | 20 KB | 0x20017200 | 2 KB |
| input | 0x080FC800 | 12 KB | 0x20017A00 | 1 KB |

One app, one skin, one resident and one keyboard can be loaded at the same time. A component is copied to its slot
only when the slot does not already hold the same image (header + CRC compare), so starting an app twice is fast.

## 4. The pool

Four regions of the SPI flash (gaps of the stock image, 444 KB in total): `0x0C0000`, `0x1E0000`, `0x2D0000`
(128 KB each), `0x070000` (60 KB). `0x07F000` is the Dock configuration sector (active skin / resident / keyboard by
name, the user's menu choices for entries). A region that holds anything the Dock does not recognise (another
firmware's data, an old `CAPP` app of CECRT950ProNew) is left alone completely - packages never overwrite foreign
data. The blank flash outside the pool (1356 KB) stays reserved for future Dock data (`PKG_RESERVE_TABLE`).

## 5. Installing (what cpkinstall.py and the Manager do)

1. `0x2100` summary (byte 10 = `0xD0` = Dock), `0x2110 + 16 n` directory: `[0] state | kind << 4`, `[2] region`,
   `[3] running / active`, `[4..7] address`, `[8..11] pkg_size`, `[12..15] span`. The header (and the tables) are read
   through the SPI window (`0x3000` base, `0x4000..0x7FFF`).
2. same name installed: keep its settings sector + data area (update), delete it (`0x3020` = index, `13131` = `0x44`).
3. same role: delete the other package of that role and kind.
4. `0x3010/0x3011` = KB needed (the whole span), `0x3014..` = the address of a free run (0 = no room).
5. CPS `PROGRAM` + `D`, A5 data mode: erase every sector of the span (one command per 4 KB: the A5 erase count is in
   256 byte steps - OEM quirk), write the package, write back the kept settings / data, leave (the radio restarts).

## 6. CAT extension commands (`13131` = command byte)

| byte | |
|---|---|
| `0x44` D | delete the selected package (`0x3020`) |
| `0x58` X | run entry `0x3021` of the selected package (resident kinds: activate) |
| `0x4B` K | activate / switch off a skin, resident or keyboard package |
| `0x41` / `0x52` | entry `0x3021` in the main menu / not |
| `0x45` E | stop the running app |
| `0x49` I | rescan the pool |
| `0x46` / `0x4F` / `0x4E` | skin / resident / keyboard off |
| `0x51`, `0x53`, `0x50` | restart, save CEC settings, cable at 115200 for programming (as before) |

Log: `0x27F0` (u32 byte count), `0x27F4` / `0x27F8` (RAM addresses of the ring / counter), `0x2800..0x29FF` (512 byte ring).

## Dock 2 additions (2026-11)

* Header: `comp[7]` at 168..251 (up to 7 components; older packages use 4), `u16 categories` at 252 (`CPK_CAT_*` bits),
  `u16 about_off` at 254: string pool offset of `"yyyy-mm-dd\0<description>\0"`.
* Entry flags: `CPK_EF_HOTKEY` 0x08 (popup hotkey in `screen`), `CPK_EF_SIZE_STD` 0x10, `CPK_EF_SIZE_FULL` 0x20, `CPK_EF_RADIO` 0x40
  (work10: a radio app, listed in the broadcast receiver's MENU; package.json `"radio_app": true` for every entry, or in one entry).
  0x80 `CPK_EF_FLOAT_WATCH` (work11, Dock 9: a float watch app - the squelch shows the main screen, the Dock starts the app again
  5 s after; package.json `"float_watch": true`, SDK_GUIDE "Dock 9").
* Settings: type 5 = group header (`size` = its member count, no value); members follow it.
* Kind 4 = popup (input slot).
* CAT extension: `13131 <- 0x48` = the next A5 session ends without a restart (batch install, rescan); settings tree:
  write 0x3030..33 path, 0x3034 depth, 0x3035 option, read 0x3040 node (52 B `cec_cfg_t`), 0x3080 option label (24 B),
  write 0x3036 = choose an option (as the radio's menu does, saved).
  work35 (the Manager's Radio Setup): read 0x30A0 (24 B) an editor's value as text, 0x3110 (108 B) the node's
  `cec_cfgmeta_t`; write 0x30A0.. a text, then 0x3037 <- 1 stores it into the editor, 0x3037 <- 2 opens an action / editor
  screen on the radio.
