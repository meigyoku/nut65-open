// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { NUT_SYNC, NUT_STRIP, NUT_BATTERY, NUT_MODES };
enum { NUT_READ, NUT_WRITE, NUT_NEXT, NUT_CALIBRATE, NUT_OFF, NUT_DIAG };
enum { NUT_OK, NUT_INVALID, NUT_BUSY };
enum { NUT_FN_V5 = 0xA4 };
enum { NUT_LED_COUNT = 80, NUT_LIMIT = 80, NUT_VERSION = 13, NUT_DEEP_OFF = 254 };

typedef struct {
    uint8_t light_s, deep_min;
} nut_timeout_t;

typedef struct {
    nut_timeout_t dongle, bt;
} nut_sleep_t;

#define NUT_SLEEP_DEFAULTS ((nut_sleep_t){{30, 10}, {15, 15}})
static inline bool nut_timeout_valid(nut_timeout_t t) {
    switch (t.light_s) {
        case 0: case 5: case 10: case 15: case 30: case 45: case 60:
        case 90: case 120: case 180: case 240: break;
        default: return false;
    }
    switch (t.deep_min) {
        case NUT_DEEP_OFF: return true; // Keep erased and all-zero EEPROM invalid.
        case 1: case 2: case 3: case 5: case 10: case 15: case 20: case 30:
            return t.light_s < 60u * t.deep_min;
        default: return false;
    }
}

static inline bool nut_sleep_valid(nut_sleep_t s) {
    return nut_timeout_valid(s.dongle) && nut_timeout_valid(s.bt);
}

extern bool nut_keys_busy, nut_debouncing;
bool nut_radio_pending(void);
void nut_radio_request(void);
void nut_radio_diagnostics(uint8_t *p);
void nut_radio_resting(bool asleep);
void nut_radio_reset(void);
void nut_radio_prepare_cutoff(void);
void nut_storage_idle(void);

typedef struct {
    uint8_t down, up; // Units of 100 microseconds.
    uint8_t socd, mode;
} nut_settings_t;

#define NUT_DEFAULTS ((nut_settings_t){40, 40, 0, NUT_SYNC})
extern nut_settings_t nut_settings;
bool nut_command(uint8_t *data, uint8_t length);
void nut_reset_keys(void);
void nut_apple_release(void);

static inline bool nut_valid(nut_settings_t s) {
    return s.down <= NUT_LIMIT && s.up <= NUT_LIMIT && s.socd <= 1 && s.mode < NUT_MODES;
}

// Round to the nearest pixel, keeping a non-empty bar for any positive charge.
static inline uint8_t nut_pixels(uint8_t percent) {
    return percent <= 100 ? (percent * NUT_LED_COUNT + 50) / 100 : 0;
}

typedef struct {
    uint8_t held[2]; // Reference counts also handle VIA mappings with duplicate keys.
    uint8_t active;  // 0 = neutral, 1/2 = negative/positive direction.
} nut_axis_t;

static inline void nut_axis_event(nut_axis_t *axis, uint8_t side, bool pressed) {
    if (pressed) {
        axis->held[side]++;
        axis->active = side + 1;
    } else if (axis->held[side] && !--axis->held[side] && axis->active == side + 1) {
        axis->active = axis->held[side ^ 1] ? (side ^ 1) + 1 : 0;
    }
}
