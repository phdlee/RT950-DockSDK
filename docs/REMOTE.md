# CEC Remote - the web transceiver (work38)

The radio app **CEC Remote** and the CEC RT-950 Manager's page **Remote** make the radio a remote transceiver:
the Manager runs a web server and any PC or smartphone browser in the network gets a web transceiver (frequency, mode, VFO
A / B / C, power, step, squelch, tones, shift, the S-meter, a band scope with waterfall, the memory channels, the receiver audio
and PTT with the browser's microphone). The radio keeps a minimal screen and only moves data; the PC (JSON, the memory list,
the TX audio, the PTT watchdog) and the browser (IMA ADPCM decoding, audio filters, noise gate, recording, the waterfall, the
user interface) do the work.

```
browser (PC / phone)  <-- HTTP / HTTPS + WebSocket /ws -->  Manager (Cec.Core/Remote)  <-- cable, CECRMT1 -->  CEC Remote (radio)
```

Needs Dock 1.7 (UART v2 `cat`) for CAT; the rest runs on Dock 1.6 too (radio v4 for the band scope).

## The cable: CECRMT1

CECRMT1 is PC Audio's CECAUD1 (docs/PC_AUDIO.md: `B` faster link, `F` format, `A` audio frames with CRC-32, `U` receiver audio,
`Q` / `X` bye, `5A 'S'` status, `5A 'a'` receiver audio IMA ADPCM 9600 Hz, `5A 't'` ON AIR state) with another hello and these
additions. Multi-byte values little endian.

| PC -> radio | |
|---|---|
| `CECRMT1\n` | hello: `RMTOK` ver(1) max_baud(4) ring(2) caps(1) max_rate(2) pad(1). caps bit 0 receiver audio, 1 TX allowed (App Settings > CEC Remote > Remote may transmit), 2 CAT (Dock 1.7), 3 band scope (radio v4) |
| `A5 'T'` on(1) | PTT: ON AIR in FM on the selected VFO (its TX frequency, power; `tx->audio_begin`, 300 s max) with the PC's audio frames (`F` rate 8000..16000). The radio plays PC audio only while ON AIR |
| `A5 'C'` f(5) | an FT-817 CAT frame through the Dock's CAT -> `5A 'c'` len(2) reply |
| `A5 'K'` op(1) vfo(1) v(4) | control, never answered (the next state frame shows it) |

| op | v |
|---|---|
| 1 FREQ | rx frequency, 10 Hz units (`vfo_set` CEC_VF_FREQ) |
| 2 MODE | mod (0 FM, 1 AM, 2 DSB, 3 CW, 4 FCW) + sb << 8 (1 USB, 2 LSB) |
| 3 POWER | 0 high, 1 mid, 2 low |
| 4 STEP | step index 0..14 |
| 5 NARROW | 0 / 1 |
| 6 SQL | 0..9 |
| 7 SELECT | (vfo) the selected slot |
| 8 RXTONE / 9 TXTONE | type << 24 \| tone (type 0 none, 1 CTCSS 0.1 Hz, 2 DCS index, 3 DCS inverted) |
| 10 SHIFT | dir << 24 \| offset (10 Hz units) |
| 11 CHMODE | 0 VFO, 1 memory channel |
| 12 CH | absolute channel index (zone x 99 + channel) |
| 13 SCOPE | points << 24 \| step (10 Hz units); 0 = off. The selected VFO is kept in the middle half (centred again when it leaves) |
| 14 MUTE | the radio's own speaker off (1) / on (0) (`audio->rx_direct`) |
| 15 MEMLIST | send the memory channels from index v |
| 0 | keep-alive (the Manager sends it every 2 s; the app leaves live after 8 s without a byte from the PC) |

| radio -> PC | |
|---|---|
| `5A 'V'` len(2) state | every 150 ms, `rstate_t` (174 bytes): ver, cur, rx_vfo, tx, sq_open, rssi_raw (raw / 2 = dBm + 160), s_level, plus, dual, locked, scanning, battery 0..4, ON AIR, GPS fix, refused, flags (bit 0 speaker muted, 1 TX allowed, 2 local PTT), battery 0.1 V (2), TX time left s (2), forecast score (int8, -1 none), nvfo, pad(2), then 3 x 50 bytes per VFO: rx, tx, offset (10 Hz, 4 each), rx_tone, tx_tone (4 each), ch(2), mod, narrow, power, step, dir, ch_mode, rx tone type, tx tone type, sql, cur, zone, sb, name[13], pad[3] |
| `5A 'W'` len(2) row | a band scope row: start (4), step (4, 10 Hz units), n (2), n points (raw RSSI / 2 = dBm + 160; 0 = not measured) |
| `5A 'M'` len(2) ch | a memory channel (30 bytes): index(2), power, r15 (bit 7 DCS, bit 6 narrow), rx, tx (10 Hz, 4 each), rx_tone, tx_tone (raw, 2 each), name[13], pad |
| `5A 'L'` len(2) next(2) | the memory list ends (0xFFFF) |
| `5A 'c'` len(2) reply | CAT answer |

The PC must keep talking: after 8 s without a byte the app leaves live by itself.

## The browser: HTTP + WebSocket

`Cec.Core/Remote/WebRemoteServer.cs` (no HttpListener: no URL ACL, no admin rights): `GET /` the page
(`Cec.Core/Remote/web/index.html`, embedded), `GET /manifest.json`, and `GET /ws?ui=d|m[&pin=code]` the WebSocket. HTTP on the
HTTP port (default 8080) and HTTPS on the HTTPS port (default 8443) with a self-signed certificate the Manager makes once
(`%APPDATA%\CEC RT-950 Manager\remote.pfx`, the PC's name and addresses): browsers give a page the microphone only on HTTPS or on
localhost, so phones use the https address for PTT. A wrong access code gets `{"t":"denied"}` and the socket closes.

Server -> browser (text JSON): `hello` {ver, tx, cat, scope, rxRate, micRate, baud, mobile}; `st` (the state: cur, rxv, tx, sq,
rssi, dbm, s, plus, dual, lock, scan, batt, air, gps, refused, flags, bv, left, prop, v[] {rx, tx, off (Hz), rt, tt, ch, mod, nar,
pw, step, dir, chm, rtt, ttt, sql, zone, sb, name}); `mem` {list: [{i, pw, r15, rx, tx, rt, tt, n}]}; `air` {s}; `cat` {r: hex}.
Binary: `1` + an IMA ADPCM frame (the receiver audio, 9600 Hz, as the radio sent it); `2` + start (4, 10 Hz) + step (4) + points
(a scope row).

Browser -> server (text JSON, `c` = command, `v` = VFO 0..2): `freq` {f Hz}, `mode` {m, sb}, `power` {p}, `step` {s}, `narrow` {n},
`sql` {q}, `select`, `rxtone` / `txtone` {type, tone}, `shift` {dir, off Hz}, `chmode` {on}, `ch` {i}, `scope` {n, step Hz},
`mute` {on}, `mem`, `uplink` {on}, `ptt` {on}, `cat` {hex: 10 hex digits}. Binary `3` + PCM 16 bit LE mono at 16 kHz: the microphone
(only from the browser that holds PTT). PTT: one browser at a time; `{"c":"ptt","on":1}` again every 500 ms while held - the
Manager drops PTT after 1.5 s without it (a lost phone / tab never keeps the radio on the air).

## The web page

One file, no external resources. Desktop: VFO cards left, the frequency (wheel / drag per digit, typed digits + Enter), the
S-meter with peak hold, the band scope and waterfall (click to tune, floor / range), the audio bar (volume, filters wide / voice /
narrow / data, noise gate, record to a .webm file) and the side panel (PTT hold or toggle, Space bar, mic gain, mode / power /
step / squelch / tones / shift / VFO-MR, bands, memories with search). Phone: the frequency (drag sideways = steps, double tap =
keypad), the S-meter, tabs Tune / Scope / Memory / Setup and a fixed bottom bar with mute, a big PTT and the keypad. The layout
follows the screen (and the ⇄ button); the choice is kept in the browser.

Design (work38 b, after the first radio test): an LCD-style display (VFO badge, mode / filter / squelch chips, the frequency
with a glow, a 40-segment S-meter S1..S9+60 with peak hold), a panadapter that is always alive - **AF**: the receiver audio's
spectrum and waterfall (0..4.8 kHz, the browser's analyser, the AF filter shaded) or **RF**: the radio's band scope - a
rotary tuning knob (one detent = one step; drag around it or the wheel), a large PTT with the microphone level.

## Audio without drop-outs (work38 b)

The radio's ADC hands over 2048 samples (213 ms) at a time. The first version kept them in an 8 bit ring of 2048, which a
whole block overran - half of every block was skipped and the web audio broke up several times a second (real radio). Now the
app's ADC callback encodes straight into ready frames (16 x 25 ms, IMA ADPCM from the full 12 bits with the DC removed): less
RAM than the old ring and nothing to do in the tick but send. The radio logs `remote: exit ... RX frames (n lost)`.
The browser plays from a ring (9600 Hz) read by its audio callback: about 340 ms ahead (the bursts), the read speed follows the
fill by at most +-1.2 % (the radio's and the PC's clocks never drift apart), a real gap mutes with a short fade and raises the
target (back down after 20 s without one). The page shows the buffer, its target and the gaps.

## CEC Remote 2 (work39): three receivers, the PC's DSP, FT8 / FT4, satellites

Hello `RMTOK` ver 2; caps bit 4 the Si4732 (bcast), 5 the SSB patch, 6 satellites (sat v3+), 7 FT TX (ftx).

| PC -> radio | |
|---|---|
| `A5 'K'` op 16 RMODE | 0 Transceiver (BK4829), 1 HF Radio, 2 FM Radio (Si4732; receive only, the BK4829 scope stops) |
| op 17 BFREQ | Hz (HF 149 kHz .. 30 MHz, FM 64 .. 108 MHz) |
| op 18 BMODE / 19 BBW / 20 BATT | HF mode 0 AM 1 LSB 2 USB 3 CW; bandwidth index (AM_CHANNEL_FILTER / SSB_MODE); 0 AGC, 1..37 attenuation |
| op 21 SATLIST / 22 FTXSTOP | send the satellites; stop an FT transmission |
| `A5 'L'` seq(2) len(2) crc(4) body | long commands (CRC-32 as audio frames): body[0] 1 = FT TX now: proto, audio Hz (2), dial f10 (4), count, tones (79 / 105) -> `ftx->tx_start`; 2 = satellite tuning: vfo, mod, rx f10 (4), tx f10 (4), sb, narrow (one `vfo_set`) |

| radio -> PC | |
|---|---|
| `5A 'B'` len(2) | the Si4732 state (16 bytes): rmode, mode, bw, att, rssi dBuV, snr, stereo, valid, ssb patch, pad(3), Hz (4) - with every 'V' while a Si4732 receiver runs. 'V' byte 22 = the receiver mode, 23 = FT TX progress + 1 |
| `5A 'Y'` | the observer: lat, lon (1e-6 deg), alt m (int32 x 3) - first of a satellite list |
| `5A 'O'` / `'P'` / `'Q'` | a satellite (cec_sat_t, 160 bytes), its channels (cec_satinfo_t, 56 bytes each), the end (count) |

The Manager (Cec.Core): **RxDsp** - decodes the receiver audio, RNNoise (cecdsp.dll: 9600 -> 48 kHz x5, 480 sample frames, back),
a CW filter (four band-pass biquads, pitch / width), AGC (attack ~2 ms, release ~250 ms, soft limit) and encodes IMA ADPCM again for
the browsers. **FtxEngine** keeps the raw audio with its time (PC clock - the link delay, default 350 ms), cuts each UTC slot and
decodes it with ft8_lib (depth 1..3); **FtxQso** is CEC Digital's sequence (CQ, answer, report, R-report, RR73, 73; ADIF to
`%APPDATA%\CEC RT-950 Manager\remote_ft8.adi`); TX goes to the radio at the slot start as tones (the radio's own FT transmitter, the
selected VFO, the audio offset). **SatTracker** keeps the radio's catalogue, SGP4 (the Dock's satcore in cecdsp.dll) for the map,
the look angles and passes, and tunes the VFO with Doppler like CEC SAT (the receiver moves when it is off by more than FM 2.5 kHz /
SSB-CW 300 Hz; the uplink as published unless "uplink" is on). `GET /world.json` is the Manager's 1:110m land map for the browser.

Browser messages added: `bst`, `dsp`, `fq`, `ft` (slot, ft4, d[]: s, dt, f, m), `fttx`, `sats`, `strack` (g: ground track, sky: the
next pass); commands `rmode`, `bfreq`, `bmode`, `bbw`, `batt`, `dsp` {nr, cw, pitch, width, agc, ftOn, ft4, depth, lat}, `ftcq`,
`ftans` {m, s, slot}, `fttext`, `ftstop`, `ftset` {me, grid, hz, auto}, `sats`, `satsel` {i, ch}, `sattrack` {on, upd}, `satgt`, `obs`.

The page: a receiver switch (TRANSCEIVER / HF RADIO / FM RADIO; the LCD turns amber on the Si4732), HF bands LW .. 10 m with
the broadcast bands and all ham bands (160 .. 10 m, 60 m), FM bands; the panadapter **AUTO** (as the Basic Skin: the RF scope while
the transceiver hears nothing, the AF waterfall while it receives or on the Si4732), a click on the RF scope tunes the VFO there,
a click on the AF waterfall sets the FT TX audio (or the CW pitch); FT8 / FT4 panel (decodes, click to answer, CQ, auto sequence,
dial buttons, TX marker and decode labels on the waterfall); satellites (world map with night, footprint, ground track, list
with AOS countdowns, sky plot of the pass, channel, TRACK + DOPPLER); AUDIO & DSP (NR, AGC, CW filter, browser volume, filters,
gate, record, a compressor so it is never too loud). A phone on http gets PTT but no voice: browsers give the microphone only on
https (the page says so and gives the https address).

