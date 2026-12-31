# chip8 emulator

build a chip8 emulator in c. chip8 is a tiny virtual machine from the 70s, so it's a good first project for learning how cpus work.

## what it does

- all 35 original chip8 opcodes
- 64x32 screen, scaled up
- 16-key keypad on the keyboard
- beep when the sound timer runs
- release builds for windows, linux and mac (github actions)

## run it on windows

- download `chip8-windows.zip` from releases
- unzip, keep everything in the same folder
- drag a `.ch8` rom onto `chip8.exe`

## build it

needs a c compiler, make, and sdl2.

linux:
```bash
sudo apt install build-essential libsdl2-dev
make
./chip8 roms/test.ch8
```

mac:
```bash
brew install sdl2
make
./chip8 roms/test.ch8
```

windows (MSYS2, UCRT64 shell):
```bash
pacman -S make zip mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2
make
./chip8.exe roms/test.ch8
```

## controls

keypad layout mapped to the left side of the keyboard:

```
1 2 3 C        1 2 3 4
4 5 6 D   ->   Q W E R
7 8 9 E        A S D F
A 0 B F        Z X C V
```

`esc` quits.

## roms

no roms in the repo. try:

- kripod/chip8-roms (games and demos)
- Timendus/chip8-test-suite (test roms)

only original chip8 roms work so far. super-chip and xo-chip won't.

## testing

ran the timendus suite:

- `3-corax+`: opcode tests pass
- `6-keypad`: keys light the right tiles
- `7-beep`: plays the sos pattern

## decisions

some chip8 behavior changed between versions. this emulator does:

- shifts (`8XY6`, `8XYE`) shift `VX`
- `FX55` / `FX65` leave `I` alone
- `BNNN` uses `V0`
- `8XY1`-`8XY3` don't reset `VF`
- sprites clip at the edges, don't wrap

if a game acts weird, check these first.

## code

- `src/chip8.c` and `chip8.h`: the cpu. no sdl in here.
- `src/main.c`: window, keyboard, sound, main loop. about 10 instructions per frame, timers at 60hz.

## todo

- original vs modern behavior setting
- pause, reset, speed controls
- super-chip
- debugger with register view

## thanks
