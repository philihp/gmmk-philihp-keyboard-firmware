// Hue clock splash
//
// Each LED is one pixel of a picture in one color. The color is the current
// hue of the rainbow cycle: it moves one step each second, and it goes around
// the full color wheel in 60 seconds.
//
// The picture (when the host program has sent the time, see clock.h):
//   - The hour and then the minute, as large digits across the number row,
//     the letter rows and the space bar row (raster.h).
//   - Del, PgUp, PgDn, End: the quarter of the minute. The key pulses each
//     second, from its full value down on a PULSE_MS ramp.
//   - All other pixels are black.
//
// When you press a key, that key and the keys around it get a difference
// mask: a white pixel becomes black and fades back to white, and a black
// pixel becomes white and fades back to black.
//
// The newest mask holds for HOLD_MS. When you strike a new key, the older
// mask starts its normal fade at that moment. So the fade of each hit starts
// at min(hit time + HOLD_MS, time of the next hit).
//
// The effect uses the QMK key hit tracker (RGB_MATRIX_KEYPRESSES), so it
// keeps no state of its own.

RGB_MATRIX_EFFECT(HUE_CLOCK_SPLASH)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

#    include "clock.h"
#    include "raster.h"

#    ifndef HUE_CLOCK_SPLASH_FADE_MS
#        define HUE_CLOCK_SPLASH_FADE_MS 1000
#    endif
#    ifndef HUE_CLOCK_SPLASH_HOLD_MS
#        define HUE_CLOCK_SPLASH_HOLD_MS 250
#    endif
#    ifndef HUE_CLOCK_SPLASH_STEP_MS
#        define HUE_CLOCK_SPLASH_STEP_MS 1000
#    endif
#    ifndef HUE_CLOCK_SPLASH_STEPS
#        define HUE_CLOCK_SPLASH_STEPS 60
#    endif
#    ifndef HUE_CLOCK_SPLASH_SECONDS_PERCENT
#        define HUE_CLOCK_SPLASH_SECONDS_PERCENT 60
#    endif
#    ifndef HUE_CLOCK_SPLASH_PULSE_MS
#        define HUE_CLOCK_SPLASH_PULSE_MS 4000
#    endif
// Neighbor test: an ellipse that matches the key pitch of the board
// (about 16 units across and 13 units down). A value of 2 includes the
// key and the ring of keys that touch it.
#    ifndef HUE_CLOCK_SPLASH_REACH
#        define HUE_CLOCK_SPLASH_REACH 2
#    endif

// Hue (0-255) for a time in milliseconds: one step per STEP_MS.
static uint8_t hcs_hue_at(uint32_t ms) {
    return (uint8_t)(((ms / HUE_CLOCK_SPLASH_STEP_MS) % HUE_CLOCK_SPLASH_STEPS) * 256 / HUE_CLOCK_SPLASH_STEPS);
}

// Ease-out fade of the mask: (1 - t)^2, so it falls fast and then settles.
// The mask is a perceptual value. The gamma comes after it.
static uint8_t hcs_fade(uint16_t elapsed) {
    if (elapsed >= HUE_CLOCK_SPLASH_FADE_MS) return 0;
    const uint32_t r = 255 - (uint32_t)elapsed * 255 / HUE_CLOCK_SPLASH_FADE_MS;
    return (uint8_t)(r * r / 255);
}

static bool hcs_is_near(led_point_t a, uint8_t bx, uint8_t by) {
    const int32_t dx = (int32_t)a.x - bx;
    const int32_t dy = (int32_t)a.y - by;
    return dx * dx * 169 + dy * dy * 256 <= (int32_t)HUE_CLOCK_SPLASH_REACH * 256 * 169;
}

// The tracker keeps hits oldest first, so hit j+1 is the next hit after hit j.
// Fade time = now - min(hit + HOLD, next hit) = max(tick - HOLD, next tick).
static uint16_t hcs_fade_elapsed(uint8_t j) {
    const uint16_t tick      = g_last_hit_tracker.tick[j];
    const uint16_t next_tick = (j + 1 < g_last_hit_tracker.count) ? g_last_hit_tracker.tick[j + 1] : 0;
    const uint16_t held      = (tick > HUE_CLOCK_SPLASH_HOLD_MS) ? tick - HUE_CLOCK_SPLASH_HOLD_MS : 0;
    return MAX(held, next_tick);
}

// Mask of one LED: the strongest mask of the hits near it. That is always the
// most recent hit, because a newer hit never fades for longer than an older one.
static uint8_t hcs_mask(led_point_t p) {
    uint8_t mask = 0;
    for (uint8_t j = 0; j < g_last_hit_tracker.count; j++) {
        if (hcs_is_near(p, g_last_hit_tracker.x[j], g_last_hit_tracker.y[j])) {
            mask = MAX(mask, hcs_fade(hcs_fade_elapsed(j)));
        }
    }
    return mask;
}

// LED numbers on the GMMK Pro ANSI (rev1 and rev2 use the same layout).
static const uint8_t hcs_second_keys[4] = {72, 75, 86, 82}; // Del, PgUp, PgDn, End

// Current time in ms: the wall clock when it is set, else time since power on.
// Both are whole minutes apart from each other's :00, so hues stay aligned.
static uint32_t hcs_now_ms(void) {
    return clock_is_set() ? clock_ms_of_day(g_rgb_timer) : g_rgb_timer;
}

// Value of the seconds key: a linear ramp that starts again each second.
static uint8_t hcs_seconds_pixel(uint8_t led, uint32_t ms) {
    const uint8_t quarter = (ms / 15000UL) % 4;
    const uint8_t on      = 255 * HUE_CLOCK_SPLASH_SECONDS_PERCENT / 100;
    if (led != hcs_second_keys[quarter]) return 0;
    return (uint8_t)((uint32_t)on * (HUE_CLOCK_SPLASH_PULSE_MS - ms % 1000) / HUE_CLOCK_SPLASH_PULSE_MS);
}

// Value of one pixel of the picture, before the mask.
static uint8_t hcs_picture(uint8_t led, uint32_t ms) {
    const led_point_t p = g_led_config.point[led];
    return MAX(raster_clock_pixel(ms, p.x, p.y), hcs_seconds_pixel(led, ms));
}

static bool HUE_CLOCK_SPLASH(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    const uint8_t  max_val   = rgb_matrix_get_val();
    const uint32_t now       = hcs_now_ms();
    const bool     has_clock = clock_is_set();
    const uint8_t  hue       = hcs_hue_at(now);
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        const uint8_t picture = has_clock ? hcs_picture(i, now) : 0;
        const uint8_t value   = raster_difference(picture, hcs_mask(g_led_config.point[i]));
        const hsv_t   hsv     = {hue, 255, scale8(max_val, raster_gamma(value))};
        const rgb_t   c       = rgb_matrix_hsv_to_rgb(hsv);
        rgb_matrix_set_color(i, c.r, c.g, c.b);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
