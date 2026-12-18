# Rust Dock apps (.cpk)

How to build a **Rust** Dock package for the RT-950 Pro. The kit’s samples and `new_package` are C-first; Rust uses the **same** slot, crt0, `app.ld`, `mkcpk`, and `docktest` — only the app body is a `staticlib`.

This path was proven on the emulator with a small hello app (864 B `.text`, `docktest` passed) and with a larger UI port. The kit has no Rust sample: build yours from the layout below. An app must stay under the **108 KB** slot.

## When to use Rust

- You already have `no_std` UI code (e.g. Ferrite `Panel` / `View`) and want that draw path on Dock.
- Prefer C (`samples/hello`, `new_package`) for new greenfield Dock apps — smaller toolchain friction, MCP templates.

## Hard limits (same as C)

| Resource | Limit | Notes |
|---|---|---|
| App slot (`.text`+`.rodata`+`.data` image) | **108 KB** (`CDK_APP_SIZE`) | `arm-none-eabi-size` on `build/main.elf`; overflow = link error |
| Stack | **~4 KB** | No large arrays / band buffers on the stack |
| App RAM (`.data`+`.bss`) | **30 KB** at `0x20001E00` | LCD canvas tail; keep BSS modest |
| Callbacks | **&lt; 50 ms**, no block | `key` / `tick` / `exit` |
| Heap | **none** | `#![no_std]`, `panic = "abort"`, no alloc |

Do **not** change the SDK, firmware, or emulator to hide a size/stack bug — fix the package.

## Toolchain

```
target:     thumbv7em-none-eabihf
CPU flags:  -C target-cpu=cortex-m4   (+ hard-float matching C: -mfloat-abi=hard -mfpu=fpv4-sp-d16)
link:       Arm GNU arm-none-eabi-gcc + sdk/link/app.ld  (not rustc as the final linker)
```

`cargo` and the Arm toolchain's `bin` folder must be on the PATH.

Cargo needs `core` for `no_std` (nightly or `-Zbuild-std=core` as in the Ferrite dock Makefile). Release profile that fits:

```toml
[lib]
crate-type = ["staticlib"]

[profile.release]
opt-level = "z"
lto = true
codegen-units = 1
panic = "abort"
debug = false
```

`.cargo/config.toml`:

```toml
[build]
target = "thumbv7em-none-eabihf"

[target.thumbv7em-none-eabihf]
rustflags = [
  "-C", "target-cpu=cortex-m4",
  "-C", "link-arg=-nostartfiles",
]
```

## Layout (proven hello)

```
my-rust-app/
  Cargo.toml
  .cargo/config.toml
  shim.c                 # dk_log bridge (Rust cannot call C varargs portably)
  package.json
  icon.txt
  test.json
  Makefile               # cargo → .a → gcc link crt0+dklib+shim → mkcpk
  src/
    lib.rs               # dock_main + callbacks
    ffi.rs               # #[repr(C)] Dock / gfx / CecAppCb
    dock_panel.rs        # optional: Panel → gfx.lcd_window / push
```

### Entry

`sdk/lib/crt0.c` copies `.data`, clears `.bss`, then calls:

```rust
#[no_mangle]
pub extern "C" fn dock_main(_entry: i32) -> *const CecAppCb {
    unsafe {
        dk_modules();
        rust_log(b"myapp: on\0".as_ptr());
        // draw once if needed
    }
    &CB   // static CecAppCb { key, tick, exit, event }
}
```

Return a **stable** `cec_app_cb_t` (static). Log with NUL-terminated C strings via `shim.c`:

```c
#include "cec_sdk.h"
void rust_log(const char *msg) {
    if (msg) dk_log("%s", msg);
}
```

### Link (Makefile pattern)

1. `cargo build --release --target thumbv7em-none-eabihf` → `lib….a`
2. Compile `sdk/lib/crt0.c`, `sdk/lib/dklib.c`, `shim.c` with the same `CFLAGS` as C apps (`-DCDK_KIND_BUILD=0`).
3. Link with `arm-none-eabi-gcc` … `-T sdk/link/app.ld -nostdlib -nostartfiles -Wl,--gc-sections -lgcc`
4. `objcopy -O binary` → `mkcpk.py package.json build/….cpk`
5. `docktest.py test.json`

`--gc-sections` is required so unused Rust/compiler_builtins symbols drop out.

**Makefile tip:** if the `.a` rule only lists `dock-app` sources, changing a dependency crate will not rebuild. Touch the lib sources or run `cargo build` explicitly after UI crate edits.

### Drawing

Prefer Dock `gfx` through a thin `Panel` (Ferrite-style), not inventing LCD APIs:

- Ferrite `Panel::window` is **inclusive** end; Dock `lcd_window` is **exclusive** end → pass `x1 + 1`, `y1 + 1`.
- `push` → `lcd_push_color`; `push_buf` → `lcd_push`.
- Full-screen clear: `window(0,0,239,319)` + `push(color, 240*320)`.

### Test

```json
[
  {"install": "build/rusthello.cpk"},
  {"run": "Your Name", "entry": 0, "seconds": 2},
  {"expect_running": true},
  {"expect_log": "myapp: on"},
  {"screenshot": "build/shots/home.png"},
  {"press": "EXIT"},
  {"expect_log": "myapp: bye"},
  {"expect_stack_free_min": 256}
]
```

Healthy start log includes `[dock] start Your Name/0` then your `rust_log` line. If CAT dies with no `[dock] start`, load/start failed before `dock_main`. If you see `[dock] start` but no app log, you likely faulted inside `dock_main` / first draw (often **stack**).

## Size tactics (from Ferrite Dock experiments)

Full Ferrite `App` + all fonts/screens will not fit in 108 KB. What worked / what bit:

1. **One screen family per `.cpk`**  
   Feature-gate (`dock`, `dock-status`, `dock-quick`) so Home / Status / Quick are separate packages. Slim `each!` / `nav::enter` under `dock` so unused screens do not instantiate.

2. **Fonts: one UI face + one digit face**  
   e.g. keep real `UI_12` + `DIG_28` bitmaps; alias every other `Font4` name to those. Extra faces (bold/small digits) cost kilobytes of `.rodata` and blow the slot.

3. **Do not put canvas bands on the Dock stack**  
   Ferrite `BAND_PX` is 1920×`u16` ≈ **3.75 KB** on the stack (`band_out` / `band_over` / `fresh`). That alone exhausts the ~4 KB Dock stack and hangs the radio (no reliable app log). Under a Dock feature, keep band/mask/rec buffers in **BSS** (static), or avoid banding and draw direct for tiny demos.

4. **Cut navigations that pull settings menus**  
   Home keys that open Quick / Advanced / qmenu / hold-digit menus pull `groups::change` + `SETTINGS` (~8 KB+). Under `dock`, stub or `cfg` out those arms and qmenu’s `groups::change` paths so `--gc-sections` can drop them.

5. **Tiny channel store**  
   Prefer a few static channels (`Table`) over Sample/large tables.

6. **Prove size early**  
   `arm-none-eabi-size build/main.elf` and `nm -S --size-sort`. If `.text` will not fit `SLOT`, cut fonts/screens before debugging UI.

7. **Image size vs crash**  
   A 96 KB padded hello (LZ4 or plain) still starts on the emulator — large images are OK. Hard hangs without `[dock] start` / CAT often mean **stack overflow or fault in first paint**, not “cpk too big” by itself.

## Agent workflow (Rust)

1. Still call `docs_read SDK_GUIDE` and `api_search` / `api_header` for Dock C ABI — never invent `dk` / `gfx` members.
2. Read this file (`docs_read RUST` once MCP indexes it, or open `MCP/RUST.md`).
3. Create the files of the layout above; keep `shim.c` and the `app.ld` link line.
4. `dk_log` / `rust_log` every state `test.json` must see; `build` → `test` → screenshot.
5. Same rules as C: no malloc, fast callbacks, rare flash writes, permissions in `package.json`.

## References

| Path | Role |
|---|---|
| `sdk/lib/crt0.c`, `sdk/lib/dklib.c` | Start-up + Dock pointer |
| `sdk/link/app.ld` | 108 KB SLOT + WRAM window |
| `sdk/tools/mkcpk.py`, `sdk/tools/docktest.py` | Package + emulator test |
| `docs/TESTING.md`, `docs/PACKAGE_FORMAT.md` | C-side testing / cpk layout |
| `MCP/AGENTS.md` | Agent rules (C-first; this file for Rust) |
