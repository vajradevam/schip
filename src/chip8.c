#include "chip8.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const uint8_t FONTSET[80] = {
    0xF0, 0x90, 0x90, 0x90, 0xF0, 0x20, 0x60, 0x20, 0x20, 0x70,
    0xF0, 0x10, 0xF0, 0x80, 0xF0, 0xF0, 0x10, 0xF0, 0x10, 0xF0,
    0x90, 0x90, 0xF0, 0x10, 0x10, 0xF0, 0x80, 0xF0, 0x10, 0xF0,
    0xF0, 0x80, 0xF0, 0x90, 0xF0, 0xF0, 0x10, 0x20, 0x40, 0x40,
    0xF0, 0x90, 0xF0, 0x90, 0xF0, 0xF0, 0x90, 0xF0, 0x10, 0xF0,
    0xF0, 0x90, 0xF0, 0x90, 0x90, 0xE0, 0x90, 0xE0, 0x90, 0xE0,
    0xF0, 0x80, 0x80, 0x80, 0xF0, 0xE0, 0x90, 0x90, 0x90, 0xE0,
    0xF0, 0x80, 0xF0, 0x80, 0xF0, 0xF0, 0x80, 0xF0, 0x80, 0x80
};

static const uint8_t LARGE_FONTSET[160] = {
    0x3C, 0x66, 0xC3, 0xC3, 0xC3, 0xC3, 0xC3, 0xC3, 0x66, 0x3C,
    0x18, 0x38, 0x78, 0x18, 0x18, 0x18, 0x18, 0x18, 0x18, 0x7E,
    0x3C, 0x66, 0xC3, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0xFF,
    0x3C, 0x66, 0xC3, 0x03, 0x1E, 0x03, 0x03, 0xC3, 0x66, 0x3C,
    0x06, 0x0E, 0x1E, 0x36, 0x66, 0xC6, 0xFF, 0x06, 0x06, 0x06,
    0xFF, 0xC0, 0xC0, 0xFC, 0x06, 0x03, 0x03, 0xC3, 0x66, 0x3C,
    0x3C, 0x66, 0xC0, 0xC0, 0xFC, 0xC6, 0xC3, 0xC3, 0x66, 0x3C,
    0xFF, 0x03, 0x06, 0x0C, 0x18, 0x30, 0x60, 0x60, 0x60, 0x60,
    0x3C, 0x66, 0xC3, 0x66, 0x3C, 0x66, 0xC3, 0xC3, 0x66, 0x3C,
    0x3C, 0x66, 0xC3, 0xC3, 0x63, 0x3F, 0x03, 0x03, 0x66, 0x3C,
    0x18, 0x3C, 0x66, 0xC3, 0xC3, 0xFF, 0xC3, 0xC3, 0xC3, 0xC3,
    0xFC, 0x66, 0x63, 0x66, 0x7C, 0x66, 0x63, 0x63, 0x66, 0xFC,
    0x3C, 0x66, 0xC3, 0xC0, 0xC0, 0xC0, 0xC0, 0xC3, 0x66, 0x3C,
    0xFC, 0x66, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x66, 0xFC,
    0xFF, 0xC0, 0xC0, 0xC0, 0xFC, 0xC0, 0xC0, 0xC0, 0xC0, 0xFF,
    0xFF, 0xC0, 0xC0, 0xC0, 0xFC, 0xC0, 0xC0, 0xC0, 0xC0, 0xC0
};

static void set_error(char *error, size_t error_size, const char *message)
{
    if (error && error_size > 0) {
        snprintf(error, error_size, "%s", message);
    }
}

static uint8_t random_byte(Chip8 *chip8)
{
    chip8->rng_state = chip8->rng_state * 1664525u + 1013904223u;
    return (uint8_t)(chip8->rng_state >> 24);
}

void chip8_init(Chip8 *chip8)
{
    memset(chip8, 0, sizeof(*chip8));
    memcpy(&chip8->memory[0x50], FONTSET, sizeof(FONTSET));
    memcpy(&chip8->memory[0xA0], LARGE_FONTSET, sizeof(LARGE_FONTSET));
    chip8->pc = CHIP8_PROGRAM_START;
    chip8->rng_state = (uint32_t)time(NULL);
    chip8->quirks.draw_wraps = true;
    chip8->quirks.memory_increments_i = true;
}

void chip8_set_quirks(Chip8 *chip8, Chip8Quirks quirks)
{
    chip8->quirks = quirks;
}

int chip8_display_width(const Chip8 *chip8)
{
    return chip8->high_resolution ? CHIP8_SUPER_WIDTH : CHIP8_WIDTH;
}

int chip8_display_height(const Chip8 *chip8)
{
    return chip8->high_resolution ? CHIP8_SUPER_HEIGHT : CHIP8_HEIGHT;
}

static size_t display_index(int x, int y)
{
    return (size_t)y * CHIP8_SUPER_WIDTH + (size_t)x;
}

static void clear_display(Chip8 *chip8)
{
    memset(chip8->display, 0, sizeof(chip8->display));
    chip8->draw_flag = true;
}

static void scroll_down(Chip8 *chip8, int rows)
{
    int width = chip8_display_width(chip8);
    int height = chip8_display_height(chip8);

    if (rows <= 0) {
        return;
    }
    if (rows >= height) {
        clear_display(chip8);
        return;
    }

    for (int y = height - 1; y >= 0; y--) {
        for (int x = 0; x < width; x++) {
            chip8->display[display_index(x, y)] =
                y >= rows ? chip8->display[display_index(x, y - rows)] : 0;
        }
    }
    chip8->draw_flag = true;
}

static void scroll_left(Chip8 *chip8)
{
    int width = chip8_display_width(chip8);
    int height = chip8_display_height(chip8);

    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            chip8->display[display_index(x, y)] =
                x + 4 < width ? chip8->display[display_index(x + 4, y)] : 0;
        }
    }
    chip8->draw_flag = true;
}

static void scroll_right(Chip8 *chip8)
{
    int width = chip8_display_width(chip8);
    int height = chip8_display_height(chip8);

    for (int y = 0; y < height; y++) {
        for (int x = width - 1; x >= 0; x--) {
            chip8->display[display_index(x, y)] =
                x >= 4 ? chip8->display[display_index(x - 4, y)] : 0;
        }
    }
    chip8->draw_flag = true;
}

static void set_resolution(Chip8 *chip8, bool high_resolution)
{
    chip8->high_resolution = high_resolution;
    clear_display(chip8);
}

bool chip8_load_rom(Chip8 *chip8, const char *path, char *error, size_t error_size)
{
    FILE *file = fopen(path, "rb");
    if (!file) {
        set_error(error, error_size, "could not open ROM");
        return false;
    }

    if (fseek(file, 0, SEEK_END) != 0) {
        fclose(file);
        set_error(error, error_size, "could not seek ROM");
        return false;
    }

    long size = ftell(file);
    if (size < 0) {
        fclose(file);
        set_error(error, error_size, "could not read ROM size");
        return false;
    }
    rewind(file);

    if ((size_t)size > CHIP8_MEM_SIZE - CHIP8_PROGRAM_START) {
        fclose(file);
        set_error(error, error_size, "ROM is too large for CHIP-8 memory");
        return false;
    }

    size_t read = fread(&chip8->memory[CHIP8_PROGRAM_START], 1, (size_t)size, file);
    fclose(file);

    if (read != (size_t)size) {
        set_error(error, error_size, "could not read complete ROM");
        return false;
    }

    return true;
}

void chip8_set_key(Chip8 *chip8, uint8_t key, bool pressed)
{
    if (key >= 16) {
        return;
    }

    chip8->keypad[key] = pressed ? 1 : 0;
    if (pressed && chip8->wait_for_key) {
        chip8->v[chip8->wait_register] = key;
        chip8->wait_for_key = false;
    }
}

void chip8_tick_timers(Chip8 *chip8)
{
    if (chip8->delay_timer > 0) {
        chip8->delay_timer--;
    }
    if (chip8->sound_timer > 0) {
        chip8->sound_timer--;
    }
}

static bool push_stack(Chip8 *chip8, uint16_t value, char *error, size_t error_size)
{
    if (chip8->sp >= 16) {
        set_error(error, error_size, "stack overflow");
        return false;
    }
    chip8->stack[chip8->sp++] = value;
    return true;
}

static bool pop_stack(Chip8 *chip8, uint16_t *value, char *error, size_t error_size)
{
    if (chip8->sp == 0) {
        set_error(error, error_size, "stack underflow");
        return false;
    }
    *value = chip8->stack[--chip8->sp];
    return true;
}

bool chip8_cycle(Chip8 *chip8, char *error, size_t error_size)
{
    if (chip8->halted) {
        return true;
    }

    if (chip8->wait_for_key) {
        return true;
    }

    if (chip8->pc > CHIP8_MEM_SIZE - 2) {
        set_error(error, error_size, "program counter out of bounds");
        return false;
    }

    uint16_t opcode = (uint16_t)(chip8->memory[chip8->pc] << 8) | chip8->memory[chip8->pc + 1];
    chip8->last_opcode = opcode;
    chip8->pc += 2;

    uint16_t nnn = opcode & 0x0FFFu;
    uint8_t nn = opcode & 0x00FFu;
    uint8_t n = opcode & 0x000Fu;
    uint8_t x = (opcode >> 8) & 0x0Fu;
    uint8_t y = (opcode >> 4) & 0x0Fu;

    switch (opcode & 0xF000u) {
    case 0x0000:
        if ((opcode & 0xFFF0u) == 0x00C0u) {
            scroll_down(chip8, n);
            break;
        }

        switch (opcode) {
        case 0x00E0:
            clear_display(chip8);
            break;
        case 0x00EE:
            if (!pop_stack(chip8, &chip8->pc, error, error_size)) {
                return false;
            }
            break;
        case 0x00FB:
            scroll_right(chip8);
            break;
        case 0x00FC:
            scroll_left(chip8);
            break;
        case 0x00FD:
            chip8->halted = true;
            break;
        case 0x00FE:
            set_resolution(chip8, false);
            break;
        case 0x00FF:
            set_resolution(chip8, true);
            break;
        default:
            break;
        }
        break;
    case 0x1000:
        chip8->pc = nnn;
        break;
    case 0x2000:
        if (!push_stack(chip8, chip8->pc, error, error_size)) {
            return false;
        }
        chip8->pc = nnn;
        break;
    case 0x3000:
        if (chip8->v[x] == nn) {
            chip8->pc += 2;
        }
        break;
    case 0x4000:
        if (chip8->v[x] != nn) {
            chip8->pc += 2;
        }
        break;
    case 0x5000:
        if (n == 0 && chip8->v[x] == chip8->v[y]) {
            chip8->pc += 2;
        }
        break;
    case 0x6000:
        chip8->v[x] = nn;
        break;
    case 0x7000:
        chip8->v[x] = (uint8_t)(chip8->v[x] + nn);
        break;
    case 0x8000:
        switch (n) {
        case 0x0:
            chip8->v[x] = chip8->v[y];
            break;
        case 0x1:
            chip8->v[x] |= chip8->v[y];
            if (chip8->quirks.logic_resets_vf) {
                chip8->v[0xF] = 0;
            }
            break;
        case 0x2:
            chip8->v[x] &= chip8->v[y];
            if (chip8->quirks.logic_resets_vf) {
                chip8->v[0xF] = 0;
            }
            break;
        case 0x3:
            chip8->v[x] ^= chip8->v[y];
            if (chip8->quirks.logic_resets_vf) {
                chip8->v[0xF] = 0;
            }
            break;
        case 0x4: {
            uint16_t sum = (uint16_t)chip8->v[x] + chip8->v[y];
            chip8->v[0xF] = sum > 0xFF;
            chip8->v[x] = (uint8_t)sum;
            break;
        }
        case 0x5:
            chip8->v[0xF] = chip8->v[x] >= chip8->v[y];
            chip8->v[x] = (uint8_t)(chip8->v[x] - chip8->v[y]);
            break;
        case 0x6: {
            uint8_t value = chip8->quirks.shift_uses_vy ? chip8->v[y] : chip8->v[x];
            chip8->v[0xF] = value & 0x1u;
            chip8->v[x] = (uint8_t)(value >> 1);
            break;
        }
        case 0x7:
            chip8->v[0xF] = chip8->v[y] >= chip8->v[x];
            chip8->v[x] = (uint8_t)(chip8->v[y] - chip8->v[x]);
            break;
        case 0xE: {
            uint8_t value = chip8->quirks.shift_uses_vy ? chip8->v[y] : chip8->v[x];
            chip8->v[0xF] = (value >> 7) & 0x1u;
            chip8->v[x] = (uint8_t)(value << 1);
            break;
        }
        default:
            break;
        }
        break;
    case 0x9000:
        if (n == 0 && chip8->v[x] != chip8->v[y]) {
            chip8->pc += 2;
        }
        break;
    case 0xA000:
        chip8->i = nnn;
        break;
    case 0xB000:
        chip8->pc = (uint16_t)(nnn + chip8->v[chip8->quirks.jump_uses_vx ? x : 0]);
        break;
    case 0xC000:
        chip8->v[x] = random_byte(chip8) & nn;
        break;
    case 0xD000: {
        int width = chip8_display_width(chip8);
        int height = chip8_display_height(chip8);
        int sprite_width = n == 0 ? 16 : 8;
        int sprite_height = n == 0 ? 16 : n;
        int vx = chip8->v[x] % width;
        int vy = chip8->v[y] % height;
        chip8->v[0xF] = 0;

        for (int row = 0; row < sprite_height; row++) {
            int row_addr = chip8->i + row * (sprite_width / 8);
            if (row_addr + (sprite_width / 8) - 1 >= CHIP8_MEM_SIZE) {
                break;
            }

            for (int col = 0; col < sprite_width; col++) {
                uint8_t sprite = chip8->memory[row_addr + col / 8];
                if (sprite & (0x80u >> (col % 8))) {
                    int px = vx + col;
                    int py = vy + row;

                    if (chip8->quirks.draw_wraps) {
                        px %= width;
                        py %= height;
                    } else if (px >= width || py >= height) {
                        continue;
                    }

                    size_t index = display_index(px, py);
                    if (chip8->display[index]) {
                        chip8->v[0xF] = 1;
                    }
                    chip8->display[index] ^= 1;
                }
            }
        }
        chip8->draw_flag = true;
        break;
    }
    case 0xE000:
        switch (nn) {
        case 0x9E:
            if (chip8->keypad[chip8->v[x] & 0x0F]) {
                chip8->pc += 2;
            }
            break;
        case 0xA1:
            if (!chip8->keypad[chip8->v[x] & 0x0F]) {
                chip8->pc += 2;
            }
            break;
        default:
            break;
        }
        break;
    case 0xF000:
        switch (nn) {
        case 0x07:
            chip8->v[x] = chip8->delay_timer;
            break;
        case 0x0A:
            chip8->wait_for_key = true;
            chip8->wait_register = x;
            break;
        case 0x15:
            chip8->delay_timer = chip8->v[x];
            break;
        case 0x18:
            chip8->sound_timer = chip8->v[x];
            break;
        case 0x1E:
            chip8->i = (uint16_t)(chip8->i + chip8->v[x]);
            break;
        case 0x29:
            chip8->i = (uint16_t)(0x50 + (chip8->v[x] & 0x0F) * 5);
            break;
        case 0x30:
            chip8->i = (uint16_t)(0xA0 + (chip8->v[x] & 0x0F) * 10);
            break;
        case 0x33:
            if (chip8->i + 2 >= CHIP8_MEM_SIZE) {
                set_error(error, error_size, "BCD write out of bounds");
                return false;
            }
            chip8->memory[chip8->i] = chip8->v[x] / 100;
            chip8->memory[chip8->i + 1] = (chip8->v[x] / 10) % 10;
            chip8->memory[chip8->i + 2] = chip8->v[x] % 10;
            break;
        case 0x55:
            if (chip8->i + x >= CHIP8_MEM_SIZE) {
                set_error(error, error_size, "register dump out of bounds");
                return false;
            }
            for (uint8_t r = 0; r <= x; r++) {
                chip8->memory[chip8->i + r] = chip8->v[r];
            }
            if (chip8->quirks.memory_increments_i) {
                chip8->i = (uint16_t)(chip8->i + x + 1);
            }
            break;
        case 0x65:
            if (chip8->i + x >= CHIP8_MEM_SIZE) {
                set_error(error, error_size, "register load out of bounds");
                return false;
            }
            for (uint8_t r = 0; r <= x; r++) {
                chip8->v[r] = chip8->memory[chip8->i + r];
            }
            if (chip8->quirks.memory_increments_i) {
                chip8->i = (uint16_t)(chip8->i + x + 1);
            }
            break;
        case 0x75:
            for (uint8_t r = 0; r <= x && r < 8; r++) {
                chip8->rpl[r] = chip8->v[r];
            }
            break;
        case 0x85:
            for (uint8_t r = 0; r <= x && r < 8; r++) {
                chip8->v[r] = chip8->rpl[r];
            }
            break;
        default:
            break;
        }
        break;
    default:
        break;
    }

    return true;
}
