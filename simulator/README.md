# Film Logger Simulator — v0.5

Static browser prototype for the Film Exposure Logger interface. It mirrors the behavior of `firmware/src/main.cpp`.

## Controls

- **Left / Right:** toggle the editable field (Shutter or Aperture).
- **Up / Down:** change the selected value (move through lists in menus). **Hold** to repeat: slow at first, then faster. Only Up/Down repeat, and only on the main, New Roll and Roll Name screens.
- **Menu / Back (button 5):** open the menu from the main screen; go back in menus.
- **Shot / OK (button 6):** log the current frame on the main screen; confirm in menus.
- Keyboard: arrow keys, Enter or Space for SHOT/OK, Esc or M for MENU/BACK.

## Screens

Main, Menu, Switch Roll, New Roll (sets film ISO), Roll Name (optional nickname, up to 12 characters: letters, digits and `-+./`), End Roll (confirmation) and Undo Last Shot (confirmation; deletes the current roll's most recent frame). A nickname replaces "FILM LOGGER" on the main screen and appears in Switch Roll. ISO is set per roll, not on the main screen. Shutter, aperture and ISO lists match the firmware.

The page also shows live previews of `exposures.csv` and `rolls.csv`, with download buttons.

## Run locally

Open `index.html` in a browser. No build tools or dependencies are required.

## Deploy to Vercel

Import the GitHub repository and set the project Root Directory to `simulator`. Use the `Other` framework preset with no build command and `.` as the output directory.

This is a UI prototype only. Data lives in memory and resets on reload; it does not communicate with the ESP32.
