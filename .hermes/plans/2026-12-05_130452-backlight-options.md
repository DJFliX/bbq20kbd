# Plan: Working backlight options in VIA (breathing fix + timeout slider)

Date: 2026-12-05 | Repo: /Users/flix/Code/bbq20kbd, branch `qmk-rebuild`
Build: `bash qmk/dbuild.sh` (Docker, keeps a qmk_firmware clone at `~/qmk_firmware` — already cloned on this Mac, submodules included).

## Goal

Make the VIA "Lighting" menu fully functional on the BBQ20KBD QMK port: the Breathing effect actually breathes, a new "Backlight Timeout" slider turns the backlight off after a configurable idle time (persisted across reboots), and the existing brightness slider keeps working.

## Answers to the three questions (context the implementer needs)

1. **What brightness options exist besides breathing?** For a single-PWM-pin backlight, QMK offers exactly: the VIA "Backlight Brightness" slider (0-255, scaled onto 8 hardware PWM levels — works today) and the assignable keycodes `BL_ON`, `BL_OFF`, `BL_TOGG`, `BL_UP`, `BL_DOWN`, `BL_STEP`, `BL_BRTG` (breathing toggle). There are no other effects (no per-LED control, no RGB).
2. **Why is breathing dead?** Not a firmware bug — a config gap. `keyboard.json` never sets `"backlight": {"breathing": true}`, so `BACKLIGHT_BREATHING` is never defined; QMK's VIA handler for the effect dropdown is `#ifdef BACKLIGHT_BREATHING`-guarded (verified: `~/qmk_firmware/quantum/via.c:554-562`) and the ChibiOS breathing driver is not compiled. The ChibiOS RP2040 breathing implementation EXISTS and works (verified: `~/qmk_firmware/platforms/chibios/drivers/backlight_pwm.c:119-173` — ChibiOS virtual timer at 256 Hz over a 128-entry sine table, ~6 s period by default). One JSON key turns it on.
3. **Per-section LED control?** No. The stock board header defines exactly one backlight pin, `PIN_BKL 25` (`boards/bbq20kbd_breakout.h:8`), and the stock firmware has one backlight register. All backlight LEDs on the Q20 module are wired in parallel to GP25. Any "sections" are physically ganged; firmware cannot control them independently. Nothing in this plan (or any plan) changes that without hardware modification.

## Current context / assumptions

- Canonical keyboard source lives in this repo at `qmk/keyboards/handwired/bbq20kbd/` (committed in `074a4fc`). `dbuild.sh` rsyncs it into `~/qmk_firmware/keyboards/handwired/bbq20kbd/` before building — always edit the repo copy, never the clone.
- The VIA definition `via-definitions/bbq20kbd_via.json` currently uses the built-in menu token `"menus": ["qmk_backlight"]`, which renders: Lighting → Backlight → "Backlight Brightness" slider + "Backlight Effect" dropdown (Off/Breathing).
- VIA custom-value protocol (verified in `~/qmk_firmware/quantum/via.h` + caniusevia.com/docs/custom_ui): sliders on custom channel 0 (`id_custom_channel`) route to the weak `via_custom_value_command_kb()`; `data = [command_id, channel_id, value_id, value_data]`; command ids `id_custom_set_value=0x07`, `id_custom_get_value=0x08`, `id_custom_save=0x09`. VIA automatically sends `id_custom_save` a moment after each set — no extra plumbing needed for persistence.
- Persistence slot: the eeconfig "user" 32-bit word (`eeconfig_read_user()` / `eeconfig_update_user()`, `~/qmk_firmware/quantum/eeconfig.h:126-127`). Nothing else in this keyboard/keymaps uses it. All-ones (`0xFFFFFFFF`) means "never written" → use compiled default.
- QMK's activity tracker `last_input_activity_time()` covers matrix, encoder AND pointing-device input (declared `~/qmk_firmware/quantum/keyboard.h:126-127`) — no extra stamping needed for the trackpad.
- There is a compiled-out, BROKEN idle-dim block in `bbq20kbd.c:252-274` (`#if BBQ20_BKL_IDLE_DIM_MS > 0`, disabled because config defaults it to 0). It never compiled: `bbq20kbd.c:267` calls `backlight_level()` as a getter, but `backlight_level(uint8_t)` is a setter (`~/qmk_firmware/quantum/backlight/backlight.c:185`; the getter is `get_backlight_level()`, line 206). This plan REPLACES that block; do not resurrect it.
- Stock-firmware reference for the feature: `app/backlight.c` — stock REG_BK3 is an idle timeout (in 0.5 s units), REG_BK4 the idle level; `backlight_trigger()` restores the active level. Stock default is timeout = 0 (disabled), which this port also uses as its default.
- `keymaps/via/keymap.c` contains a temporary diagnostic hook (`matrix_scan_user()` toggling the backlight on a physical Q press) that belongs to a separate, ongoing debug task. DO NOT remove or edit it. Side effect during validation: pressing Q toggles the backlight, and any key (incl. Q) counts as activity that wakes the backlight.
- No host-runnable unit-test harness exists for this keyboard's firmware (QMK's unit-test framework is not wired up and is out of scope). Per-task gates are therefore: compile (Docker build) + JSON/lint checks; behavioral verification is the on-device checklist in Task 7. That is the honest TDD analogue available here — do not fake a test cycle.
- Do not commit the plan file itself. Commit after each task on `qmk-rebuild` with the given messages. Do not push.

## Architecture / proposed approach

Three small, independent changes: (1) enable the already-implemented ChibiOS breathing with one `keyboard.json` key so the existing VIA dropdown works; (2) replace the broken compiled-out idle-dim block with an always-compiled timeout state machine driven by QMK's activity tracker, which drives the PWM off directly without touching QMK's backlight config (so the VIA slider value survives the timeout); (3) expose the timeout as a custom-channel VIA slider persisted in the eeconfig user word. The VIA definition inlines the built-in backlight menu (required: a built-in token plus a custom menu with the same top-level name does NOT merge in VIA — two "Lighting" menus would appear) and appends the timeout slider to it.

## Step-by-step tasks

### Task 1 — Fix `dbuild.sh` for non-interactive / macOS bash

`qmk/dbuild.sh` fails under `set -u` whenever it runs without a TTY (CI, `nohup`, background) or under macOS bash 3.2, because expanding the empty array `"${TTY[@]}"` is treated as an unbound variable. This was observed for real on this Mac (`line 63: TTY[@]: unbound variable`). Every later task's verification depends on this fix.

File: `qmk/dbuild.sh`

1. Replace (lines 63-64):
   ```bash
   docker run --rm -i "${TTY[@]}" \
       --user "$(id -u):$(id -g)" \
   ```
   with the bash-3.2-safe empty-array idiom:
   ```bash
   docker run --rm -i ${TTY[@]+"${TTY[@]}"} \
       --user "$(id -u):$(id -g)" \
   ```
2. Update the header comment (line 4) from `# Usage (from WSL, anywhere inside this repo):` to `# Usage (any bash 3.2+: WSL, Linux, macOS; interactive or not):`.

Verify (run from repo root; `~/qmk_firmware` is already cloned so this reaches the container step):
```bash
bash qmk/dbuild.sh handwired/bbq20kbd:default
```
Expected: exit 0, final lines
```
>>> Done. Artifacts in /Users/flix/Code/bbq20kbd/build/qmk:
... handwired_bbq20kbd_default.uf2 ...
```
Commit: `fix(dbuild): make the docker build work without a TTY (macOS bash 3.2)`

### Task 2 — Enable the breathing implementation (one JSON key)

File: `qmk/keyboards/handwired/bbq20kbd/keyboard.json` — the `"backlight"` object (lines 27-30).

Replace:
```json
    "backlight": {
        "levels": 8,
        "pin": "GP25"
    },
```
with:
```json
    "backlight": {
        "levels": 8,
        "pin": "GP25",
        "breathing": true
    },
```

That defines `BACKLIGHT_BREATHING` for the ChibiOS PWM driver (`platforms/chibios/drivers/backlight_pwm.c` compiles its virtual-timer breathing) and un-guards the VIA effect handler in `quantum/via.c` (`id_qmk_backlight_effect` → `backlight_enable_breathing()` / `backlight_disable_breathing()`, which also persists the flag in QMK's own backlight eeconfig). No C code needed. Key name verified against `~/qmk_firmware/data/schemas/keyboard.jsonschema` ("breathing": boolean under backlight).

Verify:
```bash
bash qmk/dbuild.sh handwired/bbq20kbd:via
docker run --rm -i -v "$HOME/qmk_firmware":/qmk_firmware -w /qmk_firmware ghcr.io/qmk/qmk_cli qmk lint -kb handwired/bbq20kbd
ls -l build/qmk/handwired_bbq20kbd_via.uf2
```
Expected: build exit 0; lint exit 0 with no error lines; the via uf2 is several hundred bytes LARGER than the pre-change via build (the breathing table + timer code is now linked; the last known pre-change size was 73,728 bytes, but any prior local build works as the baseline).

Commit: `feat(backlight): enable the breathing effect (it exists on ChibiOS, it just was never compiled)`

### Task 3 — Replace the stale idle-dim config knobs

File: `qmk/keyboards/handwired/bbq20kbd/config.h` — replace the block at lines 63-73:

```c
/* Idle backlight dimming, ms. 0 disables it, matching the stock firmware
 * default (REG_BK3 = 0). When enabled, the backlight drops to
 * BBQ20_BKL_DIM_LEVEL after this much inactivity and is restored on the
 * next key press or trackpad motion. */
#ifndef BBQ20_BKL_IDLE_DIM_MS
#    define BBQ20_BKL_IDLE_DIM_MS 0
#endif
#ifndef BBQ20_BKL_DIM_LEVEL
#    define BBQ20_BKL_DIM_LEVEL 2
#endif
```

with:

```c
/* Backlight idle timeout, seconds. After this long without any key, encoder
 * or trackpad activity the backlight PWM is turned off until the next
 * input. 0 disables the timeout, matching the stock firmware default
 * (REG_BK3 = 0 there). Runtime-settable from the VIA "Backlight Timeout"
 * slider (via keymap only) and persisted in the eeconfig user word. */
#ifndef BBQ20_BKL_TIMEOUT_S
#    define BBQ20_BKL_TIMEOUT_S 0
#endif
```

Verify: still builds (the knob is referenced by the code replaced in Task 4, but keep the gate honest):
```bash
bash qmk/dbuild.sh handwired/bbq20kbd:via
```
Expected: exit 0 (no compile error — the only in-tree user of the old names is replaced in Task 4; do Task 3 and Task 4 in one sitting if you want a single green gate, but keep two commits).

Commit: `refactor(backlight): drop the never-compiled idle-dim knobs in favour of a timeout default`

### Task 4 — Backlight timeout state machine (rewrite the dead block)

File: `qmk/keyboards/handwired/bbq20kbd/bbq20kbd.c`

4a. Add includes after the existing ones (after line 23, `#include "wait.h"`):
```c
#include "backlight.h"
#include "eeconfig.h"
#ifdef VIA_ENABLE
#    include "via.h"
#endif
```

4b. Delete the dead struct fields (lines 61-65):
```c
#if BBQ20_BKL_IDLE_DIM_MS > 0
    /* backlight idle dimming */
    bool     dimmed;
    uint8_t  saved_level;
#endif
```

4c. Replace the whole "Optional backlight idle dimming" section (lines 252-274, from the `#if BBQ20_BKL_IDLE_DIM_MS > 0` down to the final `#endif`) with the code below. Placement note: `backlight_set(0)` drives the PWM off directly and deliberately does NOT touch QMK's backlight config, so the VIA brightness slider keeps its value across the timeout and the light returns at the same brightness on the next input. `breathing_disable()` must run before going dark because the ChibiOS breathing timer re-drives the PWM every 3.9 ms.

```c
/* ── Backlight idle timeout ────────────────────────────────────────────────
 * Turns the backlight PWM off after bkl.timeout_s without input and
 * restores it on the next key press, encoder turn or trackpad motion.
 * QMK's backlight config (and with it the VIA brightness slider) is left
 * untouched while the light is off, so it comes back at the same level.
 */
static struct {
    uint8_t timeout_s; // 0 = never time out
    bool    timed_out;
    uint8_t saved_level;
#if defined(BACKLIGHT_BREATHING)
    bool was_breathing;
#endif
} bkl = {
    .timeout_s = BBQ20_BKL_TIMEOUT_S,
};

static void bbq20_bkl_wake(void) {
    if (!bkl.timed_out) {
        return;
    }
    bkl.timed_out = false;
    if (!is_backlight_enabled()) {
        return; // switched off through a keycode while dark: leave it off
    }
    backlight_set(bkl.saved_level);
#if defined(BACKLIGHT_BREATHING)
    if (bkl.was_breathing) {
        breathing_enable();
    }
#endif
}

void housekeeping_task_kb(void) {
    static uint32_t last_activity;

    if (last_activity != last_input_activity_time()) {
        last_activity = last_input_activity_time();
        bbq20_bkl_wake();
    } else if (!bkl.timed_out && bkl.timeout_s > 0 &&
               timer_elapsed32(last_activity) > ((uint32_t)bkl.timeout_s * 1000U)) {
        bkl.timed_out   = true;
        bkl.saved_level = get_backlight_level();
#if defined(BACKLIGHT_BREATHING)
        bkl.was_breathing = is_backlight_breathing();
        if (is_breathing()) {
            breathing_disable(); // stop the timer that re-drives the PWM
        }
#endif
        backlight_set(0);
    }

    housekeeping_task_user();
}

#ifdef VIA_ENABLE
/* ── VIA custom values (channel id_custom_channel = 0) ───────────────────── */
enum bbq20_via_value {
    id_bbq20_bkl_timeout = 1, // matches the "Backlight Timeout" slider in
                              // via-definitions/bbq20kbd_via.json
};

void via_custom_value_command_kb(uint8_t *data, uint8_t length) {
    (void)length;
    // data = [ command_id, channel_id, value_id, value_data ]
    uint8_t *command_id = &(data[0]);
    uint8_t *channel_id = &(data[1]);
    uint8_t *value_id   = &(data[2]);
    uint8_t *value_data = &(data[3]);

    if (*channel_id != id_custom_channel) {
        *command_id = id_unhandled;
        return;
    }

    switch (*command_id) {
        case id_custom_set_value:
            if (*value_id == id_bbq20_bkl_timeout) {
                bbq20_bkl_wake(); // changing the setting counts as activity
                bkl.timeout_s = value_data[0];
            }
            break;
        case id_custom_get_value:
            if (*value_id == id_bbq20_bkl_timeout) {
                value_data[0] = bkl.timeout_s;
            }
            break;
        case id_custom_save:
            /* VIA sends this shortly after each set; it is the only place
             * we touch the (flash-backed) EEPROM, keeping writes rare. */
            eeconfig_update_user((uint32_t)bkl.timeout_s);
            break;
        default:
            *command_id = id_unhandled;
            break;
    }
}
#endif

void keyboard_post_init_kb(void) {
#ifdef VIA_ENABLE
    /* Load the VIA-saved timeout; all-ones = user word never written. */
    const uint32_t saved = eeconfig_read_user();
    if (saved != 0xFFFFFFFFUL) {
        bkl.timeout_s = (uint8_t)(saved & 0xFFU);
    }
#endif
    keyboard_post_init_user();
}
```

APIs used, all verified in this QMK tree: `last_input_activity_time()` (quantum/keyboard.h:126), `timer_elapsed32` (already used at bbq20kbd.c:188), `get_backlight_level()` (quantum/backlight/backlight.c:206), `is_backlight_enabled()` (:152), `backlight_set()` (platform driver), `is_backlight_breathing()`/`is_breathing()`/`breathing_enable()`/`breathing_disable()` (backlight.c:210-286 + chibios driver), `via_custom_value_command_kb` weak hook (quantum/via.c:220), command/channel enums (quantum/via.h:61-63, 89), `eeconfig_read_user`/`eeconfig_update_user` (quantum/eeconfig.h:126-127), `keyboard_post_init_kb` (quantum/keyboard.c:329). The handler is `#ifdef VIA_ENABLE` because bbq20kbd.c compiles for both keymaps and the default keymap does not enable VIA (keymaps/via/rules.mk is the only `VIA_ENABLE = yes`).

Verify:
```bash
bash qmk/dbuild.sh
```
Expected: exit 0 for BOTH `handwired/bbq20kbd:default` and `:via`; two uf2 files in `build/qmk/`. If the via build fails with an undefined `id_custom_channel`/`id_unhandled`, the `#ifdef VIA_ENABLE` include guard is misplaced — the enum names come from `via.h`.

Commit: `feat(backlight): idle timeout state machine + VIA custom-value plumbing`

### Task 5 — VIA definition: inline the Lighting menu, add the timeout slider

File: `qmk/keyboards/handwired/bbq20kbd/via-definitions/bbq20kbd_via.json`

Replace (line 41-43):
```json
    "menus": [
        "qmk_backlight"
    ],
```
with (byte-identical to VIA's built-in `qmk_backlight` definition per caniusevia.com/docs/built_in_menus, plus one slider):
```json
    "menus": [
        {
            "label": "Lighting",
            "content": [
                {
                    "label": "Backlight",
                    "content": [
                        {
                            "label": "Backlight Brightness",
                            "type": "range",
                            "options": [0, 255],
                            "content": ["id_qmk_backlight_brightness", 1, 1]
                        },
                        {
                            "label": "Backlight Effect",
                            "type": "dropdown",
                            "content": ["id_qmk_backlight_effect", 1, 2],
                            "options": [["Off", 0], ["Breathing", 1]]
                        },
                        {
                            "label": "Backlight Timeout (s)",
                            "type": "range",
                            "options": [0, 255],
                            "content": ["id_bbq20_bkl_timeout", 0, 1]
                        }
                    ]
                }
            ]
        }
    ],
```

Do NOT also keep the `"qmk_backlight"` token — VIA renders two non-merged "Lighting" menus if a built-in token and a custom menu with the same top-level label coexist. The `content` tuples are bindings: `[value_key, channel_id, value_id]` — channel 1 is QMK's backlight channel (brightness=1, effect=2, fixed by QMK core), channel 0 is the keyboard-author custom channel (our timeout, value id 1, matching `id_bbq20_bkl_timeout = 1` in bbq20kbd.c). Leave `"keycodes": ["qmk_backlight_keycodes"]` and everything else untouched; the "layouts.keymap" block (the embedded KLE copy) is not affected.

Verify:
```bash
python3 -m json.tool qmk/keyboards/handwired/bbq20kbd/via-definitions/bbq20kbd_via.json > /dev/null && echo JSON-OK
```
Expected: `JSON-OK`.

Commit: `feat(via): inline the Lighting menu and add the Backlight Timeout slider`

### Task 6 — Documentation touch-ups

File 1: `qmk/README.md` — in the "Firmware behaviour" bullet list (after the "Idle backlight dimming" bullet at lines 105-106, which describes the OLD compile-time knob), replace that bullet with:
```markdown
* **Idle backlight timeout**: turn the backlight off after N seconds without
  input (keys or trackpad), restored on the next input. Compiled default 0 =
  disabled (stock `REG_BK3 = 0` parity); set N from the VIA
  "Backlight Timeout (s)" slider, persisted in the keyboard's EEPROM.
* **Backlight breathing**: supported on this build (QMK ChibiOS driver,
  ~6 s period); toggle in VIA's Lighting menu or with the `BL_BRTG` keycode.
```
File 2: `qmk/keyboards/handwired/bbq20kbd/readme.md` — in the "What carries over from the stock firmware" list, after the "Backlight PWM on GP25" bullet (line 32), add:
```markdown
* Backlight idle timeout (stock `REG_BK3` behaviour, default off), set at
  runtime from the VIA "Backlight Timeout" slider.
```

Verify: no build impact; re-run `bash qmk/dbuild.sh handwired/bbq20kbd:via` if you want a final green gate before flashing.
Commit: `docs(backlight): document the timeout slider and breathing support`

### Task 7 — Build, flash, sideload, validate on device

1. Build both keymaps:
   ```bash
   bash qmk/dbuild.sh
   ```
   Expected: exit 0, `build/qmk/` lists both uf2 files.
2. Flash: hold BOOTSEL while plugging (or double-tap the space bar) and copy:
   ```bash
   cp build/qmk/handwired_bbq20kbd_via.uf2 /Volumes/RPI-RP2/
   ```
   Expected: drive unmounts, board reboots as the keyboard.
3. Sideload the changed definition (VIA caches definitions per VID/PID in the browser): open https://usevia.app → Settings → enable Show Design tab → Design → load `qmk/keyboards/handwired/bbq20kbd/via-definitions/bbq20kbd_via.json` → back to Configure.
   Expected: Lighting → Backlight shows THREE controls: Backlight Brightness, Backlight Effect, Backlight Timeout (s).

## Tests / validation (on-device checklist)

Run in the VIA Configure tab after Task 7, in this order. Each "expected" is pass/fail-able by watching the keyboard backlight.

| # | Action | Expected |
|---|--------|----------|
| 1 | Move Backlight Brightness | Backlight changes immediately (regression check on the untouched slider) |
| 2 | Backlight Effect → Breathing | Backlight fades in/out, ~6 s full cycle (not instant, not frozen) |
| 3 | Backlight Effect → Off | Steady light again |
| 4 | Backlight Effect → Breathing, unplug/replug | Dropdown still reads "Breathing" after replug (QMK persists it) |
| 5 | Backlight Timeout (s) → 5, then hands off | After ~5 s the backlight goes fully dark |
| 6 | Press any key while dark | Light returns at the SAME brightness as before |
| 7 | Move only the trackpad while dark | Light also returns (pointing input counts) |
| 8 | Timeout → 10, unplug/replug | Slider reads 10 again; timeout fires after 10 s |
| 9 | Timeout → 0 | Backlight never times out |
| 10 | Breathing ON + Timeout → 5 | Light breathes, then goes dark at 5 s; next keypress resumes breathing (not just steady light) |
| 11 | Assign `BL_TOGG` to a spare key in VIA, press it | Backlight toggles |
| 12 | Press physical Q | Backlight toggles instantly — this is the KNOWN temporary diagnostic hook, expected until that separate debug task closes; it is NOT a regression |
| 13 | VIA /debug → EEPROM Reset | Keymap resets to compiled defaults; the timeout slider KEEPS its value (documented caveat, see Risks) |

## Risks, tradeoffs, and open questions

- **Timeout survives VIA's EEPROM Reset** (caveat, by design): it lives in the eeconfig user word, which QMK's/VIA's reset does not clear. Workaround: slide it back to 0. If reset-awareness is ever required, the alternative is QMK's `VIA_EEPROM_CUSTOM_CONFIG_SIZE` region (via.h:36-38) — idiomatic but heavier; deliberately not chosen (YAGNI, and the simpler eeconfig API is fully verified here).
- **Timeout behaviour is OFF, not dim-to-level.** The stock firmware dims to a second register (REG_BK4) instead of going dark. If stock-parity dimming is preferred, it is a two-line variant: save/restore `BBQ20_BKL_DIM_LEVEL` instead of 0 in `housekeeping_task_kb` (and optionally add a second slider on value id 2). Open question for the product owner; off was chosen because "timeout" was the asked-for wording.
- **Max timeout 255 s** (single-byte VIA slider). Longer timeouts need a 16-bit range (`options: [0, 600]`) and the two-byte value handling from the VIA docs — not done, YAGNI.
- **Edge case, accepted**: if the brightness slider is used over VIA (HID, not matrix input) while the backlight is timed out, the saved level is stale; the next keypress restores the older brightness. Keying the wake to matrix/pointing input only is the intended semantic.
- **dbuild.sh fix touches shared tooling** — it also fixes CI/nohup runs on Linux (the empty-array-under-`set -u` failure is not macOS-specific; bash >= 4.4 just tolerates the empty-array case). Low risk, one line.
- **Orthogonal open bug, do not conflate**: the VIA-build keypress mis-mapping (R→Q+R etc.) is a separate investigation; nothing in this plan touches the scan/dispatch path. Note that matrix-level activity stamping still works in that build, so the timeout feature is testable regardless.
- **First-flash EEPROM note**: if the board's EEPROM magic is stale after these changes and VIA shows odd keymap state, one EEPROM Reset (/debug) clears it — the user has done this before.
- **Do not push** or touch `keymaps/via/keymap.c` (diagnostic hook), `.hermes.md`, or the stock `app/` firmware.
