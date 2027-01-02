# Film Exposure Logger

**A pocket device that remembers the settings of every film photo you take.**

Digital cameras save the shutter speed and aperture with each picture. Film cameras don't, so unless you write them down, they're gone by the time your scans come back. Set the exposure, press one button, and this logger saves it to an SD card.

![Logging a shot, then correcting it in Review Roll](docs/demo.gif)

*Recorded in the browser simulator, which mirrors the device's screens and buttons.*

**[Try the simulator in your browser](https://film-exposure-logger-simulator.vercel.app/)**

![Breadboard prototype with an ESP32, an OLED screen showing frame 5, and six buttons](docs/logger.jpg)

**Status:** working breadboard prototype, moving to a soldered board next. The newest features (SD card recovery and formatting, screen sleep) have been tested in simulation but not yet on the hardware.

## What it does

- **Logs a shot with one press:** roll, frame, shutter speed, aperture and ISO
- **Handles several rolls at once,** each with its own name, ISO and frame count
- **Lets you fix mistakes:** undo the last shot, or review a roll and correct any frame
- **Picks up where you left off,** restoring your rolls and last settings at power-on
- **Keeps your data in plain CSV files** that open in any spreadsheet

## Design decisions

**Never lose a shot silently.** After saving, the firmware reads the row back from the card. If it isn't there, a full-screen warning appears and the frame number doesn't advance. Put the card back, press Shot again, and it reconnects without a restart.

**Survive losing power.** Undoing or editing a shot means rewriting the log. The new version is written to a separate file and its size checked before it replaces the original, which is kept until the swap is done. If power is lost midway, the original is restored at the next start.

**One press, one frame.** Buttons are debounced, Shot never repeats when held, and the press that wakes a sleeping screen does nothing else. Formatting the card means holding OK for three seconds.

**Try it before soldering it.** The [simulator](simulator/README.md) runs the same screens and menus in a browser, so changes can be tried without the hardware.

## Hardware

- ESP32 development board (`esp32dev`)
- 128×64 SSD1309 OLED (I2C, address `0x3C`)
- SD card module (SPI) and a FAT32-formatted card
- Six momentary push buttons

| Part | Signal | GPIO |
|---|---|---|
| OLED | SDA / SCL | 21 / 22 |
| SD | CS / SCK / MISO / MOSI | 5 / 18 / 19 / 23 |
| Button 1 | Left | 13 |
| Button 2 | Right | 14 |
| Button 3 | Down | 25 |
| Button 4 | Up | 26 |
| Button 5 | Menu / Back | 27 |
| Button 6 | Shot / OK | 32 |

Buttons use the internal pull-ups, so wire each one between its GPIO and ground.

## Build it

Install [PlatformIO](https://platformio.org/), then run:

```bash
cd firmware
pio run --target upload
pio device monitor
```

The U8g2 display library is installed automatically.

To try the simulator, open `simulator/index.html` in a browser. There is nothing to install.

## Using it

| Button | Main screen | Menus |
|---|---|---|
| Left / Right | Switch between shutter and aperture | Move the cursor, or switch setting when editing a shot |
| Up / Down | Change the value (hold to go faster) | Move through the list |
| Menu / Back | Open the menu | Go back |
| Shot / OK | Log the frame | Confirm |

On some screens the two side buttons do something else, such as Edit or Save. The label on the screen always shows what they do.

| Menu item | What it does |
|---|---|
| Undo Last Shot | Deletes the latest frame on the current roll, after a confirmation |
| Review Roll | Lists the current roll's shots, starting on the latest; Edit corrects one |
| Switch Roll | Changes to another open roll |
| New Roll | Starts a roll: set the ISO, then an optional name (up to 12 characters) |
| End Roll | Closes the current roll |
| Edit Roll Name | Renames the current roll; a blank name removes it |
| Past Rolls | Reviews rolls you have ended, newest first |
| Format Card | Erases everything on the SD card; hold OK for three seconds |
| Film Snake | A small game, just for fun: eat the film, and it speeds up every 10 |
| About | Shows roll and shot totals, whether the card is working, and the version |

Good to know:

- A roll holds up to 99 frames, then the main screen shows **FULL**.
- A card holds up to 99 rolls, including ended ones. After that, copy your files to a computer and format the card.
- The screen dims after 30 seconds and turns off after two minutes. Press any button to wake it, then Shot to log.
- If the card is missing at power-on, you get a warning. A card that can't be read can be formatted from that screen with Down.

## Data files

`exposures.csv` has one row per frame:

```
roll,frame,shutter,aperture,iso,uptime_ms
R01,1,1/125,f/5.6,400,48210
```

`uptime_ms` is the time since the device was switched on, not the time of day. A clock module is planned.

`rolls.csv` records when rolls are started, renamed and ended. Its columns are roll, event, ISO and nickname; the last two are only filled in where they apply.

## Project structure

```
firmware/
  src/main.cpp      Application code
  test/             Standalone button and SD card test sketches
  platformio.ini    Build configuration
simulator/
  index.html        Browser simulator
docs/
  demo.gif          Demo shown above
  logger.jpg        Photo of the breadboard prototype
```

- **To run a test sketch,** temporarily replace the contents of `src/main.cpp` with it and upload.
- **To reorder the menu,** move lines in `menuItems` in `firmware/src/main.cpp`, and in `simulator/index.html` to match.
