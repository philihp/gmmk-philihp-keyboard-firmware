# CLAUDE.md

Context for Claude when it works on this repository. Read README.md for the user-facing description.

## The hardware

- Glorious **GMMK Pro**, 75%, **ANSI**, **Rev 1** (STM32F303). Confirmed: in bootloader mode, QMK Toolbox showed `STM32 DFU device connected: STMicroelectronics STM32 BOOTLOADER (0483:DF11:2200)`.
- USB VID `0x320F`, PID `0x5044` (Rev 1 and Rev 2 use the same IDs).
- 82 keys plus a pressable rotary encoder. 5-pin hotswap sockets, south-facing. 98 RGB LEDs (driver AW20216S): 82 under the keys and 16 side LEDs (LED_FLAG_UNDERGLOW, x = 0 or 224).
- The owner flashes from an Apple silicon Mac with QMK Toolbox. The first flash with QMK Toolbox worked.
- Rev 2 (WB32F3G71) uses the same keymap and the same LED layout. We build it too, but the owner does not have one.

## Build

- Upstream QMK (qmk/qmk_firmware, master, built from commit 261e936, 2026-11-26) with arm-none-eabi-gcc 13.2.1.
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
- `rules.mk`: `ENCODER_MAP_ENABLE`, `RGB_MATRIX_CUSTOM_USER`, `RAW_ENABLE`, `SRC += clock.c`.
- `clock.c` / `clock.h`: wall clock. It stores the ms of day and the timer value at the last sync, and computes the current time from the timer. Validates the report fields.
- `rgb_matrix_user.inc`: the `HUE_CLOCK_SPLASH` effect.

## How the effect works

- It keeps no state of its own. It uses the QMK key hit tracker (`g_last_hit_tracker`): oldest hit first, `tick` = ms since the hit.
- For each LED, it takes the most recent hit within the neighbor ellipse (dx²·169 + dy²·256 ≤ REACH·256·169; the key pitch is about 16 × 13 LED units). REACH 2 gives the key and the ring of keys that touch it (about 6 neighbors with the row stagger).
- Hold then fade: fade elapsed = max(tick − HOLD_MS, tick of the next hit). So a hit starts to fade at min(hit + HOLD, next hit). A newer hit never fades longer than an older one, so the most recent hit is also the brightest.
- Fade curve: (1 − t)³ for brightness. Saturation = SAT_END + (SAT_START − SAT_END) × the same curve.
- Hue = ((ms / STEP_MS) % STEPS) × 256 / STEPS. The time source is the wall clock (ms of day) when the clock is set, else `g_rgb_timer`. A day is a whole number of minutes, so :00 is red. Hit time = now − tick, with wrap at midnight.
- Layers, combined with a per-channel MAX (`hcs_over`): splash over clock keys over background. The MAX means that a splash fades into the background and never dips to dark.
- Colors: splash hue H; background H + 85; hour key and seconds key H + 170 (= background + ⅓); minute tens pair and ones digit H (= background − ⅓).
- Seconds pulse: brightness = clock brightness × (PULSE_MS − ms % 1000) / PULSE_MS, a linear ramp that restarts each second (100% to 75%).
- The PWM is linear (no CIE curve), so 5% background looks brighter than 5%.

## LED numbers (ANSI, Rev 1 and Rev 2)

- F1–F12: 6, 12, 18, 23, 28, 34, 39, 44, 50, 56, 61, 66
- Number keys 0–9: 57, 7, 13, 19, 24, 29, 35, 40, 45, 51
- Right column, top to bottom: Del 72, PgUp 75, PgDn 86, End 82
- The encoder press has no LED.

## Host program (host/)

- [desk-agent](https://github.com/philihp/desk-agent) replaces this program. It sends the same report, and it also drives the S14Clock. Make new host features in desk-agent. Its installer removes the `com.philihp.gmmk-pro-clock` LaunchAgent.
- Node.js 20+, ESM, `node-hid`. Tests use the built-in `node:test` (`npm test`).
- `time-packet.mjs` has pure functions (packet building, device match). `clock-sync.mjs` sends the time to every matching Raw HID interface every 15 s. Each sync opens, writes and closes the device, so unplug, sleep and time zone changes need no special handling.
- node-hid needs a leading report ID byte 0 before the 32-byte report.
- `install-launch-agent.sh` installs the LaunchAgent `com.philihp.gmmk-pro-clock` (RunAtLoad, KeepAlive).
- Protocol: see README.md.

## Decisions and their reasons

- Knob output: the owner chose spare keycodes (F17–F19), not Raw HID, for the knob. F20–F24 do not work on macOS.
- Push-to-talk on the knob press: F19 as a normal held key, plus NKRO on by default. A joystick button was considered, but common voice apps do not accept a joystick button as push-to-talk.
- The clock needs the host, because the keyboard has no real-time clock. We use Raw HID because it is private and the program needs no keyboard focus.
- Choices that the owner did not specify (ask before you change them): the number keys show the ones digit of the minute; the seconds keys use the hour color; clock keys at 40% brightness and saturation 160; background saturation 96; "fade through pastels" means fade from full color to pastel, not a pastel flash.

## History of requests (in order)

1. Firmware with the knob captured for another program. Push-to-talk on the knob press, held while typing.
2. Splash on key press: the key and its neighbors flash and fade (ease-out). The hue advances one step per second, a full turn every 60 s.
3. Hold the last splash; older splashes fade at full speed. Then: hold 250 ms, and fade through pastels.
4. Background: 5% pastel, 1/3 of the wheel from the splash hue.
5. Clock on the F keys, the number keys and the right column (as in README.md).

## Open items

- Switches: the owner wants new **tactile** switches. He needs 82, so a 90-pack. Candidates: Gateron Type R (strong, poppy bump), Gazzew Boba U4T 62g (large, rounded bump, quieter), Akko V3 Creamy Purple Pro (light 55 gf bump, budget). Not yet chosen: sharp bump or soft bump.
- The clock and the latest lighting changes compiled and passed unit tests, but nobody has confirmed them on the board yet.

## Owner preferences for this project

- Write code in a functional, deterministic style. Prefer small pure functions. In JavaScript, use map, filter and reduce instead of for and while loops, import Ramda functions by name (`import { foo } from 'ramda'`), and use the built-in Node test runner.
- Write docs in ASD-STE100 Simplified Technical English.
- Build for the long term by default. If you take a short-term approach, say so first.
- Check in at least every 10 minutes during a long task.
