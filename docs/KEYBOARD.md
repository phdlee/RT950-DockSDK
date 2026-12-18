# Keyboard apps: why they are their own kind (CPK_KIND_INPUT)

**Question (plan1.txt):** can a keyboard (text input) app be a resident app, or does it need a new kind?

**Answer: a new kind, `input`.** Checked against what a keyboard has to do:

| need | resident (service) | input kind |
|---|---|---|
| run while ANY app runs, and while a service runs (e.g. the voice recorder) | only one resident at a time: a keyboard would switch the recorder off | own slot (0x080FC800, 12 KB) + RAM (1 KB): skin + resident + keyboard + app together |
| get every key while it is open | a resident only gets main / radio screen hotkeys | the Dock routes every key to it between `dk->text_input` and the end |
| draw over the app's screen and give it back | not part of the resident contract | `begin` draws, the app gets `CEC_AE_INPUT_DONE` and redraws |
| the app must not run underneath (keys / drawing) | - | the app's `tick` / `key` pause while the keyboard is open |
| work without any keyboard installed | - | the Dock's built-in multi-tap editor takes over |

So: an app asks for text with

```c
static char buf[24]; static cec_input_req_t req = { "Call sign", buf, sizeof buf, CEC_TI_UPPER };
dk->text_input(&req);                 /* returns at once; later: event(CEC_AE_INPUT_DONE, ok) */
```

and the user's chosen keyboard package (System Settings, Apps: MENU on a keyboard package activates it) or the
built-in editor collects it. A keyboard package returns `cec_input_cb_t { begin, key, tick, exit }`; `key()` returns
0 (go on), 1 (done: copy the text to `req->buf`), -1 (cancelled). Sample: `samples/keypadkbd` (letter grid with
the encoder). Rotary-encoder, keypad-only, sticky-modifier and two-key matrix keyboards are all the same contract.
