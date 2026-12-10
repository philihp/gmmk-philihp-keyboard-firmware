# GMMK Pro firmware (philihp keymap)

Custom [QMK](https://qmk.fm) firmware for the Glorious GMMK Pro (75%, ANSI). The firmware adds:

- A knob that sends spare keys, so another program can use it.
- Push-to-talk on the knob press.
- A custom lighting effect: a color splash on each key press, a dim pastel background, and a clock on the F keys, the number keys and the right column.

The clock needs a program on the Mac that sends the local time to the keyboard. Use [desk-agent](https://github.com/philihp/desk-agent). It also shows Claude quota gauges and calendar countdowns on an S14Clock. The `host/` folder has a smaller program that only sends the time.

## Contents

| Path | What it is |
|---|---|
| `keymap/` | The QMK keymap source. QMK compiles it as `keyboards/gmmk/pro/<rev>/ansi/keymaps/philihp`. |
| `firmware/` | Built `.bin` files for Rev 1 and Rev 2. |
| `host/` | A small Node.js program that only sends the time to the keyboard. [desk-agent](https://github.com/philihp/desk-agent) replaces it. |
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

- **Splash.** When you press a key, that key and the keys that touch it flash. The newest splash holds for 250 ms. Then it fades over 1 second on an ease-out curve (brightness = (1 − t)³). The saturation fades on the same curve, from full color to pastel. When you press a new key, the older splash starts its fade at once.
- **Splash color.** The color comes from the time of the key press. The hue moves one step each second and goes around the color wheel in 60 seconds. When the clock is set, second :00 of each minute is red.
- **Background.** All keys show a pastel at 5% brightness. Its hue is 1/3 of the color wheel past the splash hue. A splash fades down into the background, not to dark.

### Clock

The clock shows only when the host program runs. Example at 2:47:33 PM:

| Keys | Shows | Example |
|---|---|---|
| F1 to F12 | The hour on a 12-hour clock (F1 = 1, F12 = 12) | F2 |
| F-key pairs (F1+F2 = 0, F3+F4 = 1, …, F11+F12 = 5) | The tens digit of the minute | F9 + F10 |
| Number keys 0 to 9 | The ones digit of the minute | 7 |
| Del, PgUp, PgDn, End | The quarter of the minute (0–14, 15–29, 30–44, 45–59) | PgDn |

The seconds key pulses each second. The pulse starts at 100% and falls on a 4-second ramp, so it drops to 75% before the next second starts it again.

If the splash hue is H, the background is H + ⅓. The hour key and the seconds key use H + ⅔. The minute keys use H.

### Settings

You can change these values in `keymap/config.h`. Then build the firmware again.

| Setting | Default | What it does |
|---|---|---|
| `HUE_CLOCK_SPLASH_FADE_MS` | 1000 | Length of the splash fade |
| `HUE_CLOCK_SPLASH_HOLD_MS` | 250 | Hold time of the newest splash |
| `HUE_CLOCK_SPLASH_STEP_MS` | 1000 | Time for each hue step |
| `HUE_CLOCK_SPLASH_STEPS` | 60 | Steps for one full turn of the color wheel |
| `HUE_CLOCK_SPLASH_SAT_START` | 255 | Saturation at the flash |
| `HUE_CLOCK_SPLASH_SAT_END` | 64 | Saturation at the end of the fade |
| `HUE_CLOCK_SPLASH_BG_HUE_OFFSET` | 85 | Background hue offset (256 / 3) |
| `HUE_CLOCK_SPLASH_BG_SAT` | 96 | Background saturation |
| `HUE_CLOCK_SPLASH_BG_PERCENT` | 5 | Background brightness, percent |
| `HUE_CLOCK_SPLASH_CLOCK_SAT` | 160 | Saturation of the clock keys |
| `HUE_CLOCK_SPLASH_CLOCK_PERCENT` | 40 | Brightness of the clock keys, percent |
| `HUE_CLOCK_SPLASH_PULSE_MS` | 4000 | Length of the seconds pulse ramp |
| `HUE_CLOCK_SPLASH_REACH` | 2 | Size of the splash (2 = the key and the keys that touch it) |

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

Use [desk-agent](https://github.com/philihp/desk-agent). Its README tells you how to install it. Its installer also stops and removes the `host/` LaunchAgent below.

Do not run desk-agent and `host/` at the same time.

### Run host/ without desk-agent

You need Node.js 20 or later (`brew install node`).

```sh
cd host
npm install
npm test        # unit tests
npm start       # sends the time every 15 seconds; Ctrl+C stops it
```

To start the program at login and keep it running:

```sh
./install-launch-agent.sh
```

If you move the folder, run the script again. The log is `~/Library/Logs/com.philihp.gmmk-pro-clock.log`.

## Build the firmware

1. Install QMK: `brew install qmk/qmk/qmk`, then `qmk setup`.
2. Run `./build.sh`. It links `keymap/` into your QMK tree (`$QMK_HOME`, default `~/qmk_firmware`) for Rev 1 and Rev 2, builds both, and copies the `.bin` files to `firmware/`.

## Raw HID protocol

The host sends 32-byte reports on the QMK Raw HID interface (usage page `0xFF60`, usage `0x61`, VID `0x320F`, PID `0x5044`).

| Byte | Value |
|---|---|
| 0 | `0x54` (`'T'`, set time) |
| 1 | Hour, 0–23 |
| 2 | Minute, 0–59 |
| 3 | Second, 0–59 |
| 4–5 | Milliseconds, 0–999, big-endian |
| 6–31 | 0 |

The keyboard replies with 32 bytes: byte 0 is the command, byte 1 is 1 (accepted) or 0 (rejected).
