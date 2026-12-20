// SPDX-License-Identifier: GPL-2.0-or-later
#include "nut.h"
#include "debounce.h"
#include "ch.h"
#include "chibios_config.h"
#include <string.h>

// Each key must stay at its new level for the selected edge's entire interval.
// Use elapsed cycles (including across wrap), not a truncated millisecond clock.
static uint32_t since[MATRIX_ROWS][MATRIX_COLS];
static matrix_row_t previous[MATRIX_ROWS];
bool nut_keys_busy, nut_debouncing;

void debounce_init(uint8_t rows) {
    (void)rows;
    memset(previous, 0, sizeof(previous));
    nut_keys_busy = nut_debouncing = false;
}

void debounce_free(void) {}

bool debounce(matrix_row_t raw[], matrix_row_t cooked[], uint8_t rows, bool changed) {
    if (!changed && !nut_debouncing) return false;
    const uint32_t now = chSysGetRealtimeCounterX();
    bool updated = false;
    matrix_row_t held = 0, unstable = 0;
    for (uint8_t r = 0; r < rows; ++r) {
        matrix_row_t edges = raw[r] ^ previous[r];
        matrix_row_t pending = raw[r] ^ cooked[r];
        previous[r] = raw[r];
        while (pending) {
            uint8_t c = __builtin_ctz(pending);
            matrix_row_t bit = (matrix_row_t)1 << c;
            pending &= ~bit;
            if (edges & bit) since[r][c] = now;
            uint8_t delay = (raw[r] & bit) ? nut_settings.down : nut_settings.up;
            if (now - since[r][c] >= US2RTC(REALTIME_COUNTER_CLOCK, delay * 100U)) {
                cooked[r] ^= bit;
                updated = true;
            }
        }
        held |= raw[r] | cooked[r];
        unstable |= raw[r] ^ cooked[r];
    }
    nut_keys_busy = held != 0;
    nut_debouncing = unstable != 0;
    return updated;
}
