# BBQ20KBD QMK port

A QMK firmware port of this project for the **Solder Party BBQ20KBD**
board: the BlackBerry Q20 (Classic) keyboard module with its PAT9125EL
optical trackpad, on an RP2040 breakout.

The original Pico SDK firmware, including the I2C-slave "puppet" interface
and its register protocol, lives upstream at
[solderparty/i2c_puppet](https://github.com/solderparty/i2c_puppet). This
repository contains only the QMK port, for USB-only users who want QMK
keymaps, layers and [VIA](https://usevia.app) remapping.

## Contents

```
qmk/
├── dbuild.sh                     Docker build entry point
├── README.md                     this file
└── keyboards/handwired/bbq20kbd/ the QMK keyboard (canonical copy)
    ├── keyboard.json             matrix pins, features, LAYOUT (40 keys)
    ├── rules.mk                  custom matrix + custom pointing driver
    ├── config.h                  I2C, trackpad pins, backlight PWM, knobs
    ├── halconf.h / mcuconf.h     enable I2C1 + PWM4 (ChibiOS)
    ├── bbq20kbd.h/.c             PAT9125EL driver, gestures, click key
    ├── matrix.c                  7x6 membrane scan + GP10 button
    ├── backlight_timeout.h/.c    testable timeout predicate + dim-level helper
    ├── keymaps/default/          stock-firmware-equivalent keymap
    ├── keymaps/via/              same keymap, VIA-enabled
    └── via-definitions/
        ├── bbq20kbd_via.json     VIA keyboard definition (the deliverable
        │                         that defines the board's shape)
        └── bbq20kbd_kle.json     KLE source for the VIA definition
```

## Building

Everything needed is containerized; from the repo root on WSL or macOS:

    bash qmk/dbuild.sh

That builds `handwired/bbq20kbd:default` and `:via`, and drops the
artifacts into `build/qmk/`:

| File | Keymap |
| ---- | ------ |
| `handwired_bbq20kbd_default.uf2` | default |
| `handwired_bbq20kbd_via.uf2` | VIA-enabled |

The script keeps a shallow clone of `qmk_firmware` at `~/qmk_firmware`
and syncs `qmk/keyboards/handwired/bbq20kbd` into it, so **this repo
stays the source of truth** — edit files here and rerun the script.
Docker provides the ARM toolchain, so a native QMK CLI install is not
needed. On a non-TTY macOS shell the script's `TTY=()` expansion can
fail under `set -u`; run it from a terminal/pty or fix that expansion
before using it unattended.
Custom targets work too, e.g.:

    ./qmk/dbuild.sh handwired/bbq20kbd:via

Alternative routes if you prefer a native environment:

* QMK CLI: `qmk compile -kb handwired/bbq20kbd -km via` (needs the
  keyboard copied into your `qmk_firmware` checkout first).
* GitHub Actions: enable the default QMK workflow in your
  `qmk_firmware` fork and add `handwired/bbq20kbd:via` to the build
  matrix.

## Flashing

Hold **BOOTSEL** while plugging the board in, or double-tap any key
(the double-tap-to-bootloader behavior is enabled), then copy the
`.uf2` to the `RPI-RP2` drive that appears.

## VIA (web remapping)

1. Flash `handwired_bbq20kbd_via.uf2`.
2. Open [usevia.app](https://usevia.app).
3. Once: Settings -> enable *Show Design tab*.
4. Design tab -> load
   `qmk/keyboards/handwired/bbq20kbd/via-definitions/bbq20kbd_via.json`
   (VIA stores the definition locally, keyed by the board's
   VID/PID `1209:B182`, so this is a one-time step per browser).
5. Back on the Configure tab: the keyboard appears with its layout,
   remaps persist in the RP2040's emulated EEPROM.

The definition exposes the backlight brightness slider, the backlight effect
dropdown (Off/Breathing), the Backlight Timeout slider, the `BL_*` keycodes,
and the two custom keycodes (see below).

If you fork-and-upstream the keyboard into QMK mainline later, the same
JSON (minus sideloading) becomes the pull request to
[`the-via/keyboards`](https://github.com/the-via/keyboards) so the
definition is served automatically.

## Firmware behaviour

Ported from the stock firmware, in `bbq20kbd.c`:

* **PAT9125EL trackpad** as a custom QMK pointing device driver
  (`POINTING_DEVICE_DRIVER = custom`), polled only while the sensor's
  active-low MOTION line is asserted. X axis inverted like the stock
  firmware.
* **Pointer acceleration**, the three-band curve of `REG_TP1/TP2/TPG`
  (defaults 2 counts/ms, 8 counts/ms, 2.5x gain). Toggle at runtime with
  the `TP Accel` keycode; tune the constants in `config.h`.
* **Swipe gestures** with the stock 100 ms cooldown:
  hold **Alt** + swipe = arrow keys, hold **Sym** + swipe =
  Home/End/PgUp/PgDn.
* **Layer-3 scroll wheel**: with the VIA space key assigned
  `LT(3,KC_SPC)`, hold space and move the trackpad to scroll vertically
  (`report.v`) and horizontally (`report.h`). The pointer stops moving
  while layer 3 is held. Alt+swipe and Sym+swipe gestures remain active
  when their own layers are held. Scroll direction is inverted to match
  macOS natural scrolling.
* **Trackpad click key** (the toolbelt key at the far left of the
  module): tap = left mouse button, hold without moving = right mouse
  button, exactly the stock `KEY_JOY_CENTER` behavior.
* **Idle backlight timeout**: disabled by default (the stock `REG_BK3 = 0`
  default). Set `BBQ20_BKL_TIMEOUT_S` to the number of seconds without key
  or trackpad activity before the backlight drops to `BBQ20_BKL_TIMEOUT_LEVEL`
  (default 1, the dimmest non-zero level, so the keyboard stays findable in
  the dark); the previous level returns on the next input. Set
  `BBQ20_BKL_TIMEOUT_LEVEL` to 0 to turn the backlight fully off instead.
  The `via` build exposes the timeout as the "Backlight Timeout (s)" control
  under Lighting -> Backlight.

Keymap layers mirror the stock firmware's modifier semantics:

| Layer | Key | Role |
| ----- | --- | ---- |
| Base | `alt` key | `MO(_ALT)` — the alternate characters printed on the keycaps, with Num/Caps lock on the shift keys (stock Alt+Shift behavior) |
| Base | `sym` key | `MO(_SYM)` — navigation: swipe gestures + HJKL arrows |
| Base | toolbelt keys | trackpad center = click, Call = Ctrl, Menu = GUI, Back = Esc, far-right = Mute |

## Hardware reference

| Function | RP2040 pin |
| -------- | ---------- |
| Matrix rows 1-7 | GP1-GP7 |
| Matrix cols 1-6 | GP8, GP9, GP14, GP13, GP12, GP11 |
| Standalone "end" button | GP10 (scanned into matrix cell `[6][0]`) |
| Trackpad I2C (I2C1) | SDA GP18, SCL GP23, address `0x3B` |
| Trackpad MOTION / RESET / SHUTDOWN | GP22 / GP16 / GP24 |
| Backlight | GP25 (PWM4 channel B, 8 levels) |

The physical bottom row is Left Shift, mic/0, Space, Sym, Right Shift.
Call/Ctrl is a top toolbelt key, not a bottom-row key. Matrix coordinates
of each key come from the upstream stock firmware's
[`kbd_entries` table](https://github.com/solderparty/i2c_puppet/blob/main/app/keyboard.c),
which is the working reference for this hardware. The two unused matrix
cells are `[1][0]` and `[3][0]`.

## Bring-up checklist

1. Flash `via`, sideload the VIA definition, check every keycap sends
   the right keycode (QWERTY order, backspace right of L, `$` and enter
   right of M).
2. Trackpad: verify direction; if X is mirrored, flip the `-(int)(int8_t)`
   in `bbq20kbd.c`, and note the VIA definition key positions may need
   the same mirror for gestures to match.
3. Gestures: hold Alt, swipe left/right/up/down -> arrows; Sym ->
   Home/End/PgUp/PgDn.
4. Toolbelt: tap trackpad center -> left click; hold it still -> right
   click. Call/Menu/Back -> Ctrl/GUI/Esc. Far-right (GP10) -> Mute.
5. Backlight: VIA slider changes brightness; `BL_TOGG`-style keycodes
   work.
6. Double-tap reset re-enters BOOTSEL.

If any keycap position doesn't match your physical unit, the fix is
data-only: move the key's `matrix` cell in `keyboard.json` and the
matching `"r,c"` legend in `via-definitions/bbq20kbd_kle.json`, then
rebuild.

## Troubleshooting

* **No keys at all** - with `CUSTOM_MATRIX = lite` QMK only compiles
  `quantum/matrix_common.c`; the keyboard's own `matrix.c` must be added
  to `SRC` in `rules.mk`. Without it the weak no-op `matrix_scan_custom`
  stub links in and every key reads as released. (Check the map:
  `matrix_scan_custom` must be `T`, not `W`.)
* **One key produces itself and the next column's key** (`w` -> `wg`,
  `g` -> `gs`, `i` -> `iy`) - the diode-less membrane leaves charge on a
  column when it is switched from output-low to input, so the following
  column scan sees a phantom press. `matrix.c` must drive each column
  **high** before switching it back to input, as the upstream
  [`app/keyboard.c`](https://github.com/solderparty/i2c_puppet/blob/main/app/keyboard.c)
  does. A pure timing delay does not fix this.
* **No keys or trackpad click, but the pointer moves** - QMK's USB
  suspend/wakeup scan can poison `wakeup_matrix`, making
  `keypress_is_wakeup_key()` suppress every `action_exec()` even though
  the matrix and HID reports are healthy. This USB-only board sets
  `NO_USB_STARTUP_CHECK = yes` in `rules.mk`; keep it unless you
  deliberately re-test suspend/wakeup on every host. Reinitializing the
  GPIOs in `matrix_power_up()` does not solve it.
* **Trackpad click stays held after release** - QMK's
  `pointing_device_send()` retains mouse button bits between reports.
  `pointing_device_task_kb()` clears its own button bits before applying
  the current click state; never only OR the bit in.
* **Isolating scan vs event vs HID faults** - a backlight toggle in
  `matrix_scan_user()` proves the debounced matrix sees a press; one in
  `process_record_kb()` proves a key event reached QMK; `tap_code()`
  writes HID reports directly and does not pass through
  `process_record_kb()`. Verify such hooks in the linked ELF with `nm`:
  strong `T` means compiled in, weak `W` means the no-op stub won.
* **Trackpad dead** - QMK's `i2c_read_register()` / `i2c_write_register()`
  take the *8-bit* I2C address and halve it before calling ChibiOS, so
  call sites must pass `address << 1`. Passing the bare 7-bit `0x3B`
  talks to `0x1D` and every transaction NAKs. The bus is also run at
  100 kHz to match the stock firmware.
* **VIA reports "Receiving incorrect response for command" and every
  response is the previous command's** - the board not being in
  `the-via/keyboards` means VIA's automatic definition fetch ("Fetching
  v3 definition failed") is expected; load the definition from the
  Design tab instead. The one-behind pattern happens when raw HID
  responses are delayed, which is normally a symptom of the main loop
  stalling (e.g. the trackpad I2C timeouts above).

## Upstream stock firmware

This repository does not vendor the original firmware. For hardware-level
reference, use the upstream tree:

* [`app/keyboard.c`](https://github.com/solderparty/i2c_puppet/blob/main/app/keyboard.c) - 7x6 matrix scan and the `kbd_entries` table
* [`boards/bbq20kbd_breakout.h`](https://github.com/solderparty/i2c_puppet/blob/main/boards/bbq20kbd_breakout.h) - RP2040 pin map
* [`app/touchpad.c`](https://github.com/solderparty/i2c_puppet/blob/main/app/touchpad.c) - PAT9125EL register handling

The I2C register protocol is documented in that repository's README.

## Releases

Releases are created automatically from conventional commits pushed to
`main` by the `release` job in `.github/workflows/build.yml`.
Semantic-release derives the next version from commits since the latest
`vMAJOR.MINOR.PATCH` tag and creates a matching Git tag and GitHub release.

Pushes to any other branch run the same semantic-release analysis in
dry-run mode. Dry runs never create tags or GitHub releases; they only
report the version that would be released.

Each release attaches versioned firmware files:

- `bbq20kbd-qmk-v<version>-default.uf2`
- `bbq20kbd-qmk-v<version>-via.uf2`
- `bbq20kbd-qmk-v<version>-default.elf`
- `bbq20kbd-qmk-v<version>-via.elf`

Use `feat:` for new behavior, `fix:` for bug fixes, and `BREAKING CHANGE:`
in a commit body for breaking changes. `docs:`, `build:`, `ci:`, `refactor:`,
and `chore:` commits do not trigger a release by themselves.

## Notes and caveats

* **USB VID/PID `1209:B182`** is Solder Party's pid.codes registration
  for this product, reused here because it is the same hardware (and
  required for the stock and QMK firmwares to be distinguishable by
  nothing but descriptors). If you distribute your own build publicly,
  keep the attribution or request your own pID.
* **Upstreaming to QMK mainline** would require dropping
  `keymaps/via` (QMK moved VIA keymaps to their external userspace —
  `qmk lint --strict` flags it) and following the standard keyboard PR
  checklist. Everything else is already in upstream shape
  (data-driven `keyboard.json`, `readme.md`, GPL-compatible).
* The ChibiOS/RP2040 config files (`halconf.h`, `mcuconf.h`) follow the
  same include-next pattern as mainline RP2040 keyboards (e.g. stront).
