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
 *  - optional idle dimming of the backlight (disabled by default, like the
 *    stock firmware)
 */

#include "bbq20kbd.h"
#include "gpio.h"
#include "i2c_master.h"
#include "pointing_device.h"
#include "timer.h"
#include "trackpad_scroll.h"
#include "wait.h"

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

#if BBQ20_BKL_IDLE_DIM_MS > 0
    /* backlight idle dimming */
    bool     dimmed;
    uint8_t  saved_level;
#endif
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

/* ── Custom keycodes ────────────────────────────────────────────────────── */

bool process_record_kb(uint16_t keycode, keyrecord_t *record) {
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

/* ── Optional backlight idle dimming (off by default) ───────────────────── */

#if BBQ20_BKL_IDLE_DIM_MS > 0
void housekeeping_task_kb(void) {
    static uint32_t last_activity = 0;

    const uint32_t now = timer_read32();
    if (last_activity != last_input_activity_time()) {
        last_activity = last_input_activity_time();

        if (tp.dimmed) {
            backlight_set(tp.saved_level);
            tp.dimmed = false;
        }
    } else if (!tp.dimmed && (now - last_activity) > BBQ20_BKL_IDLE_DIM_MS) {
        tp.saved_level = backlight_level();
        backlight_set(BBQ20_BKL_DIM_LEVEL);
        tp.dimmed = true;
    }

    housekeeping_task_user();
}
#endif
