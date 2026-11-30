#pragma once

// Push-to-talk (knob press, F19) is held while you type.
// NKRO makes sure the held key never uses up the 6-key limit.
// This applies when the EEPROM is reset. Fn+N also toggles NKRO.
#define NKRO_DEFAULT_ON true

// Hue clock splash lighting (rgb_matrix_user.inc)
#define RGB_MATRIX_KEYPRESSES        // track key hits for the splash effect
#define LED_HITS_TO_REMEMBER 32      // enough for fast typing inside one fade
#define HUE_CLOCK_SPLASH_FADE_MS 1000
#define HUE_CLOCK_SPLASH_HOLD_MS 250     // newest splash holds this long
#define HUE_CLOCK_SPLASH_STEP_MS 1000
#define HUE_CLOCK_SPLASH_STEPS 60
#define HUE_CLOCK_SPLASH_SAT_START 255  // saturation at the flash
#define HUE_CLOCK_SPLASH_SAT_END 64     // pastel saturation at the end of the fade
#define HUE_CLOCK_SPLASH_BG_HUE_OFFSET 85 // background hue: 1/3 of the wheel from the clock hue
#define HUE_CLOCK_SPLASH_BG_SAT 96         // background pastel saturation
#define HUE_CLOCK_SPLASH_BG_PERCENT 5      // background brightness, percent

// Clock on the F keys, number keys and right column (needs the host program)
#define HUE_CLOCK_SPLASH_CLOCK_SAT 160      // saturation of the clock keys
#define HUE_CLOCK_SPLASH_CLOCK_PERCENT 40   // brightness of the clock keys, percent
#define HUE_CLOCK_SPLASH_PULSE_MS 4000      // seconds pulse: 100% to 0% over this time, restarts each second
