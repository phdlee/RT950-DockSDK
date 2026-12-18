# Rules for apps that transmit

An app that transmits can disturb other people and break the law. Read this before you use module `tx`, `ftx`, `wspr`, `sstv`,
`aprs`, `probe` or `decode->qso_*`.

1. **Only after the user pressed a key for it.** Never at the start of the app, from a timer, or because something was received. A mode
   that repeats (a beacon, CQ calls) is switched on by the user, shows that it is on, and ends with EXIT.
2. **Permission**: `"perms": ["tx"]` in package.json. Without it the calls are refused.
3. **Ask the radio**: `radio->tx_allowed(f10)` before you offer TX on a frequency. The airband is receive only; the user's TX ranges (set
   in the Manager) are checked by the Dock. A refused call is an answer to show to the user - never look for a way around it.
4. **Always an end**: give `tx->audio_begin` the shortest `max_seconds` that fits; stop in `exit()` and on EXIT / PTT. The Dock ends what an
   app leaves running, but do not count on it.
5. **Show it**: while transmitting the screen says so, with the frequency.
6. **Power**: start with the low step. Long carriers heat the radio.
7. **Identification, band, mode and licence** are the user's responsibility; an app that knows the call sign (`gps->my_call`) sends it where
   the mode has a place for it. Say in `description` and `manual.json` which licence the app needs.
8. **First test into a dummy load**, or in the emulator: it never radiates (`"led_red_tx"` in `emulator_status` shows TX, the tool
   `audio_tx` captures the sent audio).
