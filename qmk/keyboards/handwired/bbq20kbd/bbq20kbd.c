// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

/* QMK port of the Solder Party BBQ20KBD firmware (the "i2c_puppet"
 * project). This file carries over everything the stock firmware did in
 * touchpad.c / usb.c / backlight.c that QMK does not provide generically:
 *
 *  - a PAT9125EL pointing device driver (QMK has no built-in driver for it)
 *  - the three-band USB pointer acceleration (REG_TP1/TP2/TPG there)
 *  - the swipe gestures: hold Alt + swipe = arrow keys, Sym + swipe =
 *    Home/End/PgUp/PgDn, with the stock 100 ms cooldown
 *  - the toolbelt click key: tap = left mouse button, hold without
 *    moving = right mouse button
 *  - optional idle backlight timeout (disabled by default, like the stock
 *    firmware)
 */

#include "bbq20kbd.h"
#include "gpio.h"
#include "i2c_master.h"
#include "pointing_device.h"
#include "timer.h"
#include "trackpad_scroll.h"
#include "wait.h"

#include "backlight.h"
#include "backlight_timeout.h"
#include "eeconfig.h"
#ifdef VIA_ENABLE
#    include "via.h"
#endif

#include <stdbool.h>
#include <stdint.h>

/* ── PAT9125EL register map (from the stock firmware's touchpad.c) ──────── */
#define PAT_REG_PID 0x00
#define PAT_REG_REV 0x01
#define PAT_REG_MOTION 0x02
#define PAT_REG_DELTA_X 0x03
#define PAT_REG_DELTA_Y 0x04
#define PAT_BIT_MOTION_MOT (1 << 7)
#define PAT_BIT_MOTION_OVF (1 << 4)

#define PAT_I2C_TIMEOUT 100

/* ── Swipe gestures, ported from the stock touchpad.c ───────────────────── */
#define SWIPE_COOLDOWN_MS 100
#define MOTION_IS_SWIPE(i, j) (((i >= 15) || (i <= -15)) && ((j >= -5) && (j <= 5)))

/* Pointer acceleration gain is expressed in 1/16 units. */
#define TPACCEL_GAIN_OFF 16

/* ── Runtime state ──────────────────────────────────────────────────────── */
static struct {
    /* acceleration */
    bool     accel_enabled;
    uint32_t last_touch_us;

    /* gestures */
    uint32_t last_swipe_ms;

    /* two-axis scroll accumulator */
    bbq20_scroll_state_t scroll;

    /* trackpad click key */
    bool     click_down;
    bool     click_is_right;
    bool     click_moved;
    uint32_t click_down_ms;
} tp = {
    .accel_enabled = true,
};

/* ── PAT9125EL helpers ──────────────────────────────────────────────────── */

static bool pat_read_reg(uint8_t reg, uint8_t *val) {
    /* QMK's i2c_read_register() takes the 8-bit address (it shifts right
     * before calling ChibiOS), so the 7-bit address is shifted left here.
     * Passing the bare 7-bit value would target the wrong device. */
    return i2c_read_register(BBQ20_TP_I2C_ADDR << 1, reg, val, 1, PAT_I2C_TIMEOUT) == I2C_STATUS_SUCCESS;
}

/* ── Pointing device "custom" driver hooks ─────────────────────────────── */

bool pointing_device_driver_init(void) {
    i2c_init();

    /* MOTION is an (open-drain) active-low interrupt line; enable the
     * internal pull-up so it reads inactive even if the board lacks one. */
    gpio_set_pin_input_high(BBQ20_TP_MOTION_PIN);

    /* Bring the sensor up, same sequence as the stock touchpad_init(). */
    gpio_set_pin_output(BBQ20_TP_SHUTDOWN_PIN);
    gpio_write_pin_low(BBQ20_TP_SHUTDOWN_PIN); // low = sensor out of shutdown

    gpio_set_pin_output(BBQ20_TP_RESET_PIN);

    /* Pulse reset and make sure the sensor actually answers on the bus.
     * Retrying costs nothing at boot and covers units that need a little
     * longer to come out of reset. */
    for (uint8_t attempt = 0; attempt < 3; attempt++) {
        gpio_write_pin_low(BBQ20_TP_RESET_PIN);
        wait_ms(100);
        gpio_write_pin_high(BBQ20_TP_RESET_PIN);
        wait_ms(10);

        uint8_t pid = 0;
        if (pat_read_reg(PAT_REG_PID, &pid)) {
            break;
        }
    }

    /* Keep polling even if the first ack was missed; a late-starting
     * sensor will still be picked up. */
    return true;
}

report_mouse_t pointing_device_driver_get_report(report_mouse_t mouse_report) {
    /* Only talk to the sensor when its MOTION line is asserted (active
     * low) - the equivalent of the stock firmware's motion IRQ. */
    if (gpio_read_pin(BBQ20_TP_MOTION_PIN)) {
        return mouse_report;
    }

    uint8_t motion = 0;
    if (!pat_read_reg(PAT_REG_MOTION, &motion) || !(motion & PAT_BIT_MOTION_MOT)) {
        return mouse_report;
    }

    uint8_t raw_x = 0, raw_y = 0;
    if (!pat_read_reg(PAT_REG_DELTA_X, &raw_x) || !pat_read_reg(PAT_REG_DELTA_Y, &raw_y)) {
        return mouse_report;
    }

    /* Signed deltas; the stock firmware inverts X and keeps Y as-is. */
    int x = -(int)(int8_t)raw_x;
    int y = (int)(int8_t)raw_y;

    if (x != 0 || y != 0) {
        tp.click_moved = true; // moving cancels the click-key right-click hold
    }

    /* ── Three-band pointer acceleration, ported from the stock usb.c ─── */
    if (tp.accel_enabled && BBQ20_TPACCEL_GAIN > TPACCEL_GAIN_OFF) {
        const uint32_t now_us  = timer_read32() * 1000U;
        const uint32_t dt_us   = now_us - tp.last_touch_us;
        tp.last_touch_us       = now_us;

        int speed = 0;
        if (dt_us < BBQ20_TPACCEL_PAUSE_US) {
            uint32_t dt = (dt_us < BBQ20_TPACCEL_MIN_DT_US) ? BBQ20_TPACCEL_MIN_DT_US : dt_us;
            const int ax = (x < 0) ? -x : x;
            const int ay = (y < 0) ? -y : y;
            const int mag = (ax > ay) ? ax : ay;
            speed = (mag * 1000) / (int)dt;
        }

        int gain = TPACCEL_GAIN_OFF; // 1x below T1
        if (speed >= BBQ20_TPACCEL_T2) {
            gain = BBQ20_TPACCEL_GAIN;
        } else if (speed >= BBQ20_TPACCEL_T1) {
            gain = (TPACCEL_GAIN_OFF + BBQ20_TPACCEL_GAIN) / 2;
        }

        x = (x * gain) / TPACCEL_GAIN_OFF;
        y = (y * gain) / TPACCEL_GAIN_OFF;
    }

    /* Constrain to the HID report range. */
    mouse_report.x = (x > 127) ? 127 : ((x < -127) ? -127 : x);
    mouse_report.y = (y > 127) ? 127 : ((y < -127) ? -127 : y);

    return mouse_report;
}

/* ── Gestures and the click key ─────────────────────────────────────────── */

report_mouse_t pointing_device_task_kb(report_mouse_t mouse_report) {
    const bool alt_layer    = layer_state_is(_ALT);
    const bool sym_layer    = layer_state_is(_SYM);
    const bool scroll_layer = layer_state_is(_SCROLL);

    /* Layer 3 turns the trackpad into a two-axis scroll wheel. In every
     * other mode the helper passes pointer deltas through unchanged. */
    bbq20_scroll_result_t motion;
    bbq20_scroll_convert((int16_t)mouse_report.x, (int16_t)mouse_report.y, scroll_layer, &tp.scroll, &motion);

    int x = motion.x;
    int y = motion.y;
    int h = motion.h;
    int v = motion.v;

    /* Preserve the existing Alt/Sym swipe gestures. Scroll mode wins when
     * layer 3 is held, so the swipe block is skipped in that mode. */
    if (!scroll_layer && (alt_layer || sym_layer) && (x != 0 || y != 0)) {
        if (timer_elapsed32(tp.last_swipe_ms) > SWIPE_COOLDOWN_MS) {
            uint16_t key = KC_NO;

            if (MOTION_IS_SWIPE(y, x)) {
                key = alt_layer ? (y < 0 ? KC_UP : KC_DOWN)     // Alt + vertical swipe
                                : (y < 0 ? KC_PGUP : KC_PGDN);  // Sym + vertical swipe
            } else if (MOTION_IS_SWIPE(x, y)) {
                key = alt_layer ? (x < 0 ? KC_LEFT : KC_RIGHT)   // Alt + horizontal swipe
                                : (x < 0 ? KC_HOME : KC_END);   // Sym + horizontal swipe
            }

            if (key != KC_NO) {
                tap_code_delay(key, 10);
                tp.last_swipe_ms = timer_read32();
            }
        }

        /* Motion is consumed either way. */
        x = 0;
        y = 0;
    }

    /* Trackpad click key: while held, inject its mouse button. A hold
     * without movement turns into a right-click, mirroring the stock
     * firmware's KEY_JOY_CENTER handling.
     *
     * QMK retains mouse buttons between reports (pointing_device_send()
     * zeroes the report except for the button bits), so both bits must be
     * cleared before applying the current state - otherwise the first
     * click stays pressed until reboot. */
    const uint8_t click_buttons = (1U << POINTING_DEVICE_BUTTON1) | (1U << POINTING_DEVICE_BUTTON2);
    mouse_report.buttons &= ~click_buttons;
    if (tp.click_down) {
        if (!tp.click_is_right && !tp.click_moved && timer_elapsed32(tp.click_down_ms) > BBQ20_TP_CLICK_HOLD_MS) {
            tp.click_is_right = true;
        }
        mouse_report.buttons |= (tp.click_is_right ? (1U << POINTING_DEVICE_BUTTON2) : (1U << POINTING_DEVICE_BUTTON1));
    }

    mouse_report.x = (int8_t)x;
    mouse_report.y = (int8_t)y;
    mouse_report.h = (int8_t)h;
    mouse_report.v = (int8_t)v;

    return pointing_device_task_user(mouse_report);
}

/* ── Backlight timeout state ─────────────────────────────────────────────── */

static struct {
    uint8_t  timeout_s;     // 0 = never time out
    bool     timed_out;
    uint32_t last_input;    // last seen last_input_activity_time()
    uint32_t last_activity; // when the current idle period started
} bkl = {
    .timeout_s = BBQ20_BKL_TIMEOUT_S,
};

static void bbq20_bkl_cancel_dim(void);

/* ── Custom keycodes ────────────────────────────────────────────────────── */

bool process_record_kb(uint16_t keycode, keyrecord_t *record) {
    if (record->event.pressed && IS_BACKLIGHT_KEYCODE(keycode)) {
        /* Restore the configured brightness before QMK's process_backlight()
         * runs, so BL_TOGG/BL_ON/BL_UP/BL_OFF operate on the real state
         * instead of the dimmed PWM output. */
        bbq20_bkl_cancel_dim();
    }

    switch (keycode) {
        case KB_TP_CLICK:
            if (record->event.pressed) {
                tp.click_down    = true;
                tp.click_is_right = false;
                tp.click_moved   = false;
                tp.click_down_ms = timer_read32();
            } else {
                tp.click_down    = false;
                tp.click_is_right = false;
            }
            return false;

        case KB_TPACCEL:
            if (record->event.pressed) {
                tp.accel_enabled = !tp.accel_enabled;
            }
            return false;
    }

    return process_record_user(keycode, record);
}

/* Cancel the dim overlay for a BL_* key. The keycode handler that follows
 * sets the real level/effect; housekeeping_task_kb() re-syncs breathing from
 * the resulting state on its next tick.
 * Unlike wake(), it never re-enables a disabled backlight: BL_TOGG must see
 * the off state, not a light we just turned on. */
static void bbq20_bkl_cancel_dim(void) {
    if (!bkl.timed_out) {
        return;
    }
    bkl.timed_out = false;
    if (is_backlight_enabled()) {
        backlight_set(get_backlight_level());
    }
}

/* ── Backlight idle timeout ────────────────────────────────────────────────
 * Drops the backlight to BBQ20_BKL_TIMEOUT_LEVEL after bkl.timeout_s without
 * input and restores the configured level on the next key press, encoder
 * turn or trackpad motion. The dim write goes through the PWM driver only,
 * so backlight_config.level (what VIA and BL_* see) never changes.
 */
static void bbq20_bkl_wake(void) {
    if (!bkl.timed_out) {
        return;
    }
    bkl.timed_out = false;

    if (!is_backlight_enabled()) {
        if (get_backlight_level() == 0) {
            return;
        }
        backlight_enable_noeeprom();
    } else {
        /* Cancel the dim overlay. backlight_config.level never changed, so
         * writing it back through the driver restores the user's level. */
        backlight_set(get_backlight_level());
    }
}

void housekeeping_task_kb(void) {
    const uint32_t now   = timer_read32();
    const uint32_t input = last_input_activity_time();

    if (bkl.last_input != input) {
        bkl.last_input    = input;
        bkl.last_activity = now;
        bbq20_bkl_wake();
    }

    if (!bkl.timed_out && is_backlight_enabled() && bbq20_bkl_timeout_due(now, bkl.last_activity, bkl.timeout_s)) {
        bkl.timed_out = true;
    }

#if defined(BACKLIGHT_BREATHING)
    /* Keep the breathing timer in step with the current backlight state.
     * process_backlight() returns false for BL_* keycodes, so QMK never runs
     * post_process_record_kb() for them, and backlight_disable_noeeprom()
     * does not stop the ChibiOS breathing timer. Resolve it here instead. */
    if (!bkl.timed_out && is_backlight_enabled() && get_backlight_level() > 0 && is_backlight_breathing()) {
        if (!is_breathing()) {
            breathing_enable();
        }
    } else if (is_breathing()) {
        breathing_disable(); // restores the configured level
    }
#endif

    if (bkl.timed_out) {
        /* Re-apply every tick: a VIA brightness/effect change writes the PWM
         * behind our back while the timeout is active. */
        const uint8_t dim = bbq20_bkl_dim_level(BBQ20_BKL_TIMEOUT_LEVEL, get_backlight_level());
        if (dim == 0) {
            backlight_disable_noeeprom();
        } else {
            backlight_set(dim);
        }
    } else if (!is_backlight_enabled()) {
        /* QMK's disable paths and breathing_disable() can leave the PWM at
         * the configured level while the backlight is marked off. */
        backlight_set(0);
    }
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
            if (*value_id != id_bbq20_bkl_timeout) {
                *command_id = id_unhandled;
                break;
            }
            bbq20_bkl_wake(); // changing the setting counts as activity
            bkl.last_activity = timer_read32();
            bkl.timeout_s = value_data[0];
            break;
        case id_custom_get_value:
            if (*value_id != id_bbq20_bkl_timeout) {
                *command_id = id_unhandled;
                break;
            }
            value_data[0] = bkl.timeout_s;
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
    bkl.last_activity = timer_read32();
    keyboard_post_init_user();
}
