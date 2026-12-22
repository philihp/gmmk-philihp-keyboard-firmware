#include "raster.h"

#include <stdbool.h>
#include <stddef.h>

// Positions are LED units (g_led_config). One unit of distance here is 1/256
// of the key pitch, which is 14.5 LED units across and 11.5 down.
#define PITCH_X2 29
#define PITCH_Y2 23

// Two digits side by side. The five rows of a digit are the number row, the
// three letter rows and the space bar row. The gap is around the space bar.
//
// These positions are not free: each digit pair must differ by one full key or
// more, and the rows are staggered. If you move a digit, run the tests.
#define DIGIT_WIDTH 48
#define TENS_X 29
#define ONES_X 122
#define TOP_Y 15
#define MIDDLE_Y 38
#define BOTTOM_Y 61

// A pixel is white up to STROKE from the center line of a segment. Then it
// falls on a ramp of length SOFT to black (0.3 and 0.4 of the key pitch).
#define STROKE 77
#define SOFT 102

#define SEGMENTS 7
#define HOUR_MS 3600000UL
#define MINUTE_MS 60000UL

_Static_assert(60000 % RASTER_CYCLE_MS == 0, "the cycle must divide one minute");
_Static_assert(2 * RASTER_SHOW_MS <= RASTER_CYCLE_MS, "both numbers must fit in the cycle");
_Static_assert(RASTER_FADE_MS > 0 && 2 * RASTER_FADE_MS <= RASTER_SHOW_MS, "the fades must fit in the show time");

typedef struct {
    uint8_t x0, y0, x1, y1;
} segment_t;

// x is relative to the left edge of the digit.
static const segment_t segments[SEGMENTS] = {
    {0, TOP_Y, DIGIT_WIDTH, TOP_Y},                 // a: top
    {DIGIT_WIDTH, TOP_Y, DIGIT_WIDTH, MIDDLE_Y},    // b: top right
    {DIGIT_WIDTH, MIDDLE_Y, DIGIT_WIDTH, BOTTOM_Y}, // c: bottom right
    {0, BOTTOM_Y, DIGIT_WIDTH, BOTTOM_Y},           // d: bottom
    {0, MIDDLE_Y, 0, BOTTOM_Y},                     // e: bottom left
    {0, TOP_Y, 0, MIDDLE_Y},                        // f: top left
    {0, MIDDLE_Y, DIGIT_WIDTH, MIDDLE_Y},           // g: middle
};

// Bit n is segment n (bit 0 = a ... bit 6 = g).
static const uint8_t digit_segments[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

static const uint8_t gamma_1_8[256] = {
      0,   0,   0,   0,   0,   0,   0,   0,   1,   1,   1,   1,   1,   1,   1,   2,
      2,   2,   2,   2,   3,   3,   3,   3,   4,   4,   4,   4,   5,   5,   5,   6,
      6,   6,   7,   7,   8,   8,   8,   9,   9,  10,  10,  10,  11,  11,  12,  12,
     13,  13,  14,  14,  15,  15,  16,  16,  17,  17,  18,  18,  19,  19,  20,  21,
     21,  22,  22,  23,  24,  24,  25,  26,  26,  27,  28,  28,  29,  30,  30,  31,
     32,  32,  33,  34,  35,  35,  36,  37,  38,  38,  39,  40,  41,  41,  42,  43,
     44,  45,  46,  46,  47,  48,  49,  50,  51,  52,  53,  53,  54,  55,  56,  57,
     58,  59,  60,  61,  62,  63,  64,  65,  66,  67,  68,  69,  70,  71,  72,  73,
     74,  75,  76,  77,  78,  79,  80,  81,  82,  83,  84,  86,  87,  88,  89,  90,
     91,  92,  93,  95,  96,  97,  98,  99, 100, 102, 103, 104, 105, 107, 108, 109,
    110, 111, 113, 114, 115, 116, 118, 119, 120, 122, 123, 124, 126, 127, 128, 129,
    131, 132, 134, 135, 136, 138, 139, 140, 142, 143, 145, 146, 147, 149, 150, 152,
    153, 154, 156, 157, 159, 160, 162, 163, 165, 166, 168, 169, 171, 172, 174, 175,
    177, 178, 180, 181, 183, 184, 186, 188, 189, 191, 192, 194, 195, 197, 199, 200,
    202, 204, 205, 207, 208, 210, 212, 213, 215, 217, 218, 220, 222, 224, 225, 227,
    229, 230, 232, 234, 236, 237, 239, 241, 243, 244, 246, 248, 250, 251, 253, 255,
};

static uint32_t min_u32(uint32_t a, uint32_t b) {
    return a < b ? a : b;
}

static int32_t max_i32(int32_t a, int32_t b) {
    return a > b ? a : b;
}

// Distance from v to the range low..high. It is 0 inside the range.
static int32_t outside(int32_t v, int32_t low, int32_t high) {
    return max_i32(0, max_i32(low - v, v - high));
}

// Value of a pixel for its distance from a segment.
static uint8_t coverage(int32_t distance) {
    if (distance <= STROKE) return 255;
    if (distance >= STROKE + SOFT) return 0;
    return (uint8_t)((STROKE + SOFT - distance) * 255 / SOFT);
}

static uint8_t segment_pixel(segment_t s, int32_t x, int32_t y) {
    return coverage(max_i32(outside(x, s.x0, s.x1) * 512 / PITCH_X2, outside(y, s.y0, s.y1) * 512 / PITCH_Y2));
}

static uint8_t digit_pixel(uint8_t digit, int32_t x, int32_t y) {
    uint8_t value = 0;
    for (size_t i = 0; i < SEGMENTS; i++) {
        if (digit_segments[digit] & (1 << i)) value = (uint8_t)max_i32(value, segment_pixel(segments[i], x, y));
    }
    return value;
}

static uint8_t number_pixel(uint8_t number, bool leading_zero, uint8_t x, uint8_t y) {
    const uint8_t tens = (number >= 10 || leading_zero) ? digit_pixel(number / 10, (int32_t)x - TENS_X, y) : 0;
    return (uint8_t)max_i32(tens, digit_pixel(number % 10, (int32_t)x - ONES_X, y));
}

static uint8_t hour_12(uint32_t ms) {
    const uint8_t hour = (ms / HOUR_MS) % 12;
    return hour == 0 ? 12 : hour;
}

// Brightness of a number `at` ms after it starts: fade in, hold, fade out.
static uint32_t envelope(uint32_t at) {
    return min_u32(RASTER_FADE_MS, min_u32(at, RASTER_SHOW_MS - at));
}

uint8_t raster_clock_pixel(uint32_t ms, uint8_t x, uint8_t y) {
    const uint32_t at      = ms % RASTER_CYCLE_MS;
    const bool     is_hour = at < RASTER_SHOW_MS;
    if (at >= 2 * RASTER_SHOW_MS) return 0;
    const uint8_t value = is_hour ? number_pixel(hour_12(ms), false, x, y) : number_pixel((ms / MINUTE_MS) % 60, true, x, y);
    return (uint8_t)(value * envelope(at % RASTER_SHOW_MS) / RASTER_FADE_MS);
}

uint8_t raster_difference(uint8_t value, uint8_t mask) {
    return value > mask ? value - mask : mask - value;
}

uint8_t raster_gamma(uint8_t value) {
    return gamma_1_8[value];
}
