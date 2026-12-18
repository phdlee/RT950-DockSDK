# PC Audio - the cable audio protocol CECAUD1 (work37)

The app **PC Audio** makes the radio a sound card of the PC over the programming cable: the PC streams audio
the radio plays on its speaker or sends ON AIR, and the radio streams its receiver audio back. The CEC RT-950 Manager's page
**PC Audio** is the PC side; the protocol is kept
general so other PC programs (or a Bluetooth bridge) can speak it too.

## Link

The app opens the cable UART (`perms: uart`) at 115200 Bd; the Dock's CAT pauses on the cable until the app ends, but CAT frames
can still go through the link (`A5 'C'`, below). The Manager's PC Audio page puts them on a TCP port (default 127.0.0.1:4532,
`Cec.Core/Audio/CatTcpBridge.cs`). Each connection is told apart by its first byte: hamlib's rigctld text protocol (WSJT-X,
JTDX, fldigi, logging programs: rig "Hamlib NET rigctl", server 127.0.0.1:4532, PTT method CAT - `T 1` keys ON AIR with the
PC's audio) or raw FT-817 frames. The Manager turns rigctld commands into FT-817 frames. The Dock's CAT tunes only from its main screen, so the app
does the sets itself (frequency 0x01, mode 0x07, VFO A/B 0x81 through `radio->vfo_set`; perm `radio`) and passes the rest to
the Dock (`uart->cat`). Like PC Monitor, the PC
can switch to 230400 / 460800 / 921600 after the hello. Multi-byte values are little endian.

## PC -> radio

| bytes | meaning |
|---|---|
| `CECAUD1\n` | hello. Answer (16 bytes): `AUDOK` ver(1) max_baud(4) ring(2, samples) caps(1) max_rate(2) pad(1). caps bit 0: receiver audio available; bit 1: the user allows ON AIR from the PC |
| `A5 'B'` baud(4) | faster link: answered `5A 'b'` baud(4) at the old speed, then the radio switches; a hello must follow within 1.5 s at the new speed, else the radio goes back to 115200 |
| `A5 'F'` rate(2) codec(1) | the stream format: 8000..32000 Hz; codec 0 = PCM unsigned 8 bit, 1 = IMA ADPCM 4 bit. Answer `5A 'f'` rate(2) codec(1); the player restarts |
| `A5 'A'` seq(2) len(2) crc(4) payload | one audio frame, len <= 516, crc = CRC-32 (IEEE) of the payload. IMA ADPCM payload: predictor int16, step index (1 byte), then the codes, low nibble first (2 samples a byte). Each frame carries its own predictor: a lost or damaged frame is a short gap, never sent again |
| `A5 'U'` on(1) | the radio's receiver audio to the PC on / off |
| `A5 'T'` on(1) | ON AIR on / off (FM on the radio's selected VFO); refused unless the user set App Settings > PC Audio > PC may key ON AIR |
| `A5 'C'` f(5) | work38 (PC Audio 1.1, Dock 1.7): one FT-817 CAT frame for the Dock's CAT (UART v2 `cat`); answered `5A 'c'` len(2) reply. The PC keeps tuning / reading the radio while PC Audio runs. Hello caps bit 2 = available |
| `A5 'Q'` | the PC disconnects (the radio shows its waiting screen) |
| `A5 'X'` | quit the app; the Dock's CAT is back on the cable |

## radio -> PC

| bytes | meaning |
|---|---|
| `5A 'S'` fill(2) ring(2) under(2) bad(2) flags(1) vol(1) | status every 250 ms: samples buffered, the ring size, buffer underruns, damaged frames; flags bit 0 ON AIR, 1 muted, 2 receiver audio on, 3 ON AIR from the PC allowed |
| `5A 'a'` seq(2) len(2) payload | a receiver audio frame, IMA ADPCM as above, 9600 Hz (240 samples = 25 ms) |
| `5A 't'` state(1) | ON AIR: 0 off, 1 on, 2 refused (not allowed), 3 failed (TX band limits / busy / time-out) |
| `5A 'E'` key(1) | a key pressed on the radio (reserved) |
| `5A 'q'` | the operator left (EXIT): the PC stops sending and goes back to 115200 |
| `5A 'c'` len(2) reply | the CAT answer of an `A5 'C'` frame (FT-817: 1..5 bytes, 0xDB reads n + 3) |

Answers can arrive between status frames: look for the answer's two lead bytes in the stream.

## Timing and clocks

* Send 20 ms frames in real time. The radio buffers about 120 ms before it plays, then follows the PC's clock: a sample in 32 is
  dropped while the buffer holds more than twice that, repeated while it holds less than half. An empty buffer counts an
  underrun and buffers again.
* Bytes a second at 20 ms frames: IMA ADPCM `rate / 2 + 650`, PCM 8 bit `rate + 650`. 16 kHz ADPCM (8.6 KB/s) fits 115200 Bd;
  24 and 32 kHz need 230400 Bd and up.
* ON AIR uses `tx->audio_begin` (max 300 s per transmission, the radio's TX band limits, power and time-out); the level is the
  app setting "ON AIR level".
