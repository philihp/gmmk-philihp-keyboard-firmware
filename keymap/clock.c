#include "clock.h"

static bool     clock_set     = false;
static uint32_t clock_base_ms = 0; // ms of day at the last sync
static uint32_t clock_base_at = 0; // keyboard timer at the last sync

static bool clock_fields_valid(uint8_t hour, uint8_t minute, uint8_t second, uint16_t ms) {
    return hour < 24 && minute < 60 && second < 60 && ms < 1000;
}

static uint32_t clock_fields_to_ms(uint8_t hour, uint8_t minute, uint8_t second, uint16_t ms) {
    return ((uint32_t)hour * 3600UL + (uint32_t)minute * 60UL + second) * 1000UL + ms;
}

bool clock_handle_report(const uint8_t *data, uint8_t length, uint32_t now) {
    if (length < 6 || data[0] != CLOCK_REPORT_TIME) return false;
    const uint16_t ms = ((uint16_t)data[4] << 8) | data[5];
    if (!clock_fields_valid(data[1], data[2], data[3], ms)) return false;
    clock_base_ms = clock_fields_to_ms(data[1], data[2], data[3], ms);
    clock_base_at = now;
    clock_set     = true;
    return true;
}

bool clock_is_set(void) {
    return clock_set;
}

uint32_t clock_ms_of_day(uint32_t now) {
    return (clock_base_ms + (now - clock_base_at)) % CLOCK_MS_PER_DAY;
}
