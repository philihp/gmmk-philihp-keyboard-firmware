// Wall clock for the keyboard.
//
// The keyboard has no real-time clock. A program on the host sends the local
// time over Raw HID. The keyboard keeps the time between messages with its
// own millisecond timer.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define CLOCK_MS_PER_DAY 86400000UL

// Raw HID report: 'T', hour (0-23), minute, second, ms high byte, ms low byte.
#define CLOCK_REPORT_TIME 0x54

// Handle one Raw HID report. Returns true if it was a valid time report.
// `now` is the value of the keyboard timer when the report came in.
bool clock_handle_report(const uint8_t *data, uint8_t length, uint32_t now);

// True after the first valid time report.
bool clock_is_set(void);

// Milliseconds since local midnight at keyboard time `now`.
uint32_t clock_ms_of_day(uint32_t now);
