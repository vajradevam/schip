# CHIP-8

CHIP-8 and Super-CHIP emulator in C + SDL2.

## Arch Linux

Install dependencies:

```sh
sudo pacman -S sdl2 make gcc
```

Build:

```sh
make
```

Run the launcher:

```sh
./chip8
```

Or run a ROM directly:

```sh
./chip8 roms/1-chip8-logo.ch8
```

## Options

```sh
./chip8 --profile schip-modern --rewind roms/8-scrolling.ch8
```

Useful flags:

```text
-s N                         window scale
-c N                         cycles per second
--profile chip8|schip-modern|schip-legacy|advanced
--fg '#RRGGBB'               foreground color
--bg '#RRGGBB'               background color
--debug                      start paused/debugging
--rewind                     enable rewind
```

## Keys

```text
Esc        quit
Space      pause
F1         debugger
F10        step
F12        dump registers
F5         save state
F9         load state
Backspace  rewind
```

CHIP-8 keypad:

```text
1 2 3 C    ->    1 2 3 4
4 5 6 D    ->    Q W E R
7 8 9 E    ->    A S D F
A 0 B F    ->    Z X C V
```

## ROM Config

Optional sidecar files are supported:

```text
game.ch8
game.ch8.toml
```

Example:

```toml
profile = schip-modern
cycles_per_second = 700
scale = 8
foreground = #FFFFFF
background = #101820
rewind = true
```

The `.ch8` file stays unchanged.

## License

This emulator is GPL-3.0-or-later. See [LICENSE](LICENSE).

Bundled test ROMs are from Timendus' CHIP-8 test suite and are GPL-3.0. See
[roms/LICENSE.Timendus-chip8-test-suite.txt](roms/LICENSE.Timendus-chip8-test-suite.txt).
