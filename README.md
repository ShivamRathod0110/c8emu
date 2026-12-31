# chip8 emulator

built a chip8 emulator in c. chip8 is a tiny virtual machine from the 70s, so it's a good first project for learning how cpus work.

**[download for windows](https://github.com/ShivamRathod0110/c8emu/releases/latest/download/chip8-windows.zip)**

[![latest release](https://img.shields.io/github/v/release/ShivamRathod0110/c8emu)](https://github.com/ShivamRathod0110/c8emu/releases)


## what it does

* all 35 original chip8 opcodes
* 64x32 screen, scaled up
* 16-key keypad on the keyboard
* beep when the sound timer runs
* release builds for windows, linux and mac (github actions)

## run it on windows

* download `chip8-windows.zip` from the link above (not the "source code" downloads)
* unzip, keep everything in the same folder
* drag a `.ch8` rom onto `chip8.exe`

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

## development setup

pick whichever fits your machine.

### option 1: WSL (windows, easiest for daily work)

WSL runs linux inside windows, so the build works the same as on linux.

1. open powershell as admin and run `wsl --install`, then restart
2. open **ubuntu** from the start menu and run:
   ```bash
   sudo apt update
   sudo apt install build-essential libsdl2-dev
   ```
3. in vs code, install the **WSL** extension
4. press `ctrl+shift+p`, pick **WSL: Open Folder in WSL**, and open the project
5. in the vs code terminal:
   ```bash
   make
   ./chip8 roms/test.ch8
   ```

on windows 11 the window should show up normally. test the sound too.

### option 2: MSYS2 (native windows build)

1. install [MSYS2](https://www.msys2.org)
2. open the **UCRT64** shell and run:
   ```bash
   pacman -S make zip mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-SDL2
   ```
3. in vs code, set the default terminal to UCRT64 (`terminal.integrated.defaultProfile.windows`)
4. build with `make`, then run `./chip8.exe roms/test.ch8`

you only need to install these once. after that, open the folder in vs code and build from the UCRT64 terminal.

### option 3: just play it

don't want to build anything? grab `chip8-windows.zip` from the link at the top and drag a rom onto `chip8.exe`.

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

* [kripod/chip8-roms](https://github.com/kripod/chip8-roms) (games and demos)
* [Timendus/chip8-test-suite](https://github.com/Timendus/chip8-test-suite) (test roms)

only original chip8 roms work so far. super-chip and xo-chip won't.

## testing

ran the timendus suite:

* `3-corax+`: opcode tests pass
* `6-keypad`: keys light the right tiles
* `7-beep`: plays the sos pattern

## decisions

some chip8 behavior changed between versions. this emulator does:

* shifts (`8XY6`, `8XYE`) shift `VX`
* `FX55` / `FX65` leave `I` alone
* `BNNN` uses `V0`
* `8XY1`-`8XY3` don't reset `VF`
* sprites clip at the edges, don't wrap

if a game acts weird, check these first.

## code

* `src/chip8.c` and `chip8.h`: the cpu. no sdl in here.
* `src/main.c`: window, keyboard, sound, main loop. about 10 instructions per frame, timers at 60hz.

## todo

* original vs modern behavior setting
* pause, reset, speed controls
* super-chip
* debugger with register view

## thanks
