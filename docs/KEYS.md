# Keys in CEC Dock apps - the recommended layout (2026-12-02)

Every app may use the keys its own way, but users move from app to app all day: the same key should do the same kind of thing
everywhere. This is the layout the published CEC apps follow (work18). New apps should follow it unless they have a good
reason not to; then say so in their `manual.json`.

## The layout

| Key | Meaning in every app | Examples |
|---|---|---|
| **EXIT** | Back one level: close the popup / the entry / stop what is sending; on the first screen leave the app. EXIT held = the Dock's forced quit. | SAT QSO: back to the satellite list (out of the app only when the pass alert opened it) |
| **MENU** | OK / do it: open, select, send the picked item, confirm an entry. MENU held: the second action on the item. | Radio: settings / tune the station; Digital: call the picked line; DV Scanner: store the frequency |
| **\*** | The next page / tab / view. \* held: the first page. | Radio: SPEC FT8 CW FAX SSTV TIME LIST MAP; CEC CW: MULTI / SINGLE / RX SET |
| **#** | The screen's option or filter (cycles). # held: its reset / second option. | SW list: the language filter (held: all); DV Scanner: speaker on / off; DSB CW: the step |
| **A/B** | The band or the modulation. | Radio: FM AM LSB USB CW; Digital / CEC CW: the band; RF Hack: the demodulator; DSB CW: DSB / CW |
| **V/M** | Start / stop the screen's work (a decoder, a scan), or its "run" option. | Radio: decoder tabs start / stop, elsewhere mute = band scan; DV Scanner: scan |
| **UP / DOWN, the encoder** | Move in a list, or tune. Where a screen has both, UP / DOWN move in the list and the encoder tunes. | CEC CW (work27): UP / DOWN pick the TX message, the encoder tunes; RX SET tab: UP / DOWN the setting |
| **LEFT / RIGHT** | A value of the selected item (step, speed, a parameter) or a page of a list. | |
| **0-9** | Digits: a frequency - the common entry (work20, `cec/fentry.h`): MHz digits (the point comes after 3 by itself), `*` ends the MHz part (21*5 = 21.5 MHz), then kHz and 10 Hz digits, `#` or MENU sets it with the rest zeros, EXIT drops it, any other key drops it and does its job; a pick (1-9), a TX message. | |
| **PTT** | Transmit (apps that send) - never a menu key. | |
| **SIDE A (PF1)** | work39: **the band switch** of every app that has bands (as the Basic Skin's PF1 = Band Up): press = the next band, held = the previous one where the app has it. A CW keyer app (CEC CW, CW Trainer) keeps both side keys as its paddles. | CEC Radio, CEC SW, CEC FM, CEC Digital, JS8CALL, Wireless Mic: the band; SSTV: the next calling frequency |
| **SIDE B (PF2)** | The Dock's PF key / a CW paddle; apps use it only for keying. | |

## Rules

* **No shortcuts on the arrow keys.** LEFT / RIGHT change a value or a page; they never start, stop, switch modes or open things
  (the Radio app's "RIGHT start, LEFT stop" became V/M; RF Hack's "LEFT demodulator" became A/B).
* **MENU never leaves.** Leaving is EXIT only (CEC SAT's MENU-as-back is gone).
* **Say the keys on screen** - a key bar at the bottom (`MENU SET  * VIEW  # DEC ...`) and the `manual.json` keys list.
* **Digits:** `keys->digit(k)` - the key codes of 0-9 are not in order (RF Hack read 7 as 1).
* **Frequency entry:** use `cec_fentry_t` (`cec/fentry.h`, in `cec_sdk.h`): `cec_fe_begin` on the first digit, `cec_fe_key` for every
  key while `cec_fe_active`, `cec_fe_text` to show it (`145.5--`); the Dock's main screen and Basic Skin's watch cards follow the same rule.
* A key that does nothing on a screen does nothing (no beep storms, no surprise actions).

## Drawing without flicker (work18)

A screen flickers when a part is first erased and then painted again on the LCD, so the eye sees the blank in between.

* **Never repaint the whole screen for a small change** (a blinking cursor, a clock): redraw only that part (the Multitap note
  redrew its whole box twice a second for the cursor).
* **Paint each band once with its final content:** `gfx->canvas_open(x0, x1, y0, y1, bg)` -> draw everything of that band ->
  `gfx->canvas_flush()`. Two drawings that share a band (a map and the text beside it) go into the same canvas pass (CEC SAT
  cleared the info column with the sky map and drew the text only on the next tick).
* **Text over its own background:** `gfx->text(..., bg, fg)` paints the glyph cells; clear only what the old text had beyond the
  new one.
* Popups (12 KB / 1 KB RAM) have no canvas of their own: draw small parts directly, the same way.
