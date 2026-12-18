# The event bus (Dock 4)

The Dock **broadcasts events**: its always-running services (GPS, clock, the alert service, battery, packages, main mode,
transmitter) and resident packages post them; every component - app, skin, resident, keyboard / popup - reads the ones
it needs and simply skips the others. Nobody subscribes, nothing is lost by ignoring.

Example: the alert service sees with GPS that the nearest repeater changed. Before Dock 4 it could only show a status-bar
text. Now it also posts `CEC_BUS_RPT_AREA`; the main skin may show the repeater on its screen or tune the VFO to it, a
logging resident may write it down, an app that does not care never looks.

```c
cec_bus_ev_t e;
while (dk->bus_poll(&e)) {                  /* every event posted since your last call (or since your component started) */
    if (e.id == CEC_BUS_RPT_AREA) { ... }   /* use what you need ... */
}                                           /* ... the rest is skipped */
```

## API (`cec_dock.h`, `dk->version >= 4`)

| call | what |
|---|---|
| `bool dk->bus_poll(cec_bus_ev_t *e)` | the next event for the calling component; `false` = none. Each component has its own read position; a component that starts sees only events posted after its start. |
| `bool dk->bus_last(uint16_t id, cec_bus_ev_t *e)` | the newest event with this id, also from before you started = the current state ("which repeater is near now", "GPS fix?"). `a`, `b` always; `data` as described below. |
| `int dk->bus_post(id, a, b, data, len)` | **resident packages only**, `id >= CEC_BUS_USER` (0x100..0xFFFF), `len <= 28`: 0 ok, -1 bad id / length, -4 the caller is not a resident. |
| app callback `event(CEC_AE_BUS, id)` | the foreground app is told right after a post (main loop, not an interrupt); call `bus_poll` there. Skins and residents poll from `tick`. |

`cec_bus_ev_t` (64 bytes): `seq` (running number - a gap means you missed events: the ring keeps the last 8), `id`,
`len`, `src` (0 Dock, 1 resident), `a`, `b`, `ms` (`dk->millis()` when posted), `from` (the posting package, "" = Dock),
`data[28]` (text or one of the structs below).

**Event = notice, the state is read where it lives** (since 2026-11-27, to save the Dock's RAM). The ring keeps `id`, `a`, `b`,
`ms`, `src` of the last 8 events, but `data` only of the **2 newest events that carry data**. An older event comes back with
`len = 0` and empty `data` - except `CEC_BUS_RPT_AREA` and `CEC_BUS_PLACE` (rebuilt from `repeaters.db` / `places.db` by the
index in `a`) and the newest `CEC_BUS_ALERT` / `CEC_BUS_SAT_PASS` (kept). So: poll often (skins and residents in every `tick`),
and when `len` is 0, take the state from its owner: GPS (`gps` module), clock, battery (`sys`), main mode and TX (`radio`), the
package list, the APRS heard list (`b` of `CEC_BUS_STATION` is its index). The API and `cec_bus_ev_t` are unchanged.
RAM of the bus: 425 B (was 692 B).

Check `dk->version >= 4` before you call (older Docks do not have the members).

## Events of the Dock

| id | when | a | b | data |
|---|---|---|---|---|
| `CEC_BUS_GPS_FIX` 1 | the GPS got / lost its fix | 1 fix, 0 lost | satellites | - |
| `CEC_BUS_MINUTE` 2 | every new minute once the time is known (GPS) | unix time (UTC) | hh * 100 + mm (UTC) | - |
| `CEC_BUS_BATTERY` 3 | the battery level changed | 0..4 (4 full) | raw ADC | - |
| `CEC_BUS_ALERT` 4 | the status-bar alert text changed (satellite, repeater, station, place) | RGB565 colour | 1 = it beeps | text, "" = cleared |
| `CEC_BUS_SAT_PASS` 5 | not posted since work7 (Dock 2026-12-09): the Dock's own satellite pass alert is gone (apps compute passes) | - | - | - |
| `CEC_BUS_RPT_AREA` 6 | the nearest repeater in range changed (GPS + disk0 `repeaters.db`, also with the alert off, every 30 s) | repeaters.db index, -1 = none | distance m | `cec_bus_rpt_t` { name, rx_f10, tx_f10, rx_tone, tx_tone } |
| `CEC_BUS_STATION` 7 | an APRS station came near (Location, Time & Alerts > Station Near) | distance m | index in the heard list | call |
| `CEC_BUS_PLACE` 8 | a place of `places.db` is near | places.db index | distance m | name |
| `CEC_BUS_PKG` 9 | packages changed | 0 installed / rescanned, 1 deleted, 2 activated, 3 switched off | pool index / kind | name |
| `CEC_BUS_MODE` 10 | the main mode changed | 0 FM, 1 AM, 2 DSB, 3 CW | slot | - |
| `CEC_BUS_TX` 11 | transmission started / ended | 1 / 0 | slot | - |
| `CEC_BUS_BAND_PICK` 13 | PF1 held + the dial picks a band (work9): not tuned yet; PF1 released = the slot goes to it (then `CEC_BUS_BAND`) | band index, -1 = the pick ended | slot | band name |
| `CEC_BUS_BAND` 12 | Band Up / Band Down (key functions) changed a slot's band (Dock 2026-12-08, work5) | band index | slot | band name ("17m", "FM", "Air", "2m", "135cm"; work6 band plan) |

Tones in `cec_bus_rpt_t` are coded like `cec_rpt_t`: CTCSS in 0.1 Hz, DCS `0x8000 | code`.
Every post is also written to the log (`[dock] bus <id> a=.. b=..`), so tests can wait for it.

## Examples

**A skin that shows the repeater area and offers to tune it** (skin tick):

```c
static cec_bus_rpt_t s_rpt; static bool s_have;
static void tick(void)
{
    cec_bus_ev_t e;
    if (dk->version < 4) return;
    while (dk->bus_poll(&e)) {
        if (e.id == CEC_BUS_RPT_AREA) {
            s_have = e.a >= 0;
            memcpy(&s_rpt, e.data, sizeof s_rpt);
            redraw_info_line();                         /* "RPT Namsan 3 km" */
        } else if (e.id == CEC_BUS_GPS_FIX && !e.a) {
            s_have = false; redraw_info_line();
        }
    }
}
/* on a key: tune the main slot to it (perms "radio"), like repeater mode does */
static void tune_repeater(void)
{
    cec_vfo_cfg_t c; int v = skin_main_slot();
    if (!s_have || radio->vfo_get(v, &c)) return;
    c.rx_f10 = s_rpt.rx_f10;
    c.offset_f10 = s_rpt.tx_f10 > s_rpt.rx_f10 ? s_rpt.tx_f10 - s_rpt.rx_f10 : s_rpt.rx_f10 - s_rpt.tx_f10;
    c.dir = s_rpt.tx_f10 == s_rpt.rx_f10 ? 0 : s_rpt.tx_f10 > s_rpt.rx_f10 ? 1 : 2;
    radio->vfo_set(v, &c, CEC_VF_FREQ | CEC_VF_OFFSET | CEC_VF_DIR);
}
```

At start, ask for the state instead of waiting for the next change:

```c
cec_bus_ev_t e;
if (dk->bus_last(CEC_BUS_RPT_AREA, &e) && e.a >= 0) memcpy(&s_rpt, e.data, sizeof s_rpt), s_have = true;
```

**An app that reacts to the clock** (`event` callback):

```c
static void on_event(uint32_t ev, uint32_t arg)
{
    if (ev != CEC_AE_BUS) return;
    cec_bus_ev_t e;
    while (dk->bus_poll(&e))
        if (e.id == CEC_BUS_MINUTE && e.b % 100 == 0) dk_log("full hour %ld UTC", (long)(e.b / 100));
}
```

**A resident that posts its own event** (ids from 0x100; take them from a hash of your package name so two packages do
not collide, and document them in your package description):

```c
#define EV_NET_START  (CEC_BUS_USER + 0x2A0)    /* "Net Control" package */
dk->bus_post(EV_NET_START, 1, 0, "KR NET 21h", 11);
```

Rules: read in `tick` / `event` and return fast; do not post in a loop (the ring keeps 8 events, every component shares
it); a skin must not change the radio on an event without the user's setting or key press.
