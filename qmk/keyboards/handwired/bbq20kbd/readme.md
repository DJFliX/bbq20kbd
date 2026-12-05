# BBQ20KBD

![BBQ20KBD](https://raw.githubusercontent.com/solderparty/bbq20kbd_hw/main/img/front.jpg)

A QMK firmware port for the **Solder Party BBQ20KBD** board — the
BlackBerry Q20 (Classic) keyboard module with its optical trackpad, on an
RP2040 breakout. Upstream project and original firmware (Pico SDK based,
with an I2C-slave "puppet" interface) live at
[solderparty/bbq20kbd](https://github.com/solderparty/bbq20kbd); this
keyboard is a QMK port of it, for people who use the board over USB only
and want QMK keymaps and VIA remapping.

* Keyboard maintainer: bbq20kbd contributors
* Hardware: [BBQ20KBD](https://github.com/solderparty/bbq20kbd_hw), sold by
  [Solder Party](https://bbq20kbd.solder.party)
* MCU: Raspberry Pi RP2040

## What carries over from the stock firmware

* The 7x6 membrane matrix scan (no diodes, columns driven low, rows read).
  Each column is driven high before it returns to input; switching directly
  from output-low to input leaves the RP2040 latch low and creates a
  phantom press in the next column of the same row.
* The board sets `NO_USB_STARTUP_CHECK = yes`: it is permanently USB
  powered and does not use remote wakeup. QMK's suspend/wakeup scan can
  otherwise poison its wakeup bookkeeping and suppress every key event.
* The standalone "end" button on GP10, folded into the unused matrix cell
  `[6][0]` by the custom matrix code.
* The PAT9125EL optical trackpad on I2C1 (`0x3B`), as a custom QMK
  pointing device driver, gated by the sensor's active-low MOTION pin.
* Three-band pointer acceleration (the `REG_TP1/TP2/TPG` registers).
* Swipe gestures: hold **Alt** and swipe for arrow keys, hold **Sym** and
  swipe for Home/End/PgUp/PgDn, with the stock 100 ms cooldown.
* Layer-3 scroll wheel: with the VIA space key assigned `LT(3,KC_SPC)`,
  holding space turns the trackpad into a two-axis scroll wheel. Alt+swipe
  and Sym+swipe gestures are unchanged. Scroll direction uses macOS-style
  natural scrolling.
* The trackpad-center key acting as a click: tap = left button,
  hold without moving = right button. QMK retains mouse button bits
  between reports, so the handler clears its own bits each scan before
  applying the current state; otherwise a click stays held after release.
* Toolbelt controls: Call (`[2][0]`) = Ctrl, Menu (`[4][0]`) = GUI,
  Back (`[5][0]`) = Esc, and End (`[6][0]`) = Mute.
* Backlight PWM on GP25 (QMK backlight, 8 levels).
* Optional idle backlight timeout (`BBQ20_BKL_TIMEOUT_S`), configurable in
  `config.h` or from the VIA Lighting -> Backlight menu (disabled by default).
  When it fires the backlight dims to `BBQ20_BKL_TIMEOUT_LEVEL` (default 1,
  the lowest non-zero level; 0 = fully off) instead of going dark.
* The Alt/Sym keys becoming layers with the keycaps' alternate
  characters, and Alt+Shift toggling Num/Caps lock.

What is *not* carried over: the I2C-slave "puppet" register interface, the
USB vendor-class protocol and the GPIO-expander emulation — QMK is a USB
HID firmware and has no notion of being someone else's peripheral. If you
need the module over I2C, flash the stock firmware instead.

## Hardware notes

Pin map (from the upstream
[`boards/bbq20kbd_breakout.h`](https://github.com/solderparty/i2c_puppet/blob/main/boards/bbq20kbd_breakout.h)):

| Function | RP2040 pin |
| -------- | ---------- |
| Matrix rows 1-7 | GP1-GP7 |
| Matrix cols 1-6 | GP8, GP9, GP14, GP13, GP12, GP11 |
| Standalone button | GP10 (matrix cell `[6][0]`) |
| Trackpad I2C (SDA, SCL) | GP18, GP23 (I2C1) |
| Trackpad MOTION (active low) | GP22 |
| Trackpad RESET | GP16 |
| Trackpad SHUTDOWN | GP24 |
| Backlight | GP25 (PWM4 channel B) |

The Q20 matrix position of each key was taken from the upstream stock
firmware's [`kbd_entries` table](https://github.com/solderparty/i2c_puppet/blob/main/app/keyboard.c),
which is the working reference for this hardware.
The physical bottom row is Left Shift, mic/0, Space, Sym, Right Shift.
Call/Ctrl (`[2][0]`) is a toolbelt control, not an extra bottom-row key.
The physical arrangement in `keyboard.json` and the VIA definition follows
the Classic's toolbelt row and 4-row typing block. The belt row is Call,
Menu, trackpad click, Back, End; each key is two letter-key widths wide and
sits above Q/W, E/R, T/Y, U/I, and O/P respectively. Compare against your
own unit and tweak the VIA definition if your module's geography differs.

## Building

    qmk compile -kb handwired/bbq20kbd -km default
    qmk compile -kb handwired/bbq20kbd -km via

Flash with BOOTSEL (the board enumerates as `RPI-RP2`), `qmk flash`, or
double-tap reset (BOOTMAGIC-lite style double-tap to bootloader is
enabled).

## VIA

1. Build and flash the `via` keymap.
2. Open [usevia.app](https://usevia.app), enable the Design tab under
   Settings (once).
3. In the Design tab, load
   `via-definitions/bbq20kbd_via.json`.
4. The keyboard shows up with its layout; remaps persist in the RP2040's
   emulated EEPROM.

The definition exposes the backlight brightness, effect (Off/Breathing) and
timeout controls, the `BL_*` keycodes, and the two custom keycodes
(`TP Click`, `TP Accel`). If you change the layout
shape, edit `via-definitions/bbq20kbd_kle.json` in the Keyboard Layout
Editor and re-export — the VIA definition embeds the same KLE data with
each key's matrix coordinates as the first legend.

## Credits

* **arturo182 / Solder Party** for the BBQ20KBD hardware and the original
  i2c_puppet firmware this port is based on.
* QMK's pointing device "custom" driver hooks and stront's RP2040 board
  files as reference for ChibiOS/RP2040 configuration.
