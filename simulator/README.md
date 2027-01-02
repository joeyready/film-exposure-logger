# Film Logger Simulator — v0.5

Static browser prototype for the Film Exposure Logger interface. It mirrors the behavior of `firmware/src/main.cpp`.

## Controls

- **Left / Right:** toggle the editable field (Shutter or Aperture).
- **Up / Down:** change the selected value (move through lists in menus). **Hold** to repeat: slow at first, then faster. Only Up/Down repeat, and only on the main, New Roll, Roll Name, Switch Roll, Review Roll, Past Rolls and Edit Shot screens.
- **Menu / Back (button 5):** open the menu from the main screen; go back in menus.
- **Shot / OK (button 6):** log the current frame on the main screen; confirm in menus.
- Keyboard: arrow keys, Enter or Space for SHOT/OK, Esc or M for MENU/BACK.

## Screens

Welcome (two seconds at start-up), Main, Menu, Switch Roll, New Roll (sets film ISO), Roll Name (optional nickname, up to 12 characters: letters, digits and `-+./`), Edit Roll Name (same entry screen, for the current roll; blank removes the name), End Roll (confirmation), Review Roll (shot number, aperture and shutter speed for the current roll; starts on the latest, Up/Down selects a shot, EDIT corrects it), Past Rolls (ended rolls, newest first; OK opens one like Review Roll), Undo Last Shot (confirmation; deletes the current roll's most recent frame), Format Card (hold OK for three seconds to erase everything), Film Snake (a small game: arrows steer, holding the one you're moving in goes faster, SHOT plays or pauses, MENU quits; nothing is logged) and About (roll and shot totals, card status and version). Once there are 99 rolls, New Roll shows a "99 rolls = full" message instead. A nickname replaces "FILM LOGGER" on the main screen and appears in Switch Roll. ISO is set per roll, not on the main screen. Shutter, aperture and ISO lists match the firmware.

The page also shows live previews of `exposures.csv` and `rolls.csv`, with download buttons.

## Diagnostics

Test switches are commented out in `index.html`. Delete the two `DIAGNOSTICS` comment lines and reload to show them:

- **SD card failure:** shows the "Shot not saved" warning when you log a shot. OK returns to the same frame without logging it. Add `checked` to the checkbox to also see the no-card warning at start-up.
- **Screen sleep:** dims the screen after 5 seconds and turns it off after 10 (30 seconds and two minutes on the device). The press that wakes it does nothing else. Without this switch, the simulator never sleeps.

## Run locally

Open `index.html` in a browser. No build tools or dependencies are required.

## Deploy to Vercel

Import the GitHub repository and set the project Root Directory to `simulator`. Use the `Other` framework preset with no build command and `.` as the output directory.

This is a UI prototype only. Data lives in memory and resets on reload; it does not communicate with the ESP32.
