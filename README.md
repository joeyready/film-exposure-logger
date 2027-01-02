# Film Exposure Logger

A handheld ESP32 device for recording the settings of each film frame you shoot. Dial in shutter speed and aperture, press SHOT, and the frame is saved to an SD card as CSV.

The repo also includes a browser-based simulator of the interface.

## Features

- Logs roll, frame number, shutter, aperture, ISO and device uptime
- Tracks multiple rolls, each with its own ISO and frame counter
- Optional roll nicknames (up to 12 characters)
- Restores rolls, frame counts and the last shot's shutter and aperture from the SD card at startup
- Hold UP or DOWN to scroll values, with acceleration

## Hardware

- ESP32 development board (`esp32dev`)
- 128×64 SSD1309 OLED (I2C, address `0x3C`)
- SD card module (SPI) and a FAT32-formatted card
- Six momentary push buttons

### Wiring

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

## Build and flash

Install [PlatformIO](https://platformio.org/), then run:

```bash
cd firmware
pio run --target upload
pio device monitor
```

The U8g2 display library is installed automatically.

## Using the logger

| Button | Main screen | Menus |
|---|---|---|
| Left / Right | Switch between shutter and aperture | Move the cursor (roll name only) |
| Up / Down | Change the value | Move through options |
| Menu / Back | Open the menu | Go back |
| Shot / OK | Log the frame | Confirm |

The menu offers **Switch Roll**, **New Roll** (set ISO, then an optional name), **Edit Roll Name** (renames the current roll; blank removes the name), **End Roll**, **Review Roll** (lists the current roll's shots, starting on the latest; Up / Down selects a shot, and Edit corrects its shutter speed or aperture), **Past Rolls** (the same for rolls you have ended, newest first) and **Undo Last Shot** (deletes the most recent frame on the current roll, after a confirmation). **Format Card** comes last: it erases everything on the SD card, so OK has to be held for three seconds. The menu shows four items per page; scroll past the last one to reach the next page.

To reorder the menu, move lines in `menuItems` in `firmware/src/main.cpp`, and in `simulator/index.html` to match.

At power-on a welcome screen shows for two seconds while the SD card is read. If the card is missing or can't be read, a warning follows: OK tries again, Skip carries on, but shots won't save without a card. A card that is inserted but can't be read (for example because it isn't FAT32) can be formatted from that screen with Down.

The screen dims after 30 seconds without a button press and turns off after two minutes. Any button wakes it, and that press does nothing else, so press Shot again to log a frame.

A roll holds up to 99 frames. After that the main screen shows **FULL** and Shot does nothing until you switch rolls, start a new one or undo a shot.

If a shot can't be saved, a full-screen warning stays up until you press OK. The frame number does not advance: check the SD card, then press Shot again to log that frame.

## Data files

`exposures.csv` has one row per logged frame:

```
roll,frame,shutter,aperture,iso,uptime_ms
```

`rolls.csv` records when rolls start, are renamed and end. Columns are roll, event, ISO and nickname; the last two are only written where they apply.

`uptime_ms` is the time since the device powered on, not the date or time of day.

## Simulator

Open `simulator/index.html` in a browser. It needs no build step, keeps data in memory only and does not connect to the device. See [`simulator/README.md`](simulator/README.md) for keyboard controls and deployment.

## Project structure

```
firmware/
  src/main.cpp      Application code
  test/             Standalone button and SD card test sketches
  platformio.ini    Build configuration
simulator/
  index.html        Browser prototype
```

To run a test sketch, temporarily replace the contents of `src/main.cpp` with it and upload.
