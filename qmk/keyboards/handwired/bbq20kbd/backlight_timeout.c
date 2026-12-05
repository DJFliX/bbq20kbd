// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#include "backlight_timeout.h"

bool bbq20_bkl_timeout_due(uint32_t now, uint32_t last_activity, uint8_t timeout_s) {
    if (timeout_s == 0) {
        return false;
    }
    return (uint32_t)(now - last_activity) > ((uint32_t)timeout_s * 1000U);
}

uint8_t bbq20_bkl_dim_level(uint8_t configured, uint8_t current) {
    if (configured == 0) {
        return 0;
    }
    return (configured < current) ? configured : current;
}
