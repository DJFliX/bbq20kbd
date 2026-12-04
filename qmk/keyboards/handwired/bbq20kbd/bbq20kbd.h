// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include "quantum.h"

/* Layer indices shared between the keyboard-level gesture code and the
 * keymaps. The stock firmware used the Alt and Sym keys as firmware-internal
 * modifiers; here they become momentary layers with the same roles:
 *
 *   _ALT - the "alternate character" layer (numbers & symbols printed on
 *          the keycaps' right legend), plus Alt+Shift -> Caps/Num lock on
 *          the shift keys, like the stock firmware.
 *   _SYM - navigation layer: swiping on the trackpad sends arrows
 *          (Alt+swipe) or Home/End/PgUp/PgDn (Sym+swipe), and H/J/K/L
 *          become arrows.
 */
enum bbq20_layers {
    _BASE = 0,
    _ALT,
    _SYM,
};

/* Custom keycodes (QK_KB range), exposed in VIA as CUSTOM(0)/CUSTOM(1). */
enum bbq20_keycodes {
    KB_TP_CLICK = QK_KB_0, // trackpad click: tap = left button, hold without moving = right button
    KB_TPACCEL,            // toggle the trackpad pointer acceleration
};
