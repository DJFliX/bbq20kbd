# BBQ20KBD - QMK firmware

QMK and VIA firmware for the Solder Party **BBQ20KBD**: a BlackBerry Q20
(Classic) keyboard module with a PAT9125EL optical trackpad on an RP2040
breakout.

This repository targets **USB only**. It does not implement the original
firmware's I2C-slave "puppet" register interface or its USB vendor-class
configuration protocol. The original Pico SDK firmware, its protocol
documentation and the host-side libraries remain upstream at
[solderparty/i2c_puppet](https://github.com/solderparty/i2c_puppet).

## Layout

| Path | Contents |
| ---- | -------- |
| `qmk/keyboards/handwired/bbq20kbd/` | QMK keyboard: matrix, trackpad driver, keymaps, VIA definitions |
| `qmk/dbuild.sh` | Docker build entry point |
| `qmk/README.md` | build, flashing, VIA, firmware behaviour, hardware notes, troubleshooting |
| `tests/` | host-side unit tests for the scroll conversion and release asset names |

## Build

Docker is the only build dependency. From the repository root:

    bash qmk/dbuild.sh

This builds the `default` and `via` keymaps and writes the UF2/ELF files to
`build/qmk/`. Build one target with:

    bash qmk/dbuild.sh handwired/bbq20kbd:via

## Flash

Hold **BOOTSEL** while plugging the board in, or double-tap a key, then copy
`build/qmk/handwired_bbq20kbd_via.uf2` (or
`build/qmk/handwired_bbq20kbd_default.uf2`) to the `RPI-RP2` volume.

## VIA

1. Flash the `via` build.
2. Open [usevia.app](https://usevia.app) and enable **Settings -> Show Design tab**.
3. In the Design tab, load
   `qmk/keyboards/handwired/bbq20kbd/via-definitions/bbq20kbd_via.json`.
4. Remap on the Configure tab. Changes persist in the RP2040's emulated EEPROM.

## Releases

Pushes to `main` publish versioned firmware assets through semantic-release.
Other branches run the same analysis in dry-run mode. See `qmk/README.md` for
the asset names and commit conventions.

## License

See [LICENSE](LICENSE).
