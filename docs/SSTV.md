# Module SSTV (`cec/sstv.h`): slow-scan TV receive and transmit

Version 1 (2026-11-24): five modes. Version 2 (2026-12-09): 33 modes, AFC, slant tracking, pictures found from their line syncs,
FSK ID, squelch hold, preamble, TX level. Sample: `samples/sstvdemo`. Version 1 calls keep working (`CEC_SSTV_RX_MEM` = 2 line sets too).

## Goal

Slow-scan TV receive and transmit as a Dock service, so an SSTV app is only a screen: the module owns the audio
path, the demodulator, the line timing and the colour conversion, and hands the app **one finished line at a time**
(RGB565, 320 wide). The app needs no frame buffer.

## Modes

Timings: the published values of the formats (clean-room, from the public mode descriptions). Every picture is handed
out 320 pixels wide; modes sent wider (Pasokon / PD 120+ 640, PD 290 800, FAX480 512) are averaged down; modes with
two lines per period (PD) hand out both; Pasokon, PD 120+ and FAX480 average two sent lines into one (`lines` below).

| id | mode | VIS | lines out | length | | id | mode | VIS | lines out | length |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | Robot 36 | 8 | 240 | 36 s | | 18 | PD 240 | 97 | 248 | 248 s |
| 2 | Martin M1 | 44 | 256 | 114 s | | 19 | PD 290 | 94 | 308 | 289 s |
| 3 | Martin M2 | 40 | 256 | 58 s | | 20 | Pasokon P3 | 113 | 248 | 203 s |
| 4 | Scottie S1 | 60 | 256 | 110 s | | 21 | Pasokon P5 | 114 | 248 | 305 s |
| 5 | Scottie S2 | 56 | 256 | 71 s | | 22 | Pasokon P7 | 115 | 248 | 406 s |
| 6 | Robot 72 | 12 | 240 | 72 s | | 23 | SC2-180 | 55 | 256 | 182 s |
| 7 | Robot 24 | 4 | 120 | 24 s | | 24 | SC2-120 | 63 | 256 | 122 s |
| 8 | Martin M3 * | 36 | 128 | 57 s | | 25 | SC2-60 | 59 | 256 | 61 s |
| 9 | Martin M4 * | 32 | 128 | 29 s | | 26 | AVT 24 ** | 64 | 120 | 24 s |
| 10 | Scottie S3 * | 52 | 128 | 55 s | | 27 | AVT 90 ** | 68 | 240 | 90 s |
| 11 | Scottie S4 * | 48 | 128 | 36 s | | 28 | AVT 94 ** | 72 | 200 | 94 s |
| 12 | Scottie DX | 76 | 256 | 269 s | | 29 | B/W 8 | 2 | 120 | 8 s |
| 13 | PD 50 | 93 | 256 | 50 s | | 30 | B/W 12 * | 6 | 120 | 12 s |
| 14 | PD 90 | 99 | 256 | 90 s | | 31 | B/W 24 | 10 | 240 | 24 s |
| 15 | PD 120 | 95 | 248 | 126 s | | 32 | B/W 36 | 14 | 240 | 36 s |
| 16 | PD 160 | 98 | 200 | 161 s | | 33 | FAX480 | 85 | 240 | 128 s |
| 17 | PD 180 | 96 | 248 | 187 s | | | | | | |

\* found only from the VIS (another mode has the same line timing). \*\* AVT: no line syncs - started by the VIS,
timed by the clocks alone (a sender's clock error slants it); it cannot be forced (`rx_begin` returns -2).
`mode_info` gives the name, lines, length and `CEC_SSTV_MF_*` flags (BW, NOSYNC, VISONLY, TXMEM2).

## Receive

* `rx_begin(mode | flags, mem, len)`: `mode` 0 = AUTO or a mode. Flags: `CEC_SSTV_PUSH` (the app feeds 12-bit samples
  at 9600 Hz with `rx_push`), `CEC_SSTV_NOAFC`, `CEC_SSTV_VISONLY` (AUTO starts only on a VIS), `CEC_SSTV_HOLD`.
* Memory: `len / 960` line sets, 2..8: `CEC_SSTV_RX_MEM` (1920, two sets) or `CEC_SSTV_RX_MEM2` (7680, eight). The
  receiver audio comes in blocks of 2048 samples (213 ms): the fast modes (B/W 8, Robot 24, AVT 24) finish several lines
  in one block, so apps that want them all give 8 sets. A set the app has not read in time is dropped (`dropped`).
* Demodulator (interrupt context, per sample): mix with 1600 Hz, 4th-order Butterworth low-pass (1000 Hz) on I and Q,
  frequency from the phase step; no audio at all (a closed squelch) reads as "no tone". Two smoothings: fast for the
  pixels and syncs, slow (1/16) for the VIS and the FSK ID.
* AUTO: the VIS header (leader 1900 Hz, break, start bit 1200, 7 bits LSB first 1100 = 1 / 1300 = 0, even parity,
  stop). The leader's mean tone gives the AFC first (steady samples only); each bit must lie near 1100 / 1300 Hz
  relative to it. A VIS inside a picture is accepted only away from where a line sync is due and when no sync came
  during its leader (dark picture content is not a VIS). A new VIS ends the picture (`END_CUT`).
* Pictures without their VIS (`HOW_SYNC`): four line syncs in a row at one mode's period (±0.8 %) and sync width
  (±20 %) start that mode there; a forced mode needs three. The first period comes from the syncs seen, so a sender
  whose clock is off starts straight.
* Line timing: time in ns; every period is cut into the mode's segments scaled by the slant factor. In the picture a
  matched filter (the sum of "below 1350 Hz" over the sync's length) finds each line sync's end; a second-order loop
  pulls the phase (e/2, then e/4) and the period (e/4, then e/16) inside a window of ±max(12 ms, 3 % of the period)
  for the first 8 lines, then ±max(4 ms, 1.25 %); the period change is limited to ±1 % (`slant_ppm`).
* AFC: from the VIS leader, then refined from the sync tones (±350 Hz). `afc_hz` = the receiver's mistuning.
* Quality: 0..100 from the spread of the sync tone (100 clean). A picture is "lost" (`END_LOST`) after 6 s of periods
  without a real line sync - a steady tone near 1200 Hz (+ AFC) where the sync is due; noise, a closed squelch or a
  timing that slipped away do not count, even if the matched filter fires on them. After a picture that lost its syncs
  a new VIS is accepted at once; a VIS header already coming when a picture ends is kept.
* FSK ID (after the picture): 22 ms bits, 1900 Hz = 1 / 2100 Hz = 0, 0x20 0x2A, then (char - 0x20) in 6 bits LSB
  first, 0x01 ends. `fskid` is "" at each picture start and fills while the ID comes (~1-2 s after the picture);
  `fsk_on` is 1 while the module listens (up to 4 s after a picture that ended DONE / LOST; 0 at the ID's end), so an
  app knows when the picture's data is complete.
* `rx_line(dst, w)`: the oldest finished line as RGB565, scaled to `w` (1..320): its number or -1.
* `rx_status2` (44 bytes): state, mode, VIS, how (`HOW_VIS / SYNC / FORCED`), line, lines, tone, pictures, dropped,
  periods since the last sync, AFC, slant, quality, how the last picture ended (`END_DONE / LOST / CUT / RESET`), TX
  state / line / lines / late periods, `fsk_on`, FSK ID. `rx_status` (v1, 16 bytes) still works.
* `rx_hist(out[24])`: a histogram of the tone (1000..2500 Hz, 62.5 Hz bins) since the last call - a tuning scope.
* `CEC_SSTV_HOLD`: while a picture comes in, the module turns the squelch monitor on (unless the user had it on) and
  off after the picture and its FSK ID window (up to 4 s) / `rx_end` / the app's end, so a weak moment does not cut lines. The receiver audio only
  flows while the squelch is open: the VIS itself must open it.
* Cost: about 6 KB of flash, ~650 bytes of `.bss`; in the Dock, not in your app.

## Transmit (needs `CEC_P_TX`)

* `tx_begin2(&cec_sstv_tx_t)`: mode, flags (`CEC_SSTV_TX_PRE`: 800 ms of 1900 / 1500 / 2300 Hz before the VIS, wakes
  squelches and VOX; `CEC_SSTV_TX_FSKID`: the `fskid` call sign after the picture), power, level (1..100 % of full
  scale, 0 = 44 %), f10, memory, the line callback. `tx_begin` (v1) is the same with no options.
* The transmitter is keyed through the TX module's audio path (`tx->audio_begin`, FM, at most 300 s: the time is the
  transmission + 5 s; `tx_ms(mode, flags, fskid)` gives it before sending - the SSTV app refuses over 295 s).
* VIS + picture on the DAC at 19200 Hz with a phase-continuous oscillator (1/12 µs steps). `line(y, px)` fills 320
  RGB565 pixels of output line `y` from the module's main-loop task one line ahead (it may read SPI / disk0); < 0 stops.
* Memory: `CEC_SSTV_TX_MEM` (1280, two lines); PD 50 / PD 90 need `CEC_SSTV_TX_MEM2` (2560, four lines:
  `mode_info` flag `TXMEM2`). Colour modes with chroma per two lines average both lines' chroma.

## Errors

`-1` bad memory (not the app's RAM or too short), `-2` bad mode (or a forced AVT), `-3` busy (RX and TX are
exclusive, or TX already on), `-4` no `CEC_P_TX` / TX not allowed on that frequency / the transmitter refused.

## app_end

Stops the receiver audio input (if this module started it), an SSTV transmission of the app, and the squelch hold.

## Testing

`samples/sstvdemo/test.json` feeds recorded pictures to the emulated receiver (`audio_set_rx` with a WAV) and captures a transmission.
