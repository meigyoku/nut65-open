// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

// Override the generic WB32 board's periodic SysTick. TIM2 is 16-bit.
// Keep 32-bit intervals and the V3 50 us time unit for short waits.
#include_next <chconf.h>
#undef CH_CFG_ST_RESOLUTION
#define CH_CFG_ST_RESOLUTION 16
#undef CH_CFG_ST_TIMEDELTA
#define CH_CFG_ST_TIMEDELTA 2
