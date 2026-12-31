#include "chip8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Built-in 4x5 hex digit sprites, 5 bytes each (digits 0-F) */
static const uint8_t fontset[80] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0,  /* 0 */
    0x20, 0x60, 0x20, 0x20, 0x70,  /* 1 */
    0xF0, 0x10, 0xF0, 0x80, 0xF0,  /* 2 */
    0xF0, 0x10, 0xF0, 0x10, 0xF0,  /* 3 */
    0x90, 0x90, 0xF0, 0x10, 0x10,  /* 4 */
    0xF0, 0x80, 0xF0, 0x10, 0xF0,  /* 5 */
    0xF0, 0x80, 0xF0, 0x90, 0xF0,  /* 6 */
    0xF0, 0x10, 0x20, 0x40, 0x40,  /* 7 */
    0xF0, 0x90, 0xF0, 0x90, 0xF0,  /* 8 */
    0xF0, 0x90, 0xF0, 0x10, 0xF0,  /* 9 */
    0xF0, 0x90, 0xF0, 0x90, 0x90,  /* A */
    0xE0, 0x90, 0xE0, 0x90, 0xE0,  /* B */
    0xF0, 0x80, 0x80, 0x80, 0xF0,  /* C */
    0xE0, 0x90, 0x90, 0x90, 0xE0,  /* D */
    0xF0, 0x80, 0xF0, 0x80, 0xF0,  /* E */
    0xF0, 0x80, 0xF0, 0x80, 0x80,  /* F */
};

/* Wrap an address into the 4 KB memory range */
#define MEM_IDX(a) ((a) % CHIP8_MEM_SIZE)

/* Print a diagnostic and stop. A real emulator would show this in the UI. */
static void fatal(const char *what, uint16_t op) {
    fprintf(stderr, "CHIP-8 error: %s (opcode 0x%04X)\n", what, op);
    exit(EXIT_FAILURE);
}

void chip8_init(Chip8 *c) {
    memset(c, 0, sizeof *c);          /* zero all memory, registers, display */
    c->pc = CHIP8_PROGRAM_START;
    memcpy(&c->memory[CHIP8_FONT_START], fontset, sizeof fontset);
}

bool chip8_load_rom(Chip8 *c, const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) {
        perror(path);
        return false;
    }

    size_t max = CHIP8_MEM_SIZE - CHIP8_PROGRAM_START;
    fread(&c->memory[CHIP8_PROGRAM_START], 1, max, f);
    bool too_big = (fgetc(f) != EOF);  /* any byte left means the ROM is too large */
    fclose(f);

    if (too_big) {
        fprintf(stderr, "ROM is larger than %zu bytes\n", max);
        return false;
    }
    return true;
}

void chip8_tick_timers(Chip8 *c) {
    if (c->delay_timer > 0) c->delay_timer--;
    if (c->sound_timer > 0) c->sound_timer--;
}

/* ---------- opcode families ---------- */

/* 8XY0 - 8XYE: register arithmetic and logic */
static void alu(Chip8 *c, uint16_t op) {
    uint8_t x = (op >> 8) & 0xF;
    uint8_t y = (op >> 4) & 0xF;
    uint8_t n = op & 0xF;
    uint8_t *V = c->V;

    switch (n) {
    case 0x0: V[x] = V[y]; break;
    case 0x1: V[x] |= V[y]; break;
    case 0x2: V[x] &= V[y]; break;
    case 0x3: V[x] ^= V[y]; break;
    case 0x4: {                                /* ADD, VF = carry */
        uint16_t sum = V[x] + V[y];            /* 16 bits so we can see the carry */
        V[x] = (uint8_t)sum;
        V[0xF] = sum > 0xFF;
        break;
    }
    case 0x5: {                                /* SUB Vx - Vy, VF = NOT borrow */
        uint8_t no_borrow = V[x] >= V[y];
        V[x] = V[x] - V[y];
        V[0xF] = no_borrow;
        break;
    }
    case 0x6: {                                /* SHR, VF = bit shifted out */
        uint8_t lsb = V[x] & 0x1;
        V[x] >>= 1;
        V[0xF] = lsb;
        break;
    }
    case 0x7: {                                /* SUBN Vy - Vx, VF = NOT borrow */
        uint8_t no_borrow = V[y] >= V[x];
        V[x] = V[y] - V[x];
        V[0xF] = no_borrow;
        break;
    }
    case 0xE: {                                /* SHL, VF = bit shifted out */
        uint8_t msb = (V[x] >> 7) & 0x1;
        V[x] <<= 1;
        V[0xF] = msb;
        break;
    }
    default:
        fatal("unknown ALU opcode", op);
    }
}

/* DXYN: draw an n-row sprite from memory[I] at (Vx, Vy), XOR onto the screen */
static void draw(Chip8 *c, uint16_t op) {
    uint8_t x = (op >> 8) & 0xF;
    uint8_t y = (op >> 4) & 0xF;
    uint8_t n = op & 0xF;

    uint8_t start_x = c->V[x] % CHIP8_WIDTH;
    uint8_t start_y = c->V[y] % CHIP8_HEIGHT;
    c->V[0xF] = 0;                             /* becomes 1 if any pixel is erased */

    for (uint8_t row = 0; row < n; row++) {
        int py = start_y + row;
        if (py >= CHIP8_HEIGHT) break;         /* clip at the bottom */

        uint8_t sprite = c->memory[MEM_IDX(c->I + row)];
        for (int col = 0; col < 8; col++) {
            int px = start_x + col;
            if (px >= CHIP8_WIDTH) break;      /* clip at the right */

            if (sprite & (0x80 >> col)) {
                uint8_t *pixel = &c->display[py * CHIP8_WIDTH + px];
                if (*pixel) c->V[0xF] = 1;     /* collision */
                *pixel ^= 1;
            }
        }
    }
    c->draw_flag = true;
}

/* EX9E / EXA1: skip based on key state */
static void skip_on_key(Chip8 *c, uint16_t op) {
    uint8_t x  = (op >> 8) & 0xF;
    uint8_t nn = op & 0xFF;
    bool pressed = c->keys[c->V[x] & 0xF];

    if (nn == 0x9E) {
        if (pressed) c->pc += 2;
    } else if (nn == 0xA1) {
        if (!pressed) c->pc += 2;
    } else {
        fatal("unknown key opcode", op);
    }
}

/* FX07 - FX65: timers, keys, I register, BCD, and memory transfers */
static void misc(Chip8 *c, uint16_t op) {
    uint8_t x  = (op >> 8) & 0xF;
    uint8_t nn = op & 0xFF;

    switch (nn) {
    case 0x07:                                 /* LD Vx, DT */
        c->V[x] = c->delay_timer;
        break;

    case 0x0A:                                 /* LD Vx, K: wait for a key */
        for (int k = 0; k < 16; k++) {
            if (c->keys[k]) {
                c->V[x] = (uint8_t)k;
                return;
            }
        }
        c->pc -= 2;                            /* no key yet: run this again */
        break;

    case 0x15:                                 /* LD DT, Vx */
        c->delay_timer = c->V[x];
        break;

    case 0x18:                                 /* LD ST, Vx */
        c->sound_timer = c->V[x];
        break;

    case 0x1E:                                 /* ADD I, Vx */
        c->I = (c->I + c->V[x]) & 0xFFF;
        break;

    case 0x29:                                 /* LD F, Vx: font sprite address */
        c->I = CHIP8_FONT_START + (c->V[x] & 0xF) * 5;
        break;

    case 0x33: {                               /* BCD of Vx into I, I+1, I+2 */
        uint8_t v = c->V[x];
        c->memory[MEM_IDX(c->I)]     = v / 100;
        c->memory[MEM_IDX(c->I + 1)] = (v / 10) % 10;
        c->memory[MEM_IDX(c->I + 2)] = v % 10;
        break;
    }

    case 0x55:                                 /* LD [I], Vx: store V0..Vx */
        for (int i = 0; i <= x; i++)
            c->memory[MEM_IDX(c->I + i)] = c->V[i];
        break;

    case 0x65:                                 /* LD Vx, [I]: load V0..Vx */
        for (int i = 0; i <= x; i++)
            c->V[i] = c->memory[MEM_IDX(c->I + i)];
        break;

    default:
        fatal("unknown F-opcode", op);
    }
}

/* ---------- main dispatch ---------- */

void chip8_cycle(Chip8 *c) {
    /* Fetch: two bytes, big-endian */
    uint16_t op = (uint16_t)((c->memory[c->pc] << 8) | c->memory[c->pc + 1]);
    c->pc += 2;

    /* Decode the fields that most opcodes use */
    uint8_t  x   = (op >> 8) & 0xF;
    uint8_t  y   = (op >> 4) & 0xF;
    uint8_t  n   = op & 0xF;
    uint8_t  nn  = op & 0xFF;
    uint16_t nnn = op & 0xFFF;

    /* Execute: dispatch on the top nibble */
    switch (op & 0xF000) {
    case 0x0000:
        if (op == 0x00E0) {                    /* CLS */
            memset(c->display, 0, sizeof c->display);
            c->draw_flag = true;
        } else if (op == 0x00EE) {             /* RET */
            if (c->sp == 0) fatal("stack underflow", op);
            c->sp--;
            c->pc = c->stack[c->sp];
        } else {
            fatal("unknown 0x0 opcode", op);
        }
        break;

    case 0x1000:                               /* JP addr */
        c->pc = nnn;
        break;

    case 0x2000:                               /* CALL addr */
        if (c->sp >= 16) fatal("stack overflow", op);
        c->stack[c->sp++] = c->pc;
        c->pc = nnn;
        break;

    case 0x3000:                               /* SE Vx, byte */
        if (c->V[x] == nn) c->pc += 2;
        break;

    case 0x4000:                               /* SNE Vx, byte */
        if (c->V[x] != nn) c->pc += 2;
        break;

    case 0x5000:                               /* SE Vx, Vy */
        if (n != 0) fatal("unknown 5XY opcode", op);
        if (c->V[x] == c->V[y]) c->pc += 2;
        break;

    case 0x6000:                               /* LD Vx, byte */
        c->V[x] = nn;
        break;

    case 0x7000:                               /* ADD Vx, byte (no carry flag) */
        c->V[x] += nn;                         /* uint8_t wraps around on its own */
        break;

    case 0x8000:
        alu(c, op);
        break;

    case 0x9000:                               /* SNE Vx, Vy */
        if (n != 0) fatal("unknown 9XY opcode", op);
        if (c->V[x] != c->V[y]) c->pc += 2;
        break;

    case 0xA000:                               /* LD I, addr */
        c->I = nnn;
        break;

    case 0xB000:                               /* JP V0, addr */
        c->pc = nnn + c->V[0];
        break;

    case 0xC000:                               /* RND Vx, byte */
        c->V[x] = (uint8_t)(rand() & nn);
        break;

    case 0xD000:                               /* DRW Vx, Vy, n */
        draw(c, op);
        break;

    case 0xE000:
        skip_on_key(c, op);
        break;

    case 0xF000:
        misc(c, op);
        break;

    default:
        fatal("unknown opcode", op);
    }
}