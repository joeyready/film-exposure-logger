# Tests

Run everything from the project folder:

```bash
tests/run.sh
```

You need Node.js, Python 3 and a C++ compiler, but not the logger itself.

- `simulator/` presses buttons in the browser simulator's code and checks the result.
- `firmware/` takes real functions out of `firmware/src/main.cpp` and runs them on your computer with a stand-in SD card.
  - `host.py`: rewriting the log safely for undo and edit
  - `host2.py`: checking that a shot was saved
  - `host3.py`: button debounce, hold-to-format and screen sleep
  - `host4.py`: restoring the last settings
  - `host5.py`: Film Snake
  - `host6.py`: the 99-roll limit and shot totals

These don't replace testing on the real device.
