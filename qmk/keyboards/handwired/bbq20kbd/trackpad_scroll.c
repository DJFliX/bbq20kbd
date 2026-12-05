// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "trackpad_scroll.h"

/* One wheel step per this many pointer counts. Lower = faster scrolling.
 * Override in config.h if the default feels too slow or too fast. */
#ifndef BBQ20_SCROLL_DIVISOR
#    define BBQ20_SCROLL_DIVISOR 16
#endif

/* Natural scrolling: wheel steps oppose pointer deltas (macOS style).
 * Single place where scroll direction is determined. */
#ifndef BBQ20_SCROLL_INVERT_H
#    define BBQ20_SCROLL_INVERT_H true
#endif
#ifndef BBQ20_SCROLL_INVERT_V
#    define BBQ20_SCROLL_INVERT_V true
#endif

static int8_t bbq20_clamp_wheel(int32_t value) {
    if (value > 127) {
        return 127;
    }
    if (value < -127) {
        return -127;
    }
    return (int8_t)value;
}

static int8_t bbq20_wheel_steps(int16_t delta, int16_t *remainder) {
    const int32_t total = (int32_t)delta + (int32_t)*remainder;
    const int32_t steps = total / BBQ20_SCROLL_DIVISOR;

    *remainder = (int16_t)(total % BBQ20_SCROLL_DIVISOR);
    return bbq20_clamp_wheel(steps);
}

void bbq20_scroll_convert(int16_t dx, int16_t dy, bool scroll_mode, bbq20_scroll_state_t *state, bbq20_scroll_result_t *out) {
    if (!scroll_mode) {
        out->x = dx;
        out->y = dy;
        out->h = 0;
        out->v = 0;
        return;
    }

    int8_t h = bbq20_wheel_steps(dx, &state->h_remainder);
    int8_t v = bbq20_wheel_steps(dy, &state->v_remainder);

    if (BBQ20_SCROLL_INVERT_H) {
        h = (int8_t)-h;
    }
    if (BBQ20_SCROLL_INVERT_V) {
        v = (int8_t)-v;
    }

    out->x = 0;
    out->y = 0;
    out->h = h;
    out->v = v;
}
