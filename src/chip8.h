#ifndef CHIP8_H
#define CHIP8_H

#include <stdbool.h>
#include <stdint.h>

#define CHIP8_WIDTH         64
#define CHIP8_HEIGHT        32
#define CHIP8_MEM_SIZE      4096
#define CHIP8_PROGRAM_START 0x200  /* ROMs are loaded here */
#define CHIP8_FONT_START    0x050  /* built-in hex digit sprites */

typedef struct {
    uint8_t  memory[CHIP8_MEM_SIZE];
    uint8_t  V[16];                         /* V0..VF; VF is the flag register */
    uint16_t I;                             /* index register */
    uint16_t pc;                            /* program counter */
    uint16_t stack[16];                     /* return addresses */
    uint8_t  sp;                            /* stack pointer: number of entries */
    uint8_t  display[CHIP8_WIDTH * CHIP8_HEIGHT]; /* 1 = pixel on */
    bool     keys[16];                      /* true while a key is held */
    uint8_t  delay_timer;
    uint8_t  sound_timer;
    bool     draw_flag;                     /* set when the display changes */
} Chip8;

void chip8_init(Chip8 *c);
bool chip8_load_rom(Chip8 *c, const char *path);
void chip8_cycle(Chip8 *c);        /* run one instruction */
void chip8_tick_timers(Chip8 *c);  /* call at 60 Hz */

#endif