# chip8 emulator

build a chip8 emulator in c. chip8 is a tiny virtual machine from the 70s, so it's a good first project for learning how cpus work.

**[download for windows](https://github.com/ShivamRathod0110/c8emu/releases/latest/download/chip8-windows.zip)**

[![latest release](https://img.shields.io/github/v/release/ShivamRathod0110/c8emu)](https://github.com/ShivamRathod0110/c8emu/releases)

## what it does

* all 35 original chip8 opcodes
* 64x32 screen, scaled up
* 16-key keypad on the keyboard
* release builds for windows, linux and mac (github actions)

## run it on windows

* download `chip8-windows.zip` from the link above (not the "source code" downloads)
* unzip, keep everything in the same folder
* drag a `.ch8` rom onto `chip8.exe`

## build it

needs a c compiler, make, and sdl2.

linux(unverified and suggested by AI):

```bash
sudo apt install build-essential libsdl2-dev
make
./chip8 roms/test.ch8
```

mac(unverified and suggested by AI):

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

on windows 11 the window should show up normally.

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

the repo includes one small rom:

* `roms/test.ch8`: draws a test pattern

for more, try:

* [kripod/chip8-roms](https://github.com/kripod/chip8-roms) (games and demos)
* [Timendus/chip8-test-suite](https://github.com/Timendus/chip8-test-suite) (test roms)

only original chip8 roms work so far. super-chip and xo-chip won't.

## testing

ran the timendus suite:

* `3-corax+`: opcode tests pass
* `6-keypad`: keys light the right tiles

## decisions

some chip8 behavior changed between versions. this emulator does:

* shifts (`8XY6`, `8XYE`) shift `VX`
* `FX55` / `FX65` leave `I` alone
* `BNNN` uses `V0`
* `8XY1`-`8XY3` don't reset `VF`
* sprites clip at the edges, don't wrap

if a game acts weird, check these first.

## how it works

the project has two halves. `chip8.c` is the cpu. it knows nothing about windows or keyboards. `main.c` is the front end. it uses sdl2 to draw and read keys. the cpu only exposes a few functions (`chip8_init`, `chip8_load_rom`, `chip8_cycle`, `chip8_tick_timers`), so the front end drives it.

### machine state

everything the emulated machine has lives in one struct, `Chip8`, in `chip8.h`:

| field | size | what it does |
|---|---|---|
| `memory[4096]` | 4 KB | all ram. programs, font data and sprites live here |
| `V[16]` | 16 × 8-bit | general registers `V0`–`VF`. `VF` doubles as a flag register |
| `I` | 16-bit | index register, used as a pointer into memory |
| `pc` | 16-bit | program counter, the address of the next instruction |
| `stack[16]`, `sp` | 16 × 16-bit | return addresses for subroutine calls |
| `display[64*32]` | 1 byte per pixel | 1 means lit, 0 means dark |
| `keys[16]` | bool each | `true` while that keypad key is held down |
| `delay_timer`, `sound_timer` | 8-bit | count down by 1 every frame at 60 hz |
| `draw_flag` | bool | set when the display changes (the front end currently redraws every frame anyway) |

### memory map

```
0x000 - 0x04F   unused (the original interpreter lived here)
0x050 - 0x09F   built-in font: 16 hex digit sprites, 5 bytes each
0x200 - 0xFFF   your rom, loaded here and run from here
```

the font is a set of 4×5 pixel sprites for the digits `0`–`F`. games use `FX29` to point `I` at a digit, then draw it with `DXYN`. that's how games show scores.

`chip8_init` zeroes all of this, copies the font into place, and sets `pc = 0x200`. `chip8_load_rom` reads the file with `fread` straight into memory at `0x200`. if the file is bigger than the 3584 bytes that fit there, it's rejected.

### the cpu cycle

every instruction is two bytes, stored big-endian. `chip8_cycle` does three things, in order:

1. **fetch.** read the byte at `pc` and the one after it, and combine them into one 16-bit opcode: `(memory[pc] << 8) | memory[pc+1]`.
2. **advance.** add 2 to `pc` *before* running the instruction. this matters for jumps and skips. a jump simply overwrites `pc`. a skip adds another 2 on top, which steps over the next instruction.
3. **decode and execute.** pull out the fields most opcodes need: `x` and `y` (the register numbers in the second and third hex digits), `n` (the last digit), `nn` (the last two digits), and `nnn` (the last three digits as an address). then switch on the first hex digit.

the switch sends each opcode family to the right place. `8XYN` goes to `alu()`. `FXNN` goes to `misc()`. `DXYN` goes to `draw()`. `EX9E` and `EXA1` go to `skip_on_key()`. the simple ones, like `1NNN` (jump) or `6XNN` (load a constant), are handled inline.

anything that doesn't match a known opcode calls `fatal()`, which prints the opcode and exits. that's how you find missing instructions.

### the opcode families

**`0x0`: system.** `00E0` clears the display. `00EE` returns from a subroutine, by popping an address off the stack into `pc`. `0NNN` (calling machine code on the original hardware) is not supported.

**`1NNN`, `2NNN`: jumps and calls.** `1NNN` sets `pc` to `NNN`. `2NNN` first pushes the current `pc` onto the stack, then jumps. because `pc` was already advanced, the saved address points to the instruction after the call, which is where `00EE` returns to.

**`3XNN`, `4XNN`, `5XY0`, `9XY0`: skips.** each compares a register with a value or another register, and adds 2 to `pc` if the condition is true. this is how games do `if` checks.

**`6XNN`, `7XNN`, `ANNN`: loads.** `6XNN` sets `VX` to a constant. `7XNN` adds a constant to `VX`, wrapping at 255 and not touching `VF`. `ANNN` sets `I`.

**`8XYN`: register math (`alu()`).** every one of these works on `VX`, using `VY` as the second operand:

| opcode | operation | `VF` after |
|---|---|---|
| `8XY0` | `VX = VY` | unchanged |
| `8XY1` / `8XY2` / `8XY3` | `VX` OR / AND / XOR `VY` | unchanged |
| `8XY4` | `VX = VX + VY` | carry (1 if the sum is over 255) |
| `8XY5` | `VX = VX - VY` | no-borrow (1 if `VX >= VY`) |
| `8XY7` | `VX = VY - VX` | no-borrow (1 if `VY >= VX`) |
| `8XY6` | shift `VX` right by 1 | the bit that was shifted out |
| `8XYE` | shift `VX` left by 1 | the bit that was shifted out |

the detail that trips people up is the order of writes. the result goes into `VX` first, and then `VF` is written. that way, if `X` is `F`, the flag wins. the carry and borrow values are also computed from the operands *before* the result is written, for the same reason.

**`BNNN`: jump with offset.** jumps to `NNN + V0`. this is the original cosmac behavior.

**`CXNN`: random.** `VX` becomes a random byte ANDed with `NN`. it uses the standard `rand()` function.

**`DXYN`: drawing (`draw()`).** this is the most involved opcode:

1. read the starting position from `VX` and `VY`, wrapping with modulo so a sprite that starts off-screen still lands on screen.
2. clear `VF`.
3. for each of the `N` rows, read one byte from memory at `I + row`. each byte is 8 pixels, most significant bit on the left.
4. for each bit that's set, XOR that pixel onto the display. if the pixel was already lit, it turns off, and `VF` is set to 1. that's how collisions are detected.
5. stop drawing at the right and bottom edges. sprites are clipped, not wrapped.

because drawing is XOR, drawing the same sprite twice erases it. that's how games move things and erase old frames without clearing the whole screen.

**`EX9E`, `EXA1`: keyboard skips (`skip_on_key()`).** these look up `keys[VX & 0xF]`. `EX9E` skips if the key is held. `EXA1` skips if it isn't.

**`FXNN`: the miscellaneous group (`misc()`).**

| opcode | what it does |
|---|---|
| `FX07` | `VX = delay timer` |
| `FX0A` | wait for a key. if no key is held, `pc` goes back by 2 so this same instruction runs again next cycle. the first pressed key is stored in `VX` |
| `FX15` / `FX18` | set the delay timer / sound timer to `VX` |
| `FX1E` | `I = I + VX`, masked to 12 bits |
| `FX29` | `I` = address of the font sprite for digit `VX` (`0x50 + digit × 5`) |
| `FX33` | writes the hundreds, tens and ones digits of `VX` to `memory[I]`, `[I+1]`, `[I+2]` |
| `FX55` | stores `V0` through `VX` into memory starting at `I` |
| `FX65` | loads `V0` through `VX` from memory starting at `I` |

`FX55` and `FX65` leave `I` alone. some interpreters increment `I` as they go. that's one of the choices listed under decisions.

### timers and the 60 hz clock

the delay and sound timers count down once per frame, not once per instruction. `chip8_tick_timers` is called from the main loop after each batch of instructions, and each timer above zero goes down by one. games use the delay timer to pace animation: they set it to a number, then loop until it reaches zero.

### input

`main.c` maps sdl key events to the 16 keypad slots with a lookup table, `keymap[]`. on key down, `keys[k]` becomes `true`. on key up, it becomes `false`. the cpu reads that array directly, so there's no event queue between them.

`FX0A` is the one wait instruction. it doesn't block the program. it rewinds `pc` each cycle until a key shows up, so the emulator keeps running and keeps handling events while it waits.

### the main loop

`main.c` runs this loop until you press `esc` or close the window:

1. **events.** process all pending sdl events. update `keys[]` and check for quit.
2. **cpu.** run `CYCLES_PER_FRAME` instructions (10 by default). that's about 600 instructions per second, roughly the speed of the original machines.
3. **timers.** call `chip8_tick_timers` once.
4. **draw.** clear the window to black, then fill a 12×12 rectangle for each lit pixel. the window is 768×384 pixels.
5. **wait.** `SDL_Delay(16)`, which gives roughly 60 frames per second.

the 16 ms wait isn't exact, so the speed is approximate. for a tighter frame limit, measure how long each frame took and wait for the rest.

### errors

the emulator stops with a message for anything it can't handle:

* an opcode that doesn't match any known instruction
* a `return` with nothing on the stack
* a `call` with the stack full (16 levels)
* a rom bigger than memory allows

these messages go to stderr. the windows build is a console program, so run it from a terminal to read them.

### where to look first

if you want to read the code, start with `execute` in `chip8.c`, then `alu` and `draw`. they hold most of the logic. then read `main` in `main.c` to see how the front end drives the cpu.

## project layout

```
c8emu/
├── src/
│   ├── chip8.h        cpu state and api
│   ├── chip8.c        instruction decoding and execution
│   └── main.c         window, input and main loop
├── roms/
│   └── test.ch8       test pattern
├── Makefile
└── .github/workflows/release.yml   builds release zips for each platform
```

## todo

* original vs modern behavior setting
* pause, reset, speed controls
* super-chip
* debugger with register view

## thanks
