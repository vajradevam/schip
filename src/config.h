#ifndef CONFIG_H
#define CONFIG_H

#include "chip8.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum EmulatorProfile {
    PROFILE_CHIP8,
    PROFILE_SCHIP_MODERN,
    PROFILE_SCHIP_LEGACY,
    PROFILE_ADVANCED
} EmulatorProfile;

typedef struct EmulatorConfig {
    EmulatorProfile profile;
    Chip8Quirks quirks;
    int scale;
    int cycles_per_second;
    uint32_t foreground;
    uint32_t background;
    bool debugger;
    bool rewind;
    bool advanced;
} EmulatorConfig;

void config_defaults(EmulatorConfig *config);
bool config_set_profile(EmulatorConfig *config, const char *profile);
bool config_parse_color(const char *text, uint32_t *color);
bool config_load_sidecar(EmulatorConfig *config, const char *rom_path, char *error, size_t error_size);
const char *config_profile_name(EmulatorProfile profile);

#endif
