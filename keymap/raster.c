#include "raster.h"

#include <stdbool.h>
#include <stddef.h>

// Positions are LED units (g_led_config): the board is 224 wide and 64 high.
// The text is `int32_t` in 1/16 of an LED unit across, so that it moves
// smoothly between two LEDs.
#define SUB 16

// The key pitch is 14.5 LED units across and 11.5 down.
#define PITCH_X (29 * SUB / 2)
#define PITCH_Y2 23

// A digit is as high as the board. The top line is on the F row, the middle
// line is on the QWERTY row, and the bottom line is on both the ZXCV row and
// the space bar row, because the space bar row has too few LEDs for a line.
#define TOP_Y 0
#define MIDDLE_Y 28
#define BOTTOM_Y 55
#define COLON_HIGH_Y 15
#define COLON_LOW_Y 38
#define DIGIT_WIDTH 44
// Space between two digits: three key pitches. The colon has 2.5 on each side.
#define DIGIT_GAP 44
#define COLON_GAP 36

// The text starts just past the right edge and moves TRAVEL in one pass. The
// longest text ("00:00") is 336 wide, so it is past the left edge after 588. The
// rest of TRAVEL is a pause of about 1 second with black keys.
#define START_X 238
#define TRAVEL 625

// A pixel is white up to a distance from the center line of a segment. Then
// it falls on a ramp to black. The unit is 1/256 of the key pitch. The ramp
// across is long, so that a moving line gives its light to the next key
// without a dark step.
#define STROKE_X 77
#define SOFT_X 154
#define STROKE_Y 141
#define SOFT_Y 77

#define SEGMENTS 7
#define HOUR_MS 3600000UL
#define MINUTE_MS 60000UL

_Static_assert(60000 % RASTER_PASS_MS == 0, "the pass must divide one minute");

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

// Bit n is segment n (bit 0 = a ... bit 6 = g). A 1 uses the left segments,
// because it is only one line wide.
static const uint8_t digit_segments[10] = {0x3F, 0x30, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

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

static int32_t max_i32(int32_t a, int32_t b) {
    return a > b ? a : b;
}

static uint8_t min_u8(uint8_t a, uint8_t b) {
    return a < b ? a : b;
}

static uint8_t max_u8(uint8_t a, uint8_t b) {
    return a > b ? a : b;
}

// Distance from v to the range low..high. It is 0 inside the range.
static int32_t outside(int32_t v, int32_t low, int32_t high) {
    return max_i32(0, max_i32(low - v, v - high));
}

// 255 up to `stroke`, then a ramp of length `soft` down to 0.
static uint8_t ramp(int32_t distance, int32_t stroke, int32_t soft) {
    if (distance <= stroke) return 255;
    if (distance >= stroke + soft) return 0;
    return (uint8_t)((stroke + soft - distance) * 255 / soft);
}

// Value of the pixel (x, y) for one segment. x is in 1/16 of an LED unit.
static uint8_t segment_pixel(segment_t s, int32_t x, int32_t y) {
    const uint8_t across = ramp(outside(x, s.x0 * SUB, s.x1 * SUB) * 256 / PITCH_X, STROKE_X, SOFT_X);
    if (across == 0) return 0;
    return min_u8(across, ramp(outside(y, s.y0, s.y1) * 512 / PITCH_Y2, STROKE_Y, SOFT_Y));
}

static uint8_t digit_pixel(uint8_t digit, int32_t x, int32_t y) {
    uint8_t value = 0;
    for (size_t i = 0; i < SEGMENTS; i++) {
        if (digit_segments[digit] & (1 << i)) value = max_u8(value, segment_pixel(segments[i], x, y));
    }
    return value;
}

static uint8_t colon_pixel(int32_t x, int32_t y) {
    const segment_t high = {0, COLON_HIGH_Y, 0, COLON_HIGH_Y};
    const segment_t low  = {0, COLON_LOW_Y, 0, COLON_LOW_Y};
    return max_u8(segment_pixel(high, x, y), segment_pixel(low, x, y));
}

// Distance from the left edge of a digit to the left edge of the next glyph.
static int32_t digit_advance(uint8_t digit, int32_t gap) {
    return ((digit == 1 ? 0 : DIGIT_WIDTH) + gap) * SUB;
}

// Value of the text "hh:mm". x is relative to the left edge of the text.
static uint8_t text_pixel(uint8_t hour, uint8_t minute, int32_t x, int32_t y) {
    const int32_t ones_x   = digit_advance(hour / 10, DIGIT_GAP);
    const int32_t colon_x  = ones_x + digit_advance(hour % 10, COLON_GAP);
    const int32_t tens_m_x = colon_x + COLON_GAP * SUB;
    const int32_t ones_m_x = tens_m_x + digit_advance(minute / 10, DIGIT_GAP);
    const uint8_t hours    = max_u8(digit_pixel(hour / 10, x, y), digit_pixel(hour % 10, x - ones_x, y));
    const uint8_t minutes  = max_u8(digit_pixel(minute / 10, x - tens_m_x, y), digit_pixel(minute % 10, x - ones_m_x, y));
    return max_u8(max_u8(hours, minutes), colon_pixel(x - colon_x, y));
}

uint8_t raster_clock_pixel(uint32_t ms, uint8_t x, uint8_t y) {
    const int32_t moved = (int32_t)((ms % RASTER_PASS_MS) * TRAVEL * SUB / RASTER_PASS_MS);
    const int32_t left  = START_X * SUB - moved;
    return text_pixel((ms / HOUR_MS) % 24, (ms / MINUTE_MS) % 60, x * SUB - left, y);
}

uint8_t raster_difference(uint8_t value, uint8_t mask) {
    return value > mask ? value - mask : mask - value;
}

uint8_t raster_gamma(uint8_t value) {
    return gamma_1_8[value];
}
