// Runs the lighting effect on the host, with the small part of QMK that it uses.
//
// stdin:  98 LED positions "x y", then one line for each frame:
//         <time> <number of hits> <led> <ticks> <led> <ticks> ...
//         <time> is ms of the day, or -1 for a keyboard without a clock.
//         Hits are oldest first. A tick is the ms since the hit.
// stdout: for each frame, 98 entries "hue,sat,duty".
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "clock.h"
#include "raster.h"
#include "config.h"

#define LEDS 98
#define MAX(a, b) ((a) > (b) ? (a) : (b))

typedef struct { uint8_t x, y; } led_point_t;
typedef struct { uint8_t r, g, b; } rgb_t;
typedef struct { uint8_t h, s, v; } hsv_t;
typedef struct { bool init; } effect_params_t;

static struct { led_point_t point[LEDS]; } g_led_config;
static struct {
    uint8_t  count, x[LED_HITS_TO_REMEMBER], y[LED_HITS_TO_REMEMBER];
    uint16_t tick[LED_HITS_TO_REMEMBER];
} g_last_hit_tracker;
static uint32_t g_rgb_timer;
static rgb_t    frame[LEDS];

static uint8_t rgb_matrix_get_val(void) { return 255; }
static uint8_t scale8(uint8_t i, uint8_t scale) { return ((uint16_t)i * (1 + (uint16_t)scale)) >> 8; }
static rgb_t rgb_matrix_hsv_to_rgb(hsv_t c) { return (rgb_t){c.h, c.s, c.v}; } // keep h, s, v for the tests
static void rgb_matrix_set_color(int i, uint8_t r, uint8_t g, uint8_t b) { frame[i] = (rgb_t){r, g, b}; }
static bool rgb_matrix_check_finished_leds(uint8_t led_max) { return led_max < LEDS; }

#define RGB_MATRIX_EFFECT(name)
#define RGB_MATRIX_CUSTOM_EFFECT_IMPLS
#define RGB_MATRIX_USE_LIMITS(min, max) const uint8_t min = 0, max = LEDS; (void)params
#define RGB_MATRIX_TEST_LED_FLAGS()
#include "rgb_matrix_user.inc"

static bool set_clock(long ms) {
    const long    s          = ms / 1000;
    const uint8_t report[32] = {CLOCK_REPORT_TIME, s / 3600, s / 60 % 60, s % 60, (ms % 1000) >> 8, (ms % 1000) & 0xFF};
    return clock_handle_report(report, sizeof(report), g_rgb_timer);
}

int main(void) {
    for (int i = 0; i < LEDS; i++) {
        if (scanf("%hhu %hhu", &g_led_config.point[i].x, &g_led_config.point[i].y) != 2) return 1;
    }
    long ms;
    while (scanf("%ld %hhu", &ms, &g_last_hit_tracker.count) == 2) {
        if (g_last_hit_tracker.count > LED_HITS_TO_REMEMBER) return 1;
        for (int j = 0; j < g_last_hit_tracker.count; j++) {
            int led;
            if (scanf("%d %hu", &led, &g_last_hit_tracker.tick[j]) != 2 || led < 0 || led >= LEDS) return 1;
            g_last_hit_tracker.x[j] = g_led_config.point[led].x;
            g_last_hit_tracker.y[j] = g_led_config.point[led].y;
        }
        if (ms >= 0 && !set_clock(ms)) return 1;
        effect_params_t params = {0};
        HUE_CLOCK_SPLASH(&params);
        for (int i = 0; i < LEDS; i++) printf("%u,%u,%u%c", frame[i].r, frame[i].g, frame[i].b, i + 1 < LEDS ? ' ' : '\n');
    }
    return 0;
}
