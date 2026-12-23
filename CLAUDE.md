# CLAUDE.md

Context for Claude when it works on this repository. Read README.md for the user-facing description.

## The hardware

- Glorious **GMMK Pro**, 75%, **ANSI**, **Rev 1** (STM32F303). Confirmed: in bootloader mode, QMK Toolbox showed `STM32 DFU device connected: STMicroelectronics STM32 BOOTLOADER (0483:DF11:2200)`.
- USB VID `0x320F`, PID `0x5044` (Rev 1 and Rev 2 use the same IDs).
- 82 keys plus a pressable rotary encoder. 5-pin hotswap sockets, south-facing. 98 RGB LEDs (driver AW20216S): 82 under the keys and 16 side LEDs (LED_FLAG_UNDERGLOW, x = 0 or 224).
- The owner flashes from an Apple silicon Mac with QMK Toolbox. The first flash with QMK Toolbox worked.
- Rev 2 (WB32F3G71) uses the same keymap and the same LED layout. We build it too, but the owner does not have one.

## Build

- Upstream QMK (qmk/qmk_firmware, master, built from commit 8994cbeb, 2026-12-21) with arm-none-eabi-gcc 13.2.1.
- QMK targets: `gmmk/pro/rev1/ansi` and `gmmk/pro/rev2/ansi`, keymap name `philihp`. `build.sh` symlinks `keymap/` into the QMK tree.
- The Rev 1 build needs `dfu-suffix` (from dfu-util) on the PATH.
- `firmware/` holds the last built `.bin` files. Rebuild them after each change to `keymap/`, and keep both revisions building.

## Files in keymap/

- `keymap.c`: the stock GMMK Pro layout (from the upstream default keymap), with these changes:
  - The encoder position (top right) sends `KC_F19` on layer 0 and `KC_MUTE` on layer 1.
  - `encoder_map`: layer 0 = F17 / F18, layer 1 = volume down / up.
  - `keyboard_post_init_user` selects `RGB_MATRIX_CUSTOM_HUE_CLOCK_SPLASH` at `RGB_MATRIX_MAXIMUM_BRIGHTNESS` with the `_noeeprom` calls (no EEPROM write on each boot).
  - `raw_hid_receive` passes reports to `clock_handle_report` and replies.
- `config.h`: `NKRO_DEFAULT_ON`, `RGB_MATRIX_KEYPRESSES`, `LED_HITS_TO_REMEMBER 32`, and all `HUE_CLOCK_SPLASH_*` settings.
- `rules.mk`: `ENCODER_MAP_ENABLE`, `RGB_MATRIX_CUSTOM_USER`, `RAW_ENABLE`, `SRC += clock.c raster.c`.
- `clock.c` / `clock.h`: wall clock. It stores the ms of day and the timer value at the last sync, and computes the current time from the timer. Validates the report fields.
- `raster.c` / `raster.h`: the number raster, the difference mask and the gamma table. Pure functions, no QMK.
- `rgb_matrix_user.inc`: the `HUE_CLOCK_SPLASH` effect.

`test/` (`node --test`) compiles (with the marquee on and off) the real `rgb_matrix_user.inc`, `raster.c` and `clock.c` for the host with small QMK stubs (`harness.c`). `leds.json` is a copy of the LED positions in the QMK `keyboard.json`. Use `renderMarquee` or `renderPlain` in `harness.mjs` to make previews.

## How the effect works

- It keeps no state of its own. It uses the QMK key hit tracker (`g_last_hit_tracker`): oldest hit first, `tick` = ms since the hit.
- For each LED, it takes the most recent hit within the neighbor ellipse (dx²·169 + dy²·256 ≤ REACH·256·169; the key pitch is about 16 × 13 LED units). REACH 2 gives the key and the ring of keys that touch it (about 6 neighbors with the row stagger).
- Hold then fade: fade elapsed = max(tick − HOLD_MS, tick of the next hit). So a hit starts to fade at min(hit + HOLD, next hit). A newer hit never fades longer than an older one, so the most recent hit is also the brightest.
- Each LED is a pixel with a perceptual value of 0–255. Order: picture (scrolling time) → difference with the mask → gamma 1.8 → brightness of the current hue at saturation 255. There is only one hue on the board at a time.
- Mask fade curve: (1 − t)². The gamma comes after it, so the light of a black pixel falls as (1 − t)^3.6.
- Hue = ((ms / STEP_MS) % STEPS) × 256 / STEPS. The time source is the wall clock (ms of day) when the clock is set, else `g_rgb_timer`. A day is a whole number of minutes, so :00 is red.
- Marquee: the text `hh:mm` moves 625 LED units in `RASTER_PASS_MS`. Its position is a pure function of the time of the day. Seven segments per digit, with horizontal lines at y = 0, 28 and 55. The value of a pixel is a ramp on its distance from the nearest segment, in key pitches, with a long ramp across and a short ramp down. A strike is a difference: |value − mask|.
- The PWM is linear (no CIE curve), so the effect applies the gamma of 1.8 itself.

## LED numbers (ANSI, Rev 1 and Rev 2)

- `test/leds.json` has the position of each LED, in LED number order.
- Right column, top to bottom: Del 72, PgUp 75, PgDn 86, End 82
- The encoder press has no LED.

## Host program (desk-agent, not in this repository)

- The program that sends the time is [desk-agent](https://github.com/philihp/desk-agent) (local checkout `~/work/desk-agent`, LaunchAgent `com.philihp.desk-agent`). It replaced `host/` of this repository on 2026-12-10. It also drives the S14Clock. Read its CLAUDE.md before you change it.
- The keyboard code there is `src/keyboard/` (`time-packet.mjs`, `sync.mjs`). It sends the time to every matching Raw HID interface every 15 s. Each sync opens, writes and closes the device.
- This repository owns the Raw HID protocol (README.md). If you change `clock.c`, change desk-agent too.

## Decisions and their reasons

- Knob output: the owner chose spare keycodes (F17–F19), not Raw HID, for the knob. F20–F24 do not work on macOS.
- Push-to-talk on the knob press: F19 as a normal held key, plus NKRO on by default. A joystick button was considered, but common voice apps do not accept a joystick button as push-to-talk.
- The clock needs a program on the Mac, because the keyboard has no real-time clock. We use Raw HID because it is private and the program needs no keyboard focus.
- The marquee is off (`HUE_CLOCK_SPLASH_MARQUEE 0`, owner's request, 2026-12-22, after three versions of the numbers on the board). Only the keys around a key press light up, in the current hue. The code and its tests stay, so that the setting can turn it on again. Do not turn it on without a request.
- Marquee (owner's request, 2026-12-22): the first version showed two still digits, hour then minute, on the five lower rows. The owner tried it on the board and could not read it. Do not go back to still digits. Movement gives more samples of each digit, because each part of it crosses many keys.
- Speed: 625 units in 15 s (41.7 units per second). The owner tried 500 units in 6 s and asked for half of that speed, and for a 24-hour clock. `00:00` is too wide for a pass of 12 s at this speed, and the pass must divide 60 s.
- Space between digits: 44 units. It was 29, and the owner asked for one key width (14.5) more. The two digits at the colon are also one key width farther apart.
- The digits use the F row too, because the space bar row has too few LEDs for a line. The bottom line covers the ZXCV row and the space bar row.
- The horizontal ramp is long so that a moving vertical line does not blink between two keys. A test protects this.
- Black is off, and nothing on the board stays still: the pastel background, the F-key clock, the number-key clock and the seconds key are gone, because still lights hide the moving digits.
- Choices that the owner did not specify (ask before you change them): the leading zero of the hour; the pause of about 1 s between passes; the mask keeps the 250 ms hold and the 1 s fade; full saturation; the side LEDs are pixels too.

## History of requests (in order)

1. Firmware with the knob captured for another program. Push-to-talk on the knob press, held while typing.
2. Splash on key press: the key and its neighbors flash and fade (ease-out). The hue advances one step per second, a full turn every 60 s.
3. Hold the last splash; older splashes fade at full speed. Then: hold 250 ms, and fade through pastels.
4. Background: 5% pastel, 1/3 of the wheel from the splash hue.
5. Clock on the F keys, the number keys and the right column (as in README.md).
6. Move the host program to desk-agent, together with the S14Clock updates.
7. Large numbers across the keys, with each LED as a pixel (gamma 1.8, in the current rainbow color). A key strike applies a difference mask. This replaced the splash colors, the background and the clock keys of 2 to 5.
8. Scroll the numbers past, as on a marquee display. This replaced the still digits of 7 and the seconds key.
9. Half the scroll speed, a 24-hour clock, and one more key width of space between the digits.
10. Turn the marquee off. Only light the LEDs around a typed key.

## Open items

- Switches: the owner wants new **tactile** switches. He needs 82, so a 90-pack. Candidates: Gateron Type R (strong, poppy bump), Gazzew Boba U4T 62g (large, rounded bump, quieter), Akko V3 Creamy Purple Pro (light 55 gf bump, budget). Not yet chosen: sharp bump or soft bump.

## Owner preferences for this project

- Write code in a functional, deterministic style. Prefer small pure functions. In JavaScript, use map, filter and reduce instead of for and while loops, import Ramda functions by name (`import { foo } from 'ramda'`), and use the built-in Node test runner.
- Write docs in ASD-STE100 Simplified Technical English.
- Build for the long term by default. If you take a short-term approach, say so first.
- Check in at least every 10 minutes during a long task.
