# Test ROMs

These ROMs are from Timendus' CHIP-8 test suite:

https://github.com/Timendus/chip8-test-suite

The test suite is licensed under GPL-3.0. These are intended for emulator
validation, not as bundled commercial games.

Useful runs:

```sh
./chip8 roms/1-chip8-logo.ch8
./chip8 roms/2-ibm-logo.ch8
./chip8 roms/3-corax-plus.ch8
./chip8 roms/4-flags.ch8
./chip8 roms/5-quirks.ch8
./chip8 roms/6-keypad.ch8
./chip8 roms/7-beep.ch8
./chip8 roms/8-scrolling.ch8
```

Super-CHIP profile examples:

```sh
./chip8 --profile schip-modern roms/8-scrolling.ch8
./chip8 --profile schip-legacy roms/5-quirks.ch8
./chip8 --rewind --fg '#D8F3DC' --bg '#081C15' roms/3-corax-plus.ch8
```
