# GMMK Pro firmware (philihp keymap)

Custom [QMK](https://qmk.fm) firmware for the Glorious GMMK Pro (75%, ANSI). The firmware adds:

- A knob that sends spare keys, so another program can use it.
- Push-to-talk on the knob press.
- A custom lighting effect: the keys are the pixels of a clock with large digits, and each key press inverts the pixels around the key.

The clock needs a program on the Mac that sends the local time to the keyboard. That program is [desk-agent](https://github.com/philihp/desk-agent), in its own repository. It also shows Claude quota gauges and calendar countdowns on an S14Clock.

## Contents

| Path | What it is |
|---|---|
| `keymap/` | The QMK keymap source. QMK compiles it as `keyboards/gmmk/pro/<rev>/ansi/keymaps/philihp`. |
| `firmware/` | Built `.bin` files for Rev 1 and Rev 2. |
| `test/` | Host tests of the lighting effect. |
| `build.sh` | Builds the firmware for both revisions. |

## Keys

| Action | Result |
|---|---|
| Turn the knob | F17 (left), F18 (right) |
| Press and hold the knob | F19. Set it as push-to-talk in your voice app. |
| Fn + turn the knob | Volume down, volume up |
| Fn + press the knob | Mute |
| Fn + \ | Bootloader mode (to flash new firmware) |
| Fn + N | NKRO on or off (NKRO is on by default) |

F19 is a normal key, not a modifier. It stays held while you type letters and numbers, and it does not change them. NKRO prevents the held key from using up the 6-key limit.

We use F17 to F19 because macOS ignores F20 to F24.

## Lighting

The keyboard starts in the **hue clock splash** effect at full brightness on each power-on. Fn+W and Fn+S change the brightness until the next restart.

- **Pixels.** Each LED is one pixel. A pixel has a value from 0.0 (black) to 1.0 (white). The firmware applies a gamma of 1.8 to the value and shows it in the current color.
- **Color.** All pixels have the same hue at full saturation. The hue moves one step each second and goes around the color wheel in 60 seconds. When the clock is set, second :00 of each minute is red.
- **Key press.** When you press a key, that key and the keys that touch it get a difference mask (new value = |value − mask|). A white pixel becomes black and fades back to white. A black pixel becomes white and fades back to black.
- **Fade.** The newest mask holds for 250 ms. Then it fades over 1 second on an ease-out curve (mask = (1 − t)²). When you press a new key, the older mask starts its fade at once.

### Clock

The clock shows only when desk-agent runs. Without it, all pixels are black, but a key press still shows.

The digits use the number row, the three letter rows and the space bar row. These rows have space for two large digits, so the clock shows the hour and the minute one after the other. The cycle is 5 seconds:

| Time in the cycle | Shows | Example at 2:47 PM |
|---|---|---|
| 0–2 s | The hour on a 12-hour clock, with no leading zero | 2 |
| 2–4 s | The minute, always two digits | 47 |
| 4–5 s | Nothing. After this pause, the next number is the hour. | |

Each number fades in and out in 150 ms. A pixel at the edge of a digit has a value between black and white, because the keys of each row have an offset from the row above.

Del, PgUp, PgDn and End show the quarter of the minute (0–14, 15–29, 30–44, 45–59). The key pulses each second.

### Settings

You can change these values in `keymap/config.h`. Then build the firmware again.

| Setting | Default | What it does |
|---|---|---|
| `HUE_CLOCK_SPLASH_FADE_MS` | 1000 | Length of the mask fade |
| `HUE_CLOCK_SPLASH_HOLD_MS` | 250 | Hold time of the newest mask |
| `HUE_CLOCK_SPLASH_STEP_MS` | 1000 | Time for each hue step |
| `HUE_CLOCK_SPLASH_STEPS` | 60 | Steps for one full turn of the color wheel |
| `HUE_CLOCK_SPLASH_SECONDS_PERCENT` | 60 | Value of the seconds key, percent (before the gamma) |
| `HUE_CLOCK_SPLASH_PULSE_MS` | 4000 | Length of the seconds pulse ramp |
| `HUE_CLOCK_SPLASH_REACH` | 2 | Size of the mask (2 = the key and the keys that touch it) |

The times of the clock cycle (`RASTER_SHOW_MS`, `RASTER_CYCLE_MS`, `RASTER_FADE_MS`) are in `keymap/raster.h`. The shape and the position of the digits are in `keymap/raster.c`. If you change them, run the tests.

## Flash the firmware

1. Find the revision of your board. Put it in bootloader mode (step 3) and look at QMK Toolbox:
   - "STM32 DFU" means Rev 1. This board is Rev 1.
   - "WB32 DFU" means Rev 2.
2. Open [QMK Toolbox](https://github.com/qmk/qmk_toolbox/releases). Click **Open** and select the `.bin` file for your revision from `firmware/`. You can ignore the MCU box (it is only for ATmega boards).
3. Put the keyboard in bootloader mode:
   - With this firmware: press **Fn + \\** (Fn is to the right of the space bar; \\ is above Enter).
   - Or: unplug the keyboard, hold **Esc**, and plug it in. This also clears the saved settings.
   - With the stock Glorious firmware: hold **Space + B** while you plug it in.
4. Click **Flash**. Do not unplug the keyboard until the log says the flash is complete.

On Apple silicon Macs, the flashers inside QMK Toolbox are built for Intel. If the flash fails, use the command line (Rev 1):

```sh
brew install dfu-util
dfu-util -a 0 -d 0483:df11 -s 0x08000000:leave -D firmware/gmmk_pro_rev1_ansi_philihp.bin
```

To go back to the stock firmware, flash the Glorious firmware `.bin` from the Glorious support site. QMK firmware does not work with Glorious Core.

## Run the clock program

desk-agent sends the time to the keyboard every 15 seconds. It also controls the S14Clock. For the installation, see the [desk-agent README](https://github.com/philihp/desk-agent#readme).

Before desk-agent, this repository had the program in `host/`, with the LaunchAgent `com.philihp.gmmk-pro-clock`. The installer of desk-agent removes that LaunchAgent.

## Build the firmware

1. Install QMK: `brew install qmk/qmk/qmk`, then `qmk setup`.
2. Run `./build.sh`. It links `keymap/` into your QMK tree (`$QMK_HOME`, default `~/qmk_firmware`) for Rev 1 and Rev 2, builds both, and copies the `.bin` files to `firmware/`.

## Test the lighting

Run `node --test`. It needs Node.js and a C compiler, but not QMK. The tests compile the effect for the host and look at the value of each LED.

## Raw HID protocol

desk-agent sends 32-byte reports on the QMK Raw HID interface (usage page `0xFF60`, usage `0x61`, VID `0x320F`, PID `0x5044`).

| Byte | Value |
|---|---|
| 0 | `0x54` (`'T'`, set time) |
| 1 | Hour, 0–23 |
| 2 | Minute, 0–59 |
| 3 | Second, 0–59 |
| 4–5 | Milliseconds, 0–999, big-endian |
| 6–31 | 0 |

The keyboard replies with 32 bytes: byte 0 is the command, byte 1 is 1 (accepted) or 0 (rejected).
