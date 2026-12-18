# sdk/libs - open source libraries for CEC apps

Pure C99 building blocks (decoders, protocols, maths) that apps compile in. Why libraries and not host API: they can be read, tested on a PC and improved by anyone, and they cost the firmware nothing.

| file | what |
|---|---|
| `cecpocsag.[ch]` | POCSAG pager receiver (audio + bit level, 512/1200/2400 baud, polarity, clock tracking, BCH(31,21) error correction) and encoder / baseband modulator. |
| `cecdsp.h` | biquad filters (low / high / band pass, notch), DC blocker, Goertzel, windowed-sinc FIR, Hann window, FFT (radix 2) |
| `ceccrc.h` | CRC-16/CCITT, CRC-16/X.25 (AX.25 FCS), CRC-32 |
| `cecax25.[ch]` | AX.25 UI frames / addresses, HDLC, APRS position / message / ack build + parse, KISS, Bell 202 AFSK modulator + demodulator |
| `cecscan.[ch]` | scan engine (list or range, settle, stop on signal, carrier / time / hold resume, lockout, priority visits, direction, pause). |
| `cecui.h` | UI toolkit for dense modern screens: four palettes, band renderer (screens bigger than the 80 row canvas), cards, chips, badges, dot meter, 20 px status bar and hint bar. For the old `cec_api_t` (COMPAT.md) |
| `cecscope.[ch]` | spectrum + waterfall for any frequency range: FFT (float), dB levels, bins -> columns, smoothing + peak hold, noise estimate, palettes, bars coloured by height, 8 / 4 bit waterfall drawn straight to the LCD. Dock-aware (gfx, mathf). The firmware has the same as module `scope` (cec/scope.h): use that, this library only for your own variant |
| `cecmap.[ch]`, `cecmap_dock.c` | user maps: the vector maps the Manager writes to disk0 (page Maps, `maps/<name>.db`, and `airmap.db`): list them, the finest one at a point, walk the items (land / lake rings, lines by class: border, river, railway, motorway, main, secondary, street) and the place names. Format: `docs/MAP_FORMAT.md`. App: Airband RX (zoom past x32) |
| `cecgeo.h` | great circle distance, bearing, destination point, Maidenhead locators, degrees-minutes formatting |
| `docksfx.h` | short speaker DAC chirps (`docksfx_beep`); prefer over `dk->beep` for app-made tones |

## Use one in an app

```make
PKG       := pagerrx
COMPS     := main
main_KIND := app
main_SRCS := main.c ../../sdk/libs/cecpocsag.c ../../sdk/libs/dockc.c      # header-only libraries need no source line
EXTRA_CFLAGS := -I../../sdk/libs
include ../../sdk/dock.mk
```
```c
#include "cec_sdk.h"
#include "cecpocsag.h"
```

## Rules for a library

* C99, no heap, no `printf`; `memcpy / memset` and the float functions that `cec_appkit.h` provides (`sinf cosf sqrtf atan2f ...`; on a PC `<math.h>`). State lives in a struct the caller owns. Prefer single precision float and integers (the radio has a single precision FPU).
* Rate independent where possible, but **tested at 9600 Hz** (the receiver audio of `api->audio_in_start`).
* Describe the format in the header comment: what the standard says, what the function does, limits (buffer sizes), thread / interrupt context (decoders run from `tick()`, not from the audio interrupt).
* Written from **public standards**; no code, tables or layouts copied from other firmware.
* A test in `tests/` that builds with the native compiler and runs with `make test`: generate signals, add noise / offsets / wrong clocks / damage, check results. A WAV generator (`tests/genwav.c`) makes test signals for the emulator's `audio_set_rx`.

## Test

```powershell
make -C sdk\libs test       # native gcc: all PC unit tests
```
