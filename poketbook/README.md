# Mazuno for PocketBook 301

This is a native PocketBook application based on the Arduino maze game in the
repository. PocketBook 301 has a 600x800 monochrome E Ink display, so the game
uses a 19x23 maze with 30-pixel cells and the reader's hardware arrow keys.

## Controls

- `KEY_UP`, `KEY_DOWN`, `KEY_LEFT`, `KEY_RIGHT`: move through the maze
- `OK`: start a new game after the scoreboard is shown
- `BACK`: close the application

Stars must be collected before the exit opens. Hearts add four steps. Remaining
steps and collected hearts contribute to the score when a level is completed.

## Build

Install the PocketBook SDK and pass its directory to `make`:

```sh
make PBSDK=/path/to/PBSDK
```

This creates `mazuno.app`. Copy it to the reader's applications directory (or
to an application folder on the SD card) and launch it from the PocketBook
application menu.

The default SDK path in the `Makefile` matches the path used by the public
PocketBook SDK examples. The application uses the SDK's `inkview.h` and
`-linkview`, so it must be built with the ARM cross-compiler supplied by that
SDK; it is not a macOS executable.