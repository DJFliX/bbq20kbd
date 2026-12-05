// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int16_t h_remainder;
    int16_t v_remainder;
} bbq20_scroll_state_t;

typedef struct {
    int16_t x;
    int16_t y;
    int8_t  h;
    int8_t  v;
} bbq20_scroll_result_t;

void bbq20_scroll_convert(int16_t dx, int16_t dy, bool scroll_mode, bbq20_scroll_state_t *state, bbq20_scroll_result_t *out);
