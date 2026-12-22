// Number raster: large digits drawn across the keys.
//
// Each LED is one pixel. A pixel value goes from 0 (black) to 255 (white),
// so it is a float from 0.0 to 1.0 in steps of 1/255. The values are
// perceptual: raster_gamma() changes a value to the LED duty.
//
// All functions here are pure and do not use QMK. test/ runs them on the host.
#pragma once

#include <stdint.h>

// The clock shows the hour, then the minute, then nothing. The cycle must
// divide 60 seconds, so that a new minute starts with a new cycle.
#define RASTER_SHOW_MS 2000  // how long each number shows
#define RASTER_CYCLE_MS 5000 // hour, minute, pause
#define RASTER_FADE_MS 150   // fade in and fade out of each number

// Value of the pixel at LED position (x, y) at wall time `ms` of the day.
uint8_t raster_clock_pixel(uint32_t ms, uint8_t x, uint8_t y);

// Difference mask: |value - mask|. A full mask turns white into black and
// black into white. An empty mask changes nothing.
uint8_t raster_difference(uint8_t value, uint8_t mask);

// LED duty for a pixel value: 255 * (value / 255) ^ 1.8.
uint8_t raster_gamma(uint8_t value);
