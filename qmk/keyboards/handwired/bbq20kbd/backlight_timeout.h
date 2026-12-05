// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include <stdbool.h>
#include <stdint.h>

/* True when more than timeout_s seconds have elapsed since last_activity.
 * Unsigned subtraction keeps a 32-bit timer wrap from producing a spurious
 * timeout. timeout_s == 0 disables the timeout. */
bool bbq20_bkl_timeout_due(uint32_t now, uint32_t last_activity, uint8_t timeout_s);
