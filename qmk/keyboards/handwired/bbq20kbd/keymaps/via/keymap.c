// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

/* VIA keymap: identical to the default keymap, remappable at usevia.app
 * once the keyboard definition (via-definitions/bbq20kbd_via.json) has
 * been sideloaded from the Design tab.
 */

#include QMK_KEYBOARD_H
#include "backlight.h"

/* Temporary diagnostic: toggle the backlight on a physical Q press,
 * independent of VIA's dynamic keymap and keyboard HID reports. Remove
 * after bring-up. Q is matrix cell [1][1]. */
void matrix_scan_user(void) {
    static bool q_was_down;
    const bool q_is_down = matrix_is_on(1, 1);
    if (q_is_down && !q_was_down) {
        backlight_toggle();
    }
    q_was_down = q_is_down;
}

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {

    [_BASE] = LAYOUT(
        KB_TP_CLICK, KC_LCTL, KC_LGUI,       KC_ESC,  KC_MUTE,

        KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,
        KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_BSPC,
        MO(_ALT), KC_Z,   KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_DLR,  KC_ENT,
        KC_LSFT, KC_GRV,  KC_SPC,  MO(_SYM), KC_RSFT
    ),

    [_ALT] = LAYOUT(
        _______, _______, _______,          _______, _______,

        KC_HASH, KC_1,    KC_2,    KC_3,    KC_LPRN, KC_RPRN, KC_UNDS, KC_MINS, KC_PLUS, KC_AT,
        KC_ASTR, KC_4,    KC_5,    KC_6,    KC_SLSH, KC_COLN, KC_SCLN, KC_QUOT, KC_DQT,  KC_DEL,
        _______, KC_7,    KC_8,    KC_9,    KC_QUES, KC_EXLM, KC_COMM, KC_DOT,  KC_GRV,  KC_PIPE,
        KC_NUM,  KC_0,    KC_TAB,  _______, KC_CAPS
    ),

    [_SYM] = LAYOUT(
        _______, _______, _______,          _______, _______,

        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, KC_LEFT, KC_DOWN, KC_UP,   KC_RGHT, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______
    ),
};
