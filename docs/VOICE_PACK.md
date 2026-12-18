# Voice packs: the radio's spoken languages

The RT-950 Pro speaks 60 short prompts (digits, "lock", "scanning begin", "confirm" ...) when Display & Sound > Voice is on. It
holds **two languages**; Display & Sound > Language picks one. From the factory they are English (option 1 of the menu) and
Chinese (option 2). A **voice pack** (`.cvp`) replaces one of them with any language - the Language menu then shows the
pack's name. The CEC RT-950 Manager installs packs (page **Voice**), **always backs up the whole voice area first** (a new
backup each time, also when older ones exist; the backup includes the language names and whether each is the factory
voice) and restores backups.

Samples: `languagepack/ko.cvp` (Korean, made offline with the Windows voice "Heami") and `languagepack/ja.cvp`
(Japanese, Google TTS); their texts are `languagepack/ko.json`, `languagepack/ja.json`.

## Make a pack for a new language (what an AI agent does for "make a Thai voice pack")

1. `python -I sdk/tools/mkvoice.py prompts` (MCP: `voice_prompts`) - the 60 prompts: key, English text, note.
2. `python -I sdk/tools/mkvoice.py template th` (MCP: `voice_template th`) - writes `voice/th.json` with every key and
   the English text.
3. Translate every text into short, natural words of the language (radio style: "scanning begin" -> "start scan").
   Keep letter abbreviations spelled out letter by letter (C T C S S, D C S, A N I) the way the language says letters.
   Numbers: the words for 0..9, 10, 20 ... 90, 100 (the radio puts them together itself).
   Fill `"name"` (ASCII, at most 15 characters: shown in the radio's Language menu, e.g. "Thai"), `"native"` (the
   language's own name, UTF-8) and choose the engine:
   * `"engine": "sapi"` - a Windows voice, offline. `"voice"`: part of the voice name or the culture ("Heami", "th-TH").
     Windows Settings > Time & language > Speech adds voices.
   * `"engine": "gtts"` - Google Translate TTS (online, `pip install gTTS`; only the prompt texts are sent).
     `"gtts_lang"` if Google's code differs from `"lang"`.
   * Optional: `"rate"` (SAPI speed -10..10), `"gain_db"`.
4. `python -I sdk/tools/mkvoice.py build voice/th.json -o th.cvp` (MCP: `voice_build`).
5. `python -I sdk/tools/mkvoice.py info th.cvp` and `play th.cvp -o th_wav` (MCP: `voice_info`, `voice_play`) - listen
   to the WAV files: they are exactly what the radio plays.
6. The user installs `th.cvp` with the Manager: Voice > Open a voice pack > Replace Language 1 or 2 > Install.

**Recorded voices** instead of TTS: name the files `00_zero.wav` ... `59_menu.wav` (index + key of `prompts`) and run
`python -I sdk/tools/mkvoice.py wavs DIR -o my.cvp --lang xx --name "My voice" --native "..."`. Any sample rate, mono
or stereo; each clip is trimmed and normalised.

## Make a pack in the Manager (no Python)

Manager 0.5, page **Voice > Make a voice pack**: 10 languages with the 60 texts filled in (English, Korean, Japanese, Chinese,
Spanish, French, German, Russian, Portuguese, Italian), editable; a Windows voice (System.Speech, offline; Settings > Time &
language > Speech adds languages) speaks them, the same conversion as `mkvoice.py` (identical output for the same voice)
makes the `.cvp`, then Install. Code: CECRT950ProManager `Cec.Core/Memory/VoiceMaker.cs`.

Install order (2026-11-27 fix): the Manager moves the cable to 115200 (CAT 13131 <- 0x50) *before* 0x56; Docks before
2026-11-27 switched the speed on 0x56 itself, so with a CAT speed below 115200 the next command went unanswered (the
"serial" error right after the backup read). Both sides are fixed.

## Limits

* The radio plays 7937 Hz, 4-bit ADPCM (`drivers/voice/voice.c`): about 4 KB per second of speech.
* Both languages share about **447 KB** (about 112 s). The factory English takes 61 s, Chinese 54 s; Korean 39 s,
  Japanese 58 s. The Manager refuses a pack that does not fit next to the other language - use shorter words.
* One prompt at most 10 s. Keep them short: 0.3 s for a digit, about 1 s for a phrase.
* The shared sounds (key beeps, the start-up melody, the "eleven" .. "nineteen" of the factory English) are not part of
  a pack and never change.

## Files

**`.cvp`** (voice pack): `"CVP1"`, u16 version 1, u16 count 60, name[16] (ASCII), code[8], native[24] (UTF-8), u32 rate
(7937), u32 data bytes, u32 length[60], the ADPCM clips one after another, u32 CRC-32 of everything before.

**`.cvb`** (voice backup, Manager): `"CVB1"`, u32 JSON length, JSON { taken, start, length, languages [ { option, name,
code, native, stock } ] }, the voice area 0x200000..0x270FFF, u32 CRC-32.

**In the radio** (SPI flash): index `0x200000 + 8 * (id - 0x10)` = { u32 length, u32 offset from 0x180000 }; ids 0x10..0x4B
= menu option 2 (factory Chinese), ids 0x4C..0x87 = option 1 (factory English), shared sounds from 0x88. Language header at
`0x200700` (128 bytes, `voice_hdr_t` in the firmware's `voice.h`): "CVOX", version, size, `replaced` bits (bit n =
option n+1 is a pack, not the factory voice), ASCII names, codes, native names, CRC-32 of each language's clips, CRC-32
of the header. Blank (0xFF) = both factory voices. The firmware reads it for the Language menu and the About screen
("Voice: Korean* / Chinese", * = replaced). The Manager unlocks the voice area for one data session with CAT 13131 <- 0x56.

## Extra prompts of the Dock (work14, ids fixed in work15)

The radio's shared sounds are ids **0x88..0x9C**: 0x91 and up are the **key beeps** (`key_beep(n)` plays 0x91 + n) and 0x9A /
0x9B are long clips whose data lies past 0x271000. The Dock's own extra prompts are **0x9D..0x9F** in the same voice index
(0x200000 + 8 * (id - 0x10) = {u32 length, u32 offset from 0x180000}). They are not part of a pack: they go into free, unused
space of the voice area with `sdk/tools/voxextra.py` (the radio on CAT; the whole area is backed up first). An id whose index
entry is in use is refused - on 2026-12-01 "Satellite pass" was first written as 0x91 and replaced the key beep (repaired from
the backup).

| id | text | used by |
|---|---|---|
| 0x9D | "Satellite pass." | the satellite reservation card (Voice on); without it the card beeps |
| 0x9E | (spare) | - |
| 0x9F | (spare) | - |

```
python -I sdk/tools/voxextra.py COM55 report                      clips, free gaps, the extra prompts
python -I sdk/tools/voxextra.py COM55 add --id 0x9D --text "Satellite pass." [--voice Zira]
python -I sdk/tools/voxextra.py COM55 remove --id 0x9D
```
A clip of about 1 s is 4.4 KB (4-bit ADPCM at 7937 Hz). Installing a voice pack later may reuse that space: run `add` again.
The firmware checks the entry (length <= 40 KB, inside 0x200800..0x300000) before it plays it (`voice_extra()`).
