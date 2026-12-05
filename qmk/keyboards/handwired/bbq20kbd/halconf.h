// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

// I2C is needed for the PAT9125EL trackpad, PWM for the backlight driver.
// (I2C_DRIVER_REQUIRED in rules.mk also passes -DHAL_USE_I2C=TRUE, the
// define here is kept explicit for clarity.)
#define HAL_USE_I2C TRUE
#define HAL_USE_PWM TRUE

#include_next <halconf.h>
