#include "config.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void set_error(char *error, size_t error_size, const char *message)
{
    if (error && error_size > 0) {
        snprintf(error, error_size, "%s", message);
    }
}

static char *trim(char *text)
{
    while (isspace((unsigned char)*text)) {
        text++;
    }

    char *end = text + strlen(text);
    while (end > text && isspace((unsigned char)end[-1])) {
        *--end = '\0';
    }

    if (*text == '"' && end > text + 1 && end[-1] == '"') {
        text++;
        *--end = '\0';
    }
    return text;
}

void config_defaults(EmulatorConfig *config)
{
    memset(config, 0, sizeof(*config));
    config->scale = 8;
    config->cycles_per_second = 700;
    config->foreground = 0xFFFFFFFFu;
    config->background = 0xFF101820u;
    config_set_profile(config, "schip-modern");
}

bool config_set_profile(EmulatorConfig *config, const char *profile)
{
    if (strcmp(profile, "chip8") == 0) {
        config->profile = PROFILE_CHIP8;
        config->quirks.shift_uses_vy = false;
        config->quirks.memory_increments_i = true;
        config->quirks.draw_wraps = true;
        config->quirks.logic_resets_vf = false;
        config->quirks.jump_uses_vx = false;
        config->advanced = false;
        return true;
    }
    if (strcmp(profile, "schip-modern") == 0 || strcmp(profile, "schip") == 0) {
        config->profile = PROFILE_SCHIP_MODERN;
        config->quirks.shift_uses_vy = false;
        config->quirks.memory_increments_i = false;
        config->quirks.draw_wraps = false;
        config->quirks.logic_resets_vf = false;
        config->quirks.jump_uses_vx = false;
        config->advanced = false;
        return true;
    }
    if (strcmp(profile, "schip-legacy") == 0) {
        config->profile = PROFILE_SCHIP_LEGACY;
        config->quirks.shift_uses_vy = true;
        config->quirks.memory_increments_i = true;
        config->quirks.draw_wraps = false;
        config->quirks.logic_resets_vf = false;
        config->quirks.jump_uses_vx = false;
        config->advanced = false;
        return true;
    }
    if (strcmp(profile, "advanced") == 0 || strcmp(profile, "superchip-advanced") == 0) {
        config->profile = PROFILE_ADVANCED;
        config_set_profile(config, "schip-modern");
        config->profile = PROFILE_ADVANCED;
        config->advanced = true;
        return true;
    }

    return false;
}

bool config_parse_color(const char *text, uint32_t *color)
{
    if (*text == '#') {
        text++;
    }
    if (strlen(text) != 6) {
        return false;
    }

    char *end = NULL;
    unsigned long rgb = strtoul(text, &end, 16);
    if (!end || *end != '\0' || rgb > 0xFFFFFFul) {
        return false;
    }

    *color = 0xFF000000u | (uint32_t)rgb;
    return true;
}

static bool parse_bool(const char *text, bool *value)
{
    if (strcmp(text, "true") == 0 || strcmp(text, "1") == 0 || strcmp(text, "yes") == 0) {
        *value = true;
        return true;
    }
    if (strcmp(text, "false") == 0 || strcmp(text, "0") == 0 || strcmp(text, "no") == 0) {
        *value = false;
        return true;
    }
    return false;
}

bool config_load_sidecar(EmulatorConfig *config, const char *rom_path, char *error, size_t error_size)
{
    char path[1024];
    int written = snprintf(path, sizeof(path), "%s.toml", rom_path);
    if (written < 0 || (size_t)written >= sizeof(path)) {
        set_error(error, error_size, "sidecar path is too long");
        return false;
    }

    FILE *file = fopen(path, "r");
    if (!file) {
        return true;
    }

    char line[256];
    unsigned line_number = 0;
    while (fgets(line, sizeof(line), file)) {
        line_number++;
        char *key = trim(line);
        if (*key == '\0' || *key == '#') {
            continue;
        }

        char *equals = strchr(key, '=');
        if (!equals) {
            fclose(file);
            snprintf(error, error_size, "invalid sidecar line %u", line_number);
            return false;
        }

        *equals = '\0';
        char *value = trim(equals + 1);
        key = trim(key);

        if (strcmp(key, "profile") == 0) {
            if (!config_set_profile(config, value)) {
                fclose(file);
                snprintf(error, error_size, "invalid sidecar profile '%s'", value);
                return false;
            }
        } else if (strcmp(key, "cycles_per_second") == 0) {
            config->cycles_per_second = atoi(value);
        } else if (strcmp(key, "scale") == 0) {
            config->scale = atoi(value);
        } else if (strcmp(key, "foreground") == 0) {
            if (!config_parse_color(value, &config->foreground)) {
                fclose(file);
                snprintf(error, error_size, "invalid foreground color '%s'", value);
                return false;
            }
        } else if (strcmp(key, "background") == 0) {
            if (!config_parse_color(value, &config->background)) {
                fclose(file);
                snprintf(error, error_size, "invalid background color '%s'", value);
                return false;
            }
        } else if (strcmp(key, "debugger") == 0) {
            if (!parse_bool(value, &config->debugger)) {
                fclose(file);
                snprintf(error, error_size, "invalid debugger value '%s'", value);
                return false;
            }
        } else if (strcmp(key, "rewind") == 0) {
            if (!parse_bool(value, &config->rewind)) {
                fclose(file);
                snprintf(error, error_size, "invalid rewind value '%s'", value);
                return false;
            }
        } else if (strcmp(key, "quirk_shift_uses_vy") == 0) {
            parse_bool(value, &config->quirks.shift_uses_vy);
        } else if (strcmp(key, "quirk_memory_increments_i") == 0) {
            parse_bool(value, &config->quirks.memory_increments_i);
        } else if (strcmp(key, "quirk_draw_wraps") == 0) {
            parse_bool(value, &config->quirks.draw_wraps);
        } else if (strcmp(key, "quirk_logic_resets_vf") == 0) {
            parse_bool(value, &config->quirks.logic_resets_vf);
        } else if (strcmp(key, "quirk_jump_uses_vx") == 0) {
            parse_bool(value, &config->quirks.jump_uses_vx);
        }
    }

    fclose(file);
    return true;
}

const char *config_profile_name(EmulatorProfile profile)
{
    switch (profile) {
    case PROFILE_CHIP8:
        return "chip8";
    case PROFILE_SCHIP_MODERN:
        return "schip-modern";
    case PROFILE_SCHIP_LEGACY:
        return "schip-legacy";
    case PROFILE_ADVANCED:
        return "advanced";
    }
    return "unknown";
}
