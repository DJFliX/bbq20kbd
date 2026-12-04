// Copyright 2026 bbq20kbd contributors
// SPDX-License-Identifier: GPL-2.0-or-later

#pragma once

#include_next <mcuconf.h>

// I2C1 for the PAT9125EL trackpad (GP18 = SDA, GP23 = SCL)
#undef RP_I2C_USE_I2C1
#define RP_I2C_USE_I2C1 TRUE

// PWM4 for the backlight on GP25 (PWM4 channel B)
#undef RP_PWM_USE_PWM4
#define RP_PWM_USE_PWM4 TRUE
