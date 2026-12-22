#pragma once

// Push-to-talk (knob press, F19) is held while you type.
// NKRO makes sure the held key never uses up the 6-key limit.
// This applies when the EEPROM is reset. Fn+N also toggles NKRO.
#define NKRO_DEFAULT_ON true

// Hue clock splash lighting (rgb_matrix_user.inc)
#define RGB_MATRIX_KEYPRESSES        // track key hits for the splash effect
#define LED_HITS_TO_REMEMBER 32      // enough for fast typing inside one fade
#define HUE_CLOCK_SPLASH_FADE_MS 1000
#define HUE_CLOCK_SPLASH_HOLD_MS 250     // newest mask holds this long
#define HUE_CLOCK_SPLASH_STEP_MS 1000
#define HUE_CLOCK_SPLASH_STEPS 60

// Seconds key: Del, PgUp, PgDn or End (needs the host program)
#define HUE_CLOCK_SPLASH_SECONDS_PERCENT 60 // value of the seconds key, percent (before the gamma)
#define HUE_CLOCK_SPLASH_PULSE_MS 4000      // seconds pulse: 100% to 0% over this time, restarts each second

// The settings of the number raster are in raster.h and raster.c.
