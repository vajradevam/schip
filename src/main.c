#include "chip8.h"
#include "config.h"
#include "platform_sdl.h"

#include <dirent.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TIMER_HZ 60
#define REWIND_SLOTS 300
#define REWIND_INTERVAL_MS 50
#define SAVE_MAGIC "C8SV2"
#define MAX_MENU_ROMS 256
#define MAX_PATH_LEN 1024

static void print_usage(const char *program)
{
    fprintf(stderr,
            "Usage: %s [options] rom\n"
            "\n"
            "Options:\n"
            "  -s scale                 Window scale factor\n"
            "  -c cycles                CPU cycles per second\n"
            "  --profile name           chip8, schip-modern, schip-legacy, advanced\n"
            "  --fg #RRGGBB             Foreground color\n"
            "  --bg #RRGGBB             Background color\n"
            "  --debug                  Start paused with debugger enabled\n"
            "  --rewind                 Enable rewind buffer\n"
            "  --advanced               Alias for --profile advanced\n"
            "\n"
            "Sidecar config: rom.ch8.toml can set profile, colors, cycles, scale, quirks.\n"
            "\n"
            "Keys:\n"
            "  CHIP-8: 1 2 3 4 / Q W E R / A S D F / Z X C V\n"
            "  Esc: quit, Space: pause, F1: debugger, F10: step, F12: dump\n"
            "  F5: save state, F9: load state, Backspace: rewind one snapshot\n",
            program);
}

static bool parse_options(int argc, char **argv, EmulatorConfig *config, const char **rom_path)
{
    for (int i = 1; i < argc; i++) {
        if (argv[i][0] != '-') {
            *rom_path = argv[i];
        } else if (argv[i][1] == 's' && i + 1 < argc) {
            config->scale = atoi(argv[++i]);
        } else if (argv[i][1] == 'c' && i + 1 < argc) {
            config->cycles_per_second = atoi(argv[++i]);
        } else if (strcmp(argv[i], "--profile") == 0 && i + 1 < argc) {
            if (!config_set_profile(config, argv[++i])) {
                return false;
            }
        } else if (strcmp(argv[i], "--fg") == 0 && i + 1 < argc) {
            if (!config_parse_color(argv[++i], &config->foreground)) {
                return false;
            }
        } else if (strcmp(argv[i], "--bg") == 0 && i + 1 < argc) {
            if (!config_parse_color(argv[++i], &config->background)) {
                return false;
            }
        } else if (strcmp(argv[i], "--debug") == 0) {
            config->debugger = true;
        } else if (strcmp(argv[i], "--rewind") == 0) {
            config->rewind = true;
        } else if (strcmp(argv[i], "--advanced") == 0) {
            config_set_profile(config, "advanced");
        } else {
            return false;
        }
    }
    return true;
}

static bool has_suffix(const char *text, const char *suffix)
{
    size_t text_len = strlen(text);
    size_t suffix_len = strlen(suffix);
    return text_len >= suffix_len && strcmp(text + text_len - suffix_len, suffix) == 0;
}

static unsigned scan_roms(const char *directory, char roms[MAX_MENU_ROMS][MAX_PATH_LEN])
{
    DIR *dir = opendir(directory);
    if (!dir) {
        return 0;
    }

    unsigned count = 0;
    struct dirent *entry;
    while ((entry = readdir(dir)) && count < MAX_MENU_ROMS) {
        if (!has_suffix(entry->d_name, ".ch8")) {
            continue;
        }
        snprintf(roms[count], MAX_PATH_LEN, "%s/%s", directory, entry->d_name);
        count++;
    }
    closedir(dir);

    for (unsigned i = 0; i < count; i++) {
        for (unsigned j = i + 1; j < count; j++) {
            if (strcmp(roms[i], roms[j]) > 0) {
                char temp[MAX_PATH_LEN];
                memcpy(temp, roms[i], sizeof(temp));
                memcpy(roms[i], roms[j], sizeof(temp));
                memcpy(roms[j], temp, sizeof(temp));
            }
        }
    }

    return count;
}

static bool read_line(char *buffer, size_t size)
{
    if (!fgets(buffer, size, stdin)) {
        return false;
    }
    buffer[strcspn(buffer, "\n")] = '\0';
    return true;
}

static int read_int_with_default(const char *prompt, int current)
{
    char input[64];
    printf("%s [%d]: ", prompt, current);
    fflush(stdout);
    if (!read_line(input, sizeof(input)) || input[0] == '\0') {
        return current;
    }
    return atoi(input);
}

static bool read_bool_with_default(const char *prompt, bool current)
{
    char input[64];
    printf("%s [%s]: ", prompt, current ? "y" : "n");
    fflush(stdout);
    if (!read_line(input, sizeof(input)) || input[0] == '\0') {
        return current;
    }
    return input[0] == 'y' || input[0] == 'Y' || input[0] == '1';
}

static void choose_profile(EmulatorConfig *config)
{
    char input[64];
    printf("\nProfile\n");
    printf("  1) chip8\n");
    printf("  2) schip-modern\n");
    printf("  3) schip-legacy\n");
    printf("  4) advanced\n");
    printf("Select profile [%s]: ", config_profile_name(config->profile));
    fflush(stdout);

    if (!read_line(input, sizeof(input)) || input[0] == '\0') {
        return;
    }
    switch (atoi(input)) {
    case 1:
        config_set_profile(config, "chip8");
        break;
    case 2:
        config_set_profile(config, "schip-modern");
        break;
    case 3:
        config_set_profile(config, "schip-legacy");
        break;
    case 4:
        config_set_profile(config, "advanced");
        break;
    default:
        printf("Keeping %s\n", config_profile_name(config->profile));
        break;
    }
}

static void choose_color(const char *prompt, uint32_t *color)
{
    char input[64];
    printf("%s [#%06X]: ", prompt, *color & 0xFFFFFFu);
    fflush(stdout);
    if (!read_line(input, sizeof(input)) || input[0] == '\0') {
        return;
    }
    if (!config_parse_color(input, color)) {
        printf("Invalid color, keeping previous value\n");
    }
}

static bool launcher_menu(EmulatorConfig *config, char *rom_path, size_t rom_path_size)
{
    char roms[MAX_MENU_ROMS][MAX_PATH_LEN];
    unsigned rom_count = scan_roms("roms", roms);
    char input[128];

    printf("CHIP-8 / Super-CHIP Launcher\n");
    printf("============================\n\n");

    if (rom_count > 0) {
        printf("ROMs in ./roms:\n");
        for (unsigned i = 0; i < rom_count; i++) {
            printf("  %2u) %s\n", i + 1, roms[i]);
        }
    } else {
        printf("No .ch8 files found in ./roms.\n");
    }
    printf("   0) Enter path manually\n");
    printf("   q) Quit\n");
    printf("\nSelect ROM: ");
    fflush(stdout);

    if (!read_line(input, sizeof(input))) {
        return false;
    }
    if (strcmp(input, "q") == 0 || strcmp(input, "Q") == 0) {
        return false;
    }

    int selection = atoi(input);
    if (selection > 0 && (unsigned)selection <= rom_count) {
        snprintf(rom_path, rom_path_size, "%s", roms[selection - 1]);
    } else {
        printf("ROM path: ");
        fflush(stdout);
        if (!read_line(rom_path, rom_path_size) || rom_path[0] == '\0') {
            return false;
        }
    }

    char error[128];
    if (!config_load_sidecar(config, rom_path, error, sizeof(error))) {
        printf("Sidecar config error: %s\n", error);
        return false;
    }

    choose_profile(config);
    config->cycles_per_second = read_int_with_default("Cycles per second", config->cycles_per_second);
    config->scale = read_int_with_default("Window scale", config->scale);
    config->rewind = read_bool_with_default("Enable rewind", config->rewind);
    config->debugger = read_bool_with_default("Start in debugger", config->debugger);

    printf("\nDisplay colors\n");
    choose_color("Foreground", &config->foreground);
    choose_color("Background", &config->background);

    printf("\nLaunching %s with profile %s\n\n", rom_path, config_profile_name(config->profile));
    return true;
}

static bool save_state(const char *path, const Chip8 *chip8)
{
    FILE *file = fopen(path, "wb");
    if (!file) {
        return false;
    }

    bool ok = fwrite(SAVE_MAGIC, 1, strlen(SAVE_MAGIC), file) == strlen(SAVE_MAGIC)
        && fwrite(chip8, sizeof(*chip8), 1, file) == 1;
    fclose(file);
    return ok;
}

static bool load_state(const char *path, Chip8 *chip8)
{
    FILE *file = fopen(path, "rb");
    if (!file) {
        return false;
    }

    char magic[sizeof(SAVE_MAGIC) - 1];
    bool ok = fread(magic, 1, sizeof(magic), file) == sizeof(magic)
        && memcmp(magic, SAVE_MAGIC, sizeof(magic)) == 0
        && fread(chip8, sizeof(*chip8), 1, file) == 1;
    fclose(file);
    return ok;
}

static void debugger_dump(const Chip8 *chip8, const EmulatorConfig *config)
{
    printf("profile=%s pc=%03X op=%04X i=%03X sp=%u dt=%u st=%u res=%dx%d%s\n",
           config_profile_name(config->profile),
           chip8->pc,
           chip8->last_opcode,
           chip8->i,
           chip8->sp,
           chip8->delay_timer,
           chip8->sound_timer,
           chip8_display_width(chip8),
           chip8_display_height(chip8),
           chip8->wait_for_key ? " wait-key" : "");
    for (int r = 0; r < 16; r++) {
        printf("V%X=%02X%s", r, chip8->v[r], r == 15 ? "\n" : " ");
    }
    fflush(stdout);
}

int main(int argc, char **argv)
{
    EmulatorConfig config;
    const char *rom_path = NULL;
    char menu_rom_path[MAX_PATH_LEN];
    char error[128];

    config_defaults(&config);
    if (argc == 1) {
        if (!launcher_menu(&config, menu_rom_path, sizeof(menu_rom_path))) {
            return 0;
        }
        rom_path = menu_rom_path;
    } else if (!parse_options(argc, argv, &config, &rom_path) || !rom_path) {
        print_usage(argv[0]);
        return 1;
    }
    if (argc > 1 && !config_load_sidecar(&config, rom_path, error, sizeof(error))) {
        fprintf(stderr, "Config error: %s\n", error);
        return 1;
    }
    if (argc > 1 && !parse_options(argc, argv, &config, &rom_path)) {
        print_usage(argv[0]);
        return 1;
    }
    if (config.scale <= 0 || config.cycles_per_second <= 0) {
        print_usage(argv[0]);
        return 1;
    }

    Chip8 chip8;
    chip8_init(&chip8);
    chip8_set_quirks(&chip8, config.quirks);
    if (!chip8_load_rom(&chip8, rom_path, error, sizeof(error))) {
        fprintf(stderr, "ROM error: %s\n", error);
        return 1;
    }

    Platform *platform = platform_create("CHIP-8", config.scale, config.foreground, config.background);
    if (!platform) {
        fprintf(stderr, "SDL error: could not initialize platform\n");
        return 1;
    }

    bool running = true;
    bool paused = config.debugger;
    bool debugger = config.debugger;
    bool step_once = false;
    unsigned last_cycle = platform_ticks();
    unsigned last_timer = platform_ticks();
    unsigned last_rewind = platform_ticks();
    double cycle_accumulator = 0.0;
    double timer_accumulator = 0.0;
    Chip8 rewind_buffer[REWIND_SLOTS];
    unsigned rewind_head = 0;
    unsigned rewind_count = 0;
    char save_path[1024];

    snprintf(save_path, sizeof(save_path), "%s.sav", rom_path);

    platform_render(platform, &chip8);
    printf("Loaded %s with profile %s at %d cycles/sec\n",
           rom_path, config_profile_name(config.profile), config.cycles_per_second);

    while (running) {
        unsigned now = platform_ticks();
        unsigned elapsed_ms = now - last_cycle;
        last_cycle = now;
        cycle_accumulator += (double)elapsed_ms * config.cycles_per_second / 1000.0;

        unsigned actions = PLATFORM_ACTION_NONE;
        running = platform_process_events(platform, &chip8, &paused, &actions);
        if (actions & PLATFORM_ACTION_DEBUGGER) {
            debugger = !debugger;
            paused = debugger ? true : paused;
            printf("Debugger %s\n", debugger ? "on" : "off");
        }
        if (actions & PLATFORM_ACTION_STEP) {
            step_once = true;
            paused = true;
        }
        if (actions & PLATFORM_ACTION_DUMP) {
            debugger_dump(&chip8, &config);
        }
        if (actions & PLATFORM_ACTION_SAVE) {
            printf("%s state %s\n", save_state(save_path, &chip8) ? "Saved" : "Could not save", save_path);
        }
        if (actions & PLATFORM_ACTION_LOAD) {
            if (load_state(save_path, &chip8)) {
                chip8_set_quirks(&chip8, config.quirks);
                chip8.draw_flag = true;
                printf("Loaded state %s\n", save_path);
            } else {
                printf("Could not load state %s\n", save_path);
            }
        }
        if ((actions & PLATFORM_ACTION_REWIND) && rewind_count > 0) {
            rewind_head = (rewind_head + REWIND_SLOTS - 1) % REWIND_SLOTS;
            chip8 = rewind_buffer[rewind_head];
            chip8_set_quirks(&chip8, config.quirks);
            chip8.draw_flag = true;
            rewind_count--;
        }

        while (running && (!paused || step_once) && cycle_accumulator >= 1.0) {
            if (!chip8_cycle(&chip8, error, sizeof(error))) {
                fprintf(stderr, "Emulation error: %s\n", error);
                running = false;
                break;
            }
            if (debugger) {
                debugger_dump(&chip8, &config);
            }
            if (chip8.halted) {
                running = false;
                break;
            }
            cycle_accumulator -= 1.0;
            if (step_once) {
                step_once = false;
                break;
            }
        }

        now = platform_ticks();
        if (!paused) {
            timer_accumulator += (double)(now - last_timer) * TIMER_HZ / 1000.0;
        }
        last_timer = now;

        while (!paused && timer_accumulator >= 1.0) {
            chip8_tick_timers(&chip8);
            timer_accumulator -= 1.0;
        }

        platform_set_beep(platform, chip8.sound_timer > 0 && !paused);

        if (config.rewind && !paused && now - last_rewind >= REWIND_INTERVAL_MS) {
            rewind_buffer[rewind_head] = chip8;
            rewind_head = (rewind_head + 1) % REWIND_SLOTS;
            if (rewind_count < REWIND_SLOTS) {
                rewind_count++;
            }
            last_rewind = now;
        }

        if (chip8.draw_flag) {
            platform_render(platform, &chip8);
            chip8.draw_flag = false;
        }

        platform_delay(1);
    }

    platform_destroy(platform);
    return 0;
}
