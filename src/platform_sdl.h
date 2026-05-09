#ifndef PLATFORM_SDL_H
#define PLATFORM_SDL_H

#include "chip8.h"

#include <stdbool.h>

typedef struct Platform Platform;

typedef enum PlatformAction {
    PLATFORM_ACTION_NONE = 0,
    PLATFORM_ACTION_SAVE = 1 << 0,
    PLATFORM_ACTION_LOAD = 1 << 1,
    PLATFORM_ACTION_REWIND = 1 << 2,
    PLATFORM_ACTION_DEBUGGER = 1 << 3,
    PLATFORM_ACTION_STEP = 1 << 4,
    PLATFORM_ACTION_DUMP = 1 << 5
} PlatformAction;

Platform *platform_create(const char *title, int scale, uint32_t foreground, uint32_t background);
void platform_destroy(Platform *platform);
bool platform_process_events(Platform *platform, Chip8 *chip8, bool *paused, unsigned *actions);
void platform_render(Platform *platform, const Chip8 *chip8);
void platform_set_beep(Platform *platform, bool enabled);
void platform_delay(unsigned ms);
unsigned platform_ticks(void);

#endif
