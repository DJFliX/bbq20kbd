// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

/* Default keymap for the BBQ20KBD (BlackBerry Q20 / Classic keyboard).
 *
 * It follows the stock i2c_puppet firmware as closely as QMK allows:
 *
 *  _BASE  The QWERTY layout. The "alt" and "sym" keys become momentary
 *         layer switches. The toolbelt keys default to the same functions
 *         the stock firmware sent over USB: the trackpad click (tap = left
 *         button, hold without moving = right button), Call is Ctrl,
 *         Menu is GUI, and Back is Esc.
 *  _ALT   The alternate characters printed on the keycaps (numbers and
 *         symbols), with Caps/Num lock on the shift keys, matching the
 *         stock firmware's Alt+Shift toggles.
 *  _SYM   Navigation: swiping on the trackpad sends Home/End/PgUp/PgDn
 *         (handled in bbq20kbd.c), and H/J/K/L become arrows.
 *
 * Alt+swipe on the trackpad sends the arrow keys (see bbq20kbd.c).
 */

#include QMK_KEYBOARD_H

const uint16_t PROGMEM keymaps[][MATRIX_ROWS][MATRIX_COLS] = {

    /* ── Base layer ─────────────────────────────────────────────────────────
     *  trackpad click (tap = LMB, hold = RMB), Call = Ctrl, Menu = GUI,
     *  Back = Esc, far-right = Mute
     */
    [_BASE] = LAYOUT(
        KB_TP_CLICK, KC_LCTL, KC_LGUI,       KC_ESC,  KC_MUTE,

        KC_Q,    KC_W,    KC_E,    KC_R,    KC_T,    KC_Y,    KC_U,    KC_I,    KC_O,    KC_P,
        KC_A,    KC_S,    KC_D,    KC_F,    KC_G,    KC_H,    KC_J,    KC_K,    KC_L,    KC_BSPC,
        MO(_ALT), KC_Z,   KC_X,    KC_C,    KC_V,    KC_B,    KC_N,    KC_M,    KC_DLR,  KC_ENT,
        KC_LSFT, KC_GRV,  KC_SPC,  MO(_SYM), KC_RSFT
    ),

    /* ── Alt layer: alternate keycap characters ────────────────────────────
     *  Numbers and symbols match the secondary legends of the Q20
     *  keycaps, as mapped by the stock firmware's kbd_entries table.
     *  The shift keys become Num/Caps lock, like the stock firmware's
     *  Alt+Shift combos.
     */
    [_ALT] = LAYOUT(
        _______, _______, _______,          _______, _______,

        KC_HASH, KC_1,    KC_2,    KC_3,    KC_LPRN, KC_RPRN, KC_UNDS, KC_MINS, KC_PLUS, KC_AT,
        KC_ASTR, KC_4,    KC_5,    KC_6,    KC_SLSH, KC_COLN, KC_SCLN, KC_QUOT, KC_DQT,  KC_DEL,
        _______, KC_7,    KC_8,    KC_9,    KC_QUES, KC_EXLM, KC_COMM, KC_DOT,  KC_GRV,  KC_PIPE,
        KC_NUM,  KC_0,    KC_TAB,  _______, KC_CAPS
    ),

    /* ── Sym layer: navigation ─────────────────────────────────────────────
     *  Trackpad swipes send Home/End/PgUp/PgDn (bbq20kbd.c), and HJKL
     *  become arrows. Everything else falls through.
     */
    [_SYM] = LAYOUT(
        _______, _______, _______,          _______, _______,

        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______, KC_LEFT, KC_DOWN, KC_UP,   KC_RGHT, _______,
        _______, _______, _______, _______, _______, _______, _______, _______, _______, _______,
        _______, _______, _______, _______, _______
    ),
};
