// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

/* Expose the VIA protocol's EEPROM-reset command so the saved dynamic
 * keymap can be restored to this keyboard's compiled defaults. */
#define VIA_EEPROM_ALLOW_RESET

/* ── PAT9125EL optical trackpad ────────────────────────────────────────────
 * Sits on I2C1. Pin assignment from boards/bbq20kbd_breakout.h in the
 * upstream i2c_puppet firmware:
 * https://github.com/solderparty/i2c_puppet
 */
#define I2C_DRIVER I2CD1
#define I2C1_SDA_PIN GP18
#define I2C1_SCL_PIN GP23

/* Match the stock firmware's 100 kHz bus. The PAT9125EL and the breakout's
 * pull-ups are specified for 100 kHz; 400 kHz (the QMK RP2040 default) is
 * unreliable on this board. */
#define I2C1_CLOCK_SPEED 100000

/* PAT9125EL 7-bit address. Note that QMK's i2c_read_register() expects the
 * address shifted left by one (it halves it again before handing it to
 * ChibiOS), so call sites use (BBQ20_TP_I2C_ADDR << 1). */
#define BBQ20_TP_I2C_ADDR 0x3B

/* Trackpad control lines */
#define BBQ20_TP_RESET_PIN GP16     // active low reset pulse at boot
#define BBQ20_TP_SHUTDOWN_PIN GP24  // held low = sensor enabled
#define BBQ20_TP_MOTION_PIN GP22    // active low when motion data is pending

/* Standalone "end" button above the matrix, folded into cell [6][0] */
#define BBQ20_BTN_PIN GP10

/* ── Backlight (keyboard backlight LED on GP25) ───────────────────────────── */
#define BACKLIGHT_PWM_DRIVER PWMD4
#define BACKLIGHT_PWM_CHANNEL RP2040_PWM_CHANNEL_B

/* Double-tap any key within this window to re-enter the RP2040 BOOTSEL
 * bootloader (alternative to holding BOOTSEL while plugging in). */
#define RP2040_BOOTLOADER_DOUBLE_TAP_RESET
#define RP2040_BOOTLOADER_DOUBLE_TAP_RESET_TIMEOUT 250U

/* ── Trackpad behaviour ─────────────────────────────────────────────────────
 * Three-band pointer acceleration, ported from the stock firmware's
 * apply_acceleration() (registers REG_TP1/REG_TP2/REG_TPG there).
 * Speeds are in trackpad counts per ms, gain is in 1/16 units
 * (16 = 1x, 40 = 2.5x like the stock defaults).
 */
#define BBQ20_TPACCEL_T1 2
#define BBQ20_TPACCEL_T2 8
#define BBQ20_TPACCEL_GAIN 40

/* Smallest dt used for the pointer speed estimate, and the pause after
 * which a new gesture is considered to have started (us). */
#define BBQ20_TPACCEL_MIN_DT_US 100
#define BBQ20_TPACCEL_PAUSE_US (100 * 1000)

/* Hold the trackpad-click key this long without moving to turn the press
 * into a right-button click (mirrors the stock firmware behaviour). */
#define BBQ20_TP_CLICK_HOLD_MS 400

/* Backlight idle timeout, seconds. After this long without any key, encoder
 * or trackpad activity the backlight drops to BBQ20_BKL_TIMEOUT_LEVEL until
 * the next input. 0 disables the timeout, matching the stock firmware
 * default (REG_BK3 = 0 there). Runtime-settable from the VIA "Backlight
 * Timeout" slider (via keymap only) and persisted in the eeconfig user word.
 * The slider is one byte, so the runtime range is 0-255 seconds. */
#ifndef BBQ20_BKL_TIMEOUT_S
#    define BBQ20_BKL_TIMEOUT_S 0
#endif

/* Backlight level shown while the idle timeout is active. 1..8 on this board
 * (8 levels); 0 restores the old "turn the backlight completely off"
 * behaviour. Level 1 is the dimmest level QMK's backlight API can select:
 * the driver maps it through the CIE curve to a PWM duty of about 1.2 %
 * (3 of 257 ticks), so the light is faint but the keyboard stays findable
 * in the dark. */
#ifndef BBQ20_BKL_TIMEOUT_LEVEL
#    define BBQ20_BKL_TIMEOUT_LEVEL 1
#endif
