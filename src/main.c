#include <SDL.h>
#include <stdio.h>

#include "chip8.h"

#define SCALE            12    /* each CHIP-8 pixel becomes a 12x12 block */
#define CYCLES_PER_FRAME 10    /* ~600 instructions per second at 60 FPS */
#define FRAME_MS         16    /* ~60 FPS */
#define BEEP_HZ          440
#define SAMPLE_RATE      44100

/* Index = CHIP-8 key 0x0..0xF.
   CHIP-8 layout        Keyboard layout
     1 2 3 C              1 2 3 4
     4 5 6 D              Q W E R
     7 8 9 E              A S D F
     A 0 B F              Z X C V */
static const SDL_Keycode keymap[16] = {
    SDLK_x,  /* 0 */
    SDLK_1,  /* 1 */
    SDLK_2,  /* 2 */
    SDLK_3,  /* 3 */
    SDLK_q,  /* 4 */
    SDLK_w,  /* 5 */
    SDLK_e,  /* 6 */
    SDLK_a,  /* 7 */
    SDLK_s,  /* 8 */
    SDLK_d,  /* 9 */
    SDLK_z,  /* A */
    SDLK_c,  /* B */
    SDLK_4,  /* C */
    SDLK_r,  /* D */
    SDLK_f,  /* E */
    SDLK_v,  /* F */
};

/* ---------- sound ---------- */

static SDL_AudioDeviceID audio_dev = 0;
static double phase = 0.0;

/* SDL calls this on its own thread whenever it needs more audio samples.
   It writes a square wave. The device is paused when no beep is needed. */
static void audio_callback(void *userdata, Uint8 *stream, int len) {
    (void)userdata;
    Sint16 *out = (Sint16 *)stream;
    int samples = len / (int)sizeof(Sint16);
    double step = (double)BEEP_HZ / SAMPLE_RATE;

    for (int i = 0; i < samples; i++) {
        out[i] = (phase < 0.5) ? 3000 : -3000;
        phase += step;
        if (phase >= 1.0) phase -= 1.0;
    }
}

static void audio_init(void) {
    SDL_AudioSpec want = {0};
    SDL_AudioSpec have;
    want.freq = SAMPLE_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 512;
    want.callback = audio_callback;

    audio_dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (audio_dev == 0) {
        /* Keep running without sound if no audio device is available */
        fprintf(stderr, "Audio unavailable: %s\n", SDL_GetError());
    }
}

/* ---------- drawing ---------- */

static void render(SDL_Renderer *ren, const Chip8 *chip) {
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
    SDL_RenderClear(ren);

    SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
    for (int y = 0; y < CHIP8_HEIGHT; y++) {
        for (int x = 0; x < CHIP8_WIDTH; x++) {
            if (chip->display[y * CHIP8_WIDTH + x]) {
                SDL_Rect r = { x * SCALE, y * SCALE, SCALE, SCALE };
                SDL_RenderFillRect(ren, &r);
            }
        }
    }
    SDL_RenderPresent(ren);
}

/* ---------- main ---------- */

int main(int argc, char **argv) {
    if (argc != 2) {
        fprintf(stderr, "usage: %s path/to/rom.ch8\n", argv[0]);
        return 1;
    }

    Chip8 chip;
    chip8_init(&chip);
    if (!chip8_load_rom(&chip, argv[1])) {
        return 1;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }

    audio_init();

    SDL_Window *win = SDL_CreateWindow(
        "CHIP-8 Emulator",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        CHIP8_WIDTH * SCALE, CHIP8_HEIGHT * SCALE, 0);
    if (!win) {
        fprintf(stderr, "SDL_CreateWindow failed: %s\n", SDL_GetError());
        SDL_Quit();
        return 1;
    }

    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, 0);
    if (!ren) {
        fprintf(stderr, "SDL_CreateRenderer failed: %s\n", SDL_GetError());
        SDL_DestroyWindow(win);
        SDL_Quit();
        return 1;
    }

    bool running = true;
    bool beeping = false;

    while (running) {
        /* 1. Input */
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) {
                running = false;
            } else if (e.type == SDL_KEYDOWN || e.type == SDL_KEYUP) {
                SDL_Keycode sym = e.key.keysym.sym;
                bool down = (e.type == SDL_KEYDOWN);
                if (sym == SDLK_ESCAPE) running = false;
                for (int k = 0; k < 16; k++) {
                    if (sym == keymap[k]) chip.keys[k] = down;
                }
            }
        }

        /* 2. Run a batch of instructions */
        for (int i = 0; i < CYCLES_PER_FRAME; i++) {
            chip8_cycle(&chip);
        }

        /* 3. Timers tick once per frame (~60 Hz) */
        chip8_tick_timers(&chip);

        /* 4. Sound: play while the sound timer is running */
        bool should_beep = chip.sound_timer > 0;
        if (audio_dev && should_beep != beeping) {
            SDL_PauseAudioDevice(audio_dev, should_beep ? 0 : 1);
            beeping = should_beep;
        }

        /* 5. Draw */
        render(ren, &chip);

        /* 6. Wait for the next frame */
        SDL_Delay(FRAME_MS);
    }

    if (audio_dev) SDL_CloseAudioDevice(audio_dev);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}