// Hue clock splash
//
// When you press a key, that key and the keys around it flash at full
// saturation and fade out with an ease-out curve. The color comes from the
// time of the key press: the hue moves one step each second, and it goes
// around the full color wheel in 60 seconds. All presses in the same second
// get the same color.
//
// The newest splash holds at full brightness for HOLD_MS. When you strike a
// new key, the older splash starts its normal fade at that moment. So the
// fade of each hit starts at min(hit time + HOLD_MS, time of the next hit).
//
// The effect uses the QMK key hit tracker (RGB_MATRIX_KEYPRESSES), so it
// keeps no state of its own. The time of a hit is (now - tick).
//
// Clock (when the host program has sent the time, see clock.h):
//   - The color clock follows the wall clock, so second :00 is always red.
//   - F1-F12: the hour on a 12-hour clock (F1 = 1, F12 = 12), in the hue
//     1/3 of the wheel past the background hue.
//   - F-key pairs (F1+F2 = 0, F3+F4 = 1, ... F11+F12 = 5): the tens digit of
//     the minute, in the hue 1/3 of the wheel before the background hue.
//   - Number keys 0-9: the ones digit of the minute, in the same hue.
//   - Del, PgUp, PgDn, End: the quarter of the minute. The key pulses each
//     second, from 100% down on a PULSE_MS ramp, in the hour hue.

RGB_MATRIX_EFFECT(HUE_CLOCK_SPLASH)

#ifdef RGB_MATRIX_CUSTOM_EFFECT_IMPLS

#    include "clock.h"

#    ifndef HUE_CLOCK_SPLASH_FADE_MS
#        define HUE_CLOCK_SPLASH_FADE_MS 1000
#    endif
#    ifndef HUE_CLOCK_SPLASH_HOLD_MS
#        define HUE_CLOCK_SPLASH_HOLD_MS 250
#    endif
// Saturation at the flash and at the end of the fade. The saturation moves
// on the same ease-out curve as the brightness, so the color goes from the
// full hue to pastel shades while it fades.
#    ifndef HUE_CLOCK_SPLASH_SAT_START
#        define HUE_CLOCK_SPLASH_SAT_START 255
#    endif
#    ifndef HUE_CLOCK_SPLASH_SAT_END
#        define HUE_CLOCK_SPLASH_SAT_END 64
#    endif
// Background: a dim pastel at a hue 1/3 of the way around the color wheel
// from the current clock hue. It moves one step each second with the clock.
// A splash shows over the background and fades back into it.
#    ifndef HUE_CLOCK_SPLASH_BG_HUE_OFFSET
#        define HUE_CLOCK_SPLASH_BG_HUE_OFFSET 85 // 256 / 3
#    endif
#    ifndef HUE_CLOCK_SPLASH_BG_SAT
#        define HUE_CLOCK_SPLASH_BG_SAT 96
#    endif
#    ifndef HUE_CLOCK_SPLASH_BG_PERCENT
#        define HUE_CLOCK_SPLASH_BG_PERCENT 5
#    endif
#    ifndef HUE_CLOCK_SPLASH_STEP_MS
#        define HUE_CLOCK_SPLASH_STEP_MS 1000
#    endif
#    ifndef HUE_CLOCK_SPLASH_STEPS
#        define HUE_CLOCK_SPLASH_STEPS 60
#    endif
#    ifndef HUE_CLOCK_SPLASH_CLOCK_SAT
#        define HUE_CLOCK_SPLASH_CLOCK_SAT 160
#    endif
#    ifndef HUE_CLOCK_SPLASH_CLOCK_PERCENT
#        define HUE_CLOCK_SPLASH_CLOCK_PERCENT 40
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

// Ease-out fade: brightness = (1 - t)^3, so it falls fast and then settles.
static uint8_t hcs_fade(uint16_t elapsed) {
    if (elapsed >= HUE_CLOCK_SPLASH_FADE_MS) return 0;
    const uint32_t r = 255 - (uint32_t)elapsed * 255 / HUE_CLOCK_SPLASH_FADE_MS;
    return (uint8_t)(r * r * r / (255 * 255));
}

static bool hcs_is_near(led_point_t a, uint8_t bx, uint8_t by) {
    const int32_t dx = (int32_t)a.x - bx;
    const int32_t dy = (int32_t)a.y - by;
    return dx * dx * 169 + dy * dy * 256 <= (int32_t)HUE_CLOCK_SPLASH_REACH * 256 * 169;
}

// A splash near one LED: when the key was hit, and how far its fade has gone.
typedef struct {
    uint16_t tick; // ms since the key was hit (UINT16_MAX if no hit)
    uint16_t fade; // ms since the fade started
} hcs_splash_t;

// The tracker keeps hits oldest first, so hit j+1 is the next hit after hit j.
// Fade time = now - min(hit + HOLD, next hit) = max(tick - HOLD, next tick).
static uint16_t hcs_fade_elapsed(uint8_t j) {
    const uint16_t tick      = g_last_hit_tracker.tick[j];
    const uint16_t next_tick = (j + 1 < g_last_hit_tracker.count) ? g_last_hit_tracker.tick[j + 1] : 0;
    const uint16_t held      = (tick > HUE_CLOCK_SPLASH_HOLD_MS) ? tick - HUE_CLOCK_SPLASH_HOLD_MS : 0;
    return MAX(held, next_tick);
}

// The most recent hit near this LED. It is always the brightest one, because
// a newer hit never fades for longer than an older hit.
static hcs_splash_t hcs_latest_splash(led_point_t p) {
    hcs_splash_t latest = {UINT16_MAX, UINT16_MAX};
    for (uint8_t j = 0; j < g_last_hit_tracker.count; j++) {
        const uint16_t tick = g_last_hit_tracker.tick[j];
        if (tick <= latest.tick && hcs_is_near(p, g_last_hit_tracker.x[j], g_last_hit_tracker.y[j])) {
            latest = (hcs_splash_t){tick, hcs_fade_elapsed(j)};
        }
    }
    return latest;
}

// LED numbers on the GMMK Pro ANSI (rev1 and rev2 use the same layout).
static const uint8_t hcs_f_keys[12]     = {6, 12, 18, 23, 28, 34, 39, 44, 50, 56, 61, 66}; // F1-F12
static const uint8_t hcs_digit_keys[10] = {57, 7, 13, 19, 24, 29, 35, 40, 45, 51};       // 0-9
static const uint8_t hcs_second_keys[4] = {72, 75, 86, 82};                              // Del, PgUp, PgDn, End

// Current time in ms: the wall clock when it is set, else time since power on.
// Both are whole minutes apart from each other's :00, so hues stay aligned.
static uint32_t hcs_now_ms(void) {
    return clock_is_set() ? clock_ms_of_day(g_rgb_timer) : g_rgb_timer;
}

// The time `tick` ms before `now`, with wrap at midnight for the wall clock.
static uint32_t hcs_ms_before(uint32_t now, uint16_t tick) {
    return clock_is_set() ? (now + CLOCK_MS_PER_DAY - tick) % CLOCK_MS_PER_DAY : now - tick;
}

static uint8_t hcs_percent(uint8_t val, uint8_t percent) {
    return (uint8_t)((uint16_t)val * percent / 100);
}

static rgb_t hcs_over(rgb_t top, rgb_t bottom);

static rgb_t hcs_splash_color(hcs_splash_t splash, uint32_t now, uint8_t max_val) {
    if (splash.fade >= HUE_CLOCK_SPLASH_FADE_MS) return (rgb_t){0, 0, 0};
    const uint8_t f   = hcs_fade(splash.fade);
    const uint8_t sat = HUE_CLOCK_SPLASH_SAT_END + scale8(HUE_CLOCK_SPLASH_SAT_START - HUE_CLOCK_SPLASH_SAT_END, f);
    const hsv_t   hsv = {hcs_hue_at(hcs_ms_before(now, splash.tick)), sat, scale8(max_val, f)};
    return rgb_matrix_hsv_to_rgb(hsv);
}

static rgb_t hcs_background_color(uint8_t bg_hue, uint8_t max_val) {
    const hsv_t hsv = {bg_hue, HUE_CLOCK_SPLASH_BG_SAT, hcs_percent(max_val, HUE_CLOCK_SPLASH_BG_PERCENT)};
    return rgb_matrix_hsv_to_rgb(hsv);
}

static rgb_t hcs_lit_if(bool on, uint8_t hue, uint8_t val) {
    const hsv_t hsv = {hue, HUE_CLOCK_SPLASH_CLOCK_SAT, val};
    return on ? rgb_matrix_hsv_to_rgb(hsv) : (rgb_t){0, 0, 0};
}

// F key (0 = F1) for the hour on a 12-hour clock: F1 = 1 o'clock, F12 = 12.
static uint8_t hcs_hour_f_key(uint32_t ms) {
    const uint8_t hour12 = (ms / 3600000UL) % 12;
    return hour12 == 0 ? 11 : hour12 - 1;
}

// Clock color of one LED at wall time `ms`. Black if the LED shows no clock.
static rgb_t hcs_clock_color(uint8_t led, uint32_t ms, uint8_t bg_hue, uint8_t max_val) {
    const uint8_t hour_hue   = bg_hue + HUE_CLOCK_SPLASH_BG_HUE_OFFSET;
    const uint8_t minute_hue = bg_hue - HUE_CLOCK_SPLASH_BG_HUE_OFFSET;
    const uint8_t on         = hcs_percent(max_val, HUE_CLOCK_SPLASH_CLOCK_PERCENT);
    const uint8_t minute     = (ms / 60000UL) % 60;
    const uint8_t second     = (ms / 1000UL) % 60;
    const uint8_t tens_key   = (minute / 10) * 2;
    const uint8_t pulse      = (uint8_t)((uint32_t)on * (HUE_CLOCK_SPLASH_PULSE_MS - ms % 1000) / HUE_CLOCK_SPLASH_PULSE_MS);

    const rgb_t hour    = hcs_lit_if(led == hcs_f_keys[hcs_hour_f_key(ms)], hour_hue, on);
    const rgb_t tens    = hcs_lit_if(led == hcs_f_keys[tens_key] || led == hcs_f_keys[tens_key + 1], minute_hue, on);
    const rgb_t ones    = hcs_lit_if(led == hcs_digit_keys[minute % 10], minute_hue, on);
    const rgb_t seconds = hcs_lit_if(led == hcs_second_keys[second / 15], hour_hue, pulse);
    return hcs_over(hcs_over(hour, tens), hcs_over(ones, seconds));
}

// Show the brighter of the two on each channel, so a splash fades smoothly
// down into the background and never dips to dark.
static rgb_t hcs_over(rgb_t top, rgb_t bottom) {
    return (rgb_t){MAX(top.r, bottom.r), MAX(top.g, bottom.g), MAX(top.b, bottom.b)};
}

static bool HUE_CLOCK_SPLASH(effect_params_t *params) {
    RGB_MATRIX_USE_LIMITS(led_min, led_max);
    const uint8_t  max_val   = rgb_matrix_get_val();
    const uint32_t now       = hcs_now_ms();
    const bool     has_clock = clock_is_set();
    const uint8_t  bg_hue    = hcs_hue_at(now) + HUE_CLOCK_SPLASH_BG_HUE_OFFSET;
    const rgb_t    bg        = hcs_background_color(bg_hue, max_val);
    for (uint8_t i = led_min; i < led_max; i++) {
        RGB_MATRIX_TEST_LED_FLAGS();
        const rgb_t base   = has_clock ? hcs_over(hcs_clock_color(i, now, bg_hue, max_val), bg) : bg;
        const rgb_t splash = hcs_splash_color(hcs_latest_splash(g_led_config.point[i]), now, max_val);
        const rgb_t c      = hcs_over(splash, base);
        rgb_matrix_set_color(i, c.r, c.g, c.b);
    }
    return rgb_matrix_check_finished_leds(led_max);
}

#endif // RGB_MATRIX_CUSTOM_EFFECT_IMPLS
