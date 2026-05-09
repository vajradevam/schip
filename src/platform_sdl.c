#include "platform_sdl.h"

#include <SDL.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>

#define AUDIO_FREQ 44100
#define TWO_PI 6.28318530717958647692

struct Platform {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    SDL_AudioDeviceID audio;
    uint32_t pixels[CHIP8_SUPER_WIDTH * CHIP8_SUPER_HEIGHT];
    uint32_t foreground;
    uint32_t background;
    bool beep;
    double phase;
};

static int key_to_chip8(SDL_Keycode key)
{
    switch (key) {
    case SDLK_x: return 0x0;
    case SDLK_1: return 0x1;
    case SDLK_2: return 0x2;
    case SDLK_3: return 0x3;
    case SDLK_q: return 0x4;
    case SDLK_w: return 0x5;
    case SDLK_e: return 0x6;
    case SDLK_a: return 0x7;
    case SDLK_s: return 0x8;
    case SDLK_d: return 0x9;
    case SDLK_z: return 0xA;
    case SDLK_c: return 0xB;
    case SDLK_4: return 0xC;
    case SDLK_r: return 0xD;
    case SDLK_f: return 0xE;
    case SDLK_v: return 0xF;
    default: return -1;
    }
}

static void audio_callback(void *userdata, uint8_t *stream, int len)
{
    Platform *platform = userdata;
    int16_t *samples = (int16_t *)stream;
    int sample_count = len / (int)sizeof(int16_t);
    const double step = TWO_PI * 440.0 / AUDIO_FREQ;

    for (int i = 0; i < sample_count; i++) {
        if (platform->beep) {
            samples[i] = (int16_t)(sin(platform->phase) * 2800.0);
            platform->phase += step;
            if (platform->phase >= TWO_PI) {
                platform->phase -= TWO_PI;
            }
        } else {
            samples[i] = 0;
        }
    }
}

Platform *platform_create(const char *title, int scale, uint32_t foreground, uint32_t background)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0) {
        return NULL;
    }

    Platform *platform = calloc(1, sizeof(*platform));
    if (!platform) {
        SDL_Quit();
        return NULL;
    }
    platform->foreground = foreground;
    platform->background = background;

    platform->window = SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                        CHIP8_SUPER_WIDTH * scale, CHIP8_SUPER_HEIGHT * scale,
                                        SDL_WINDOW_SHOWN);
    if (!platform->window) {
        platform_destroy(platform);
        return NULL;
    }

    platform->renderer = SDL_CreateRenderer(platform->window, -1, SDL_RENDERER_ACCELERATED);
    if (!platform->renderer) {
        platform_destroy(platform);
        return NULL;
    }

    platform->texture = SDL_CreateTexture(platform->renderer, SDL_PIXELFORMAT_ARGB8888,
                                          SDL_TEXTUREACCESS_STREAMING,
                                          CHIP8_SUPER_WIDTH, CHIP8_SUPER_HEIGHT);
    if (!platform->texture) {
        platform_destroy(platform);
        return NULL;
    }

    SDL_AudioSpec want;
    SDL_zero(want);
    want.freq = AUDIO_FREQ;
    want.format = AUDIO_S16SYS;
    want.channels = 1;
    want.samples = 1024;
    want.callback = audio_callback;
    want.userdata = platform;
    platform->audio = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (platform->audio) {
        SDL_PauseAudioDevice(platform->audio, 0);
    }

    SDL_RenderSetLogicalSize(platform->renderer, CHIP8_SUPER_WIDTH, CHIP8_SUPER_HEIGHT);
    return platform;
}

void platform_destroy(Platform *platform)
{
    if (!platform) {
        return;
    }
    if (platform->audio) {
        SDL_CloseAudioDevice(platform->audio);
    }
    if (platform->texture) {
        SDL_DestroyTexture(platform->texture);
    }
    if (platform->renderer) {
        SDL_DestroyRenderer(platform->renderer);
    }
    if (platform->window) {
        SDL_DestroyWindow(platform->window);
    }
    free(platform);
    SDL_Quit();
}

bool platform_process_events(Platform *platform, Chip8 *chip8, bool *paused, unsigned *actions)
{
    (void)platform;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) {
            return false;
        }
        if (event.type == SDL_KEYDOWN || event.type == SDL_KEYUP) {
            bool pressed = event.type == SDL_KEYDOWN;
            SDL_Keycode key = event.key.keysym.sym;

            if (pressed && key == SDLK_ESCAPE) {
                return false;
            }
            if (pressed && key == SDLK_SPACE) {
                *paused = !*paused;
            }
            if (pressed && key == SDLK_F5) {
                *actions |= PLATFORM_ACTION_SAVE;
            }
            if (pressed && key == SDLK_F9) {
                *actions |= PLATFORM_ACTION_LOAD;
            }
            if (pressed && key == SDLK_BACKSPACE) {
                *actions |= PLATFORM_ACTION_REWIND;
            }
            if (pressed && key == SDLK_F1) {
                *actions |= PLATFORM_ACTION_DEBUGGER;
            }
            if (pressed && key == SDLK_F10) {
                *actions |= PLATFORM_ACTION_STEP;
            }
            if (pressed && key == SDLK_F12) {
                *actions |= PLATFORM_ACTION_DUMP;
            }

            int chip_key = key_to_chip8(key);
            if (chip_key >= 0) {
                chip8_set_key(chip8, (uint8_t)chip_key, pressed);
            }
        }
    }
    return true;
}

void platform_render(Platform *platform, const Chip8 *chip8)
{
    for (int y = 0; y < CHIP8_SUPER_HEIGHT; y++) {
        for (int x = 0; x < CHIP8_SUPER_WIDTH; x++) {
            size_t pixel_index = (size_t)y * CHIP8_SUPER_WIDTH + (size_t)x;
            uint8_t lit;

            if (chip8->high_resolution) {
                lit = chip8->display[pixel_index];
            } else {
                int low_x = x / 2;
                int low_y = y / 2;
                lit = chip8->display[(size_t)low_y * CHIP8_SUPER_WIDTH + (size_t)low_x];
            }

            platform->pixels[pixel_index] = lit ? platform->foreground : platform->background;
        }
    }

    SDL_UpdateTexture(platform->texture, NULL, platform->pixels,
                      CHIP8_SUPER_WIDTH * (int)sizeof(uint32_t));
    SDL_RenderClear(platform->renderer);
    SDL_RenderCopy(platform->renderer, platform->texture, NULL, NULL);
    SDL_RenderPresent(platform->renderer);
}

void platform_set_beep(Platform *platform, bool enabled)
{
    if (platform->audio) {
        SDL_LockAudioDevice(platform->audio);
    }
    platform->beep = enabled;
    if (platform->audio) {
        SDL_UnlockAudioDevice(platform->audio);
    }
}

void platform_delay(unsigned ms)
{
    SDL_Delay(ms);
}

unsigned platform_ticks(void)
{
    return SDL_GetTicks();
}
