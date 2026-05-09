#ifndef CHIP8_H
#define CHIP8_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define CHIP8_WIDTH 64
#define CHIP8_HEIGHT 32
#define CHIP8_SUPER_WIDTH 128
#define CHIP8_SUPER_HEIGHT 64
#define CHIP8_MEM_SIZE 4096
#define CHIP8_PROGRAM_START 0x200

typedef struct Chip8Quirks {
    bool shift_uses_vy;
    bool memory_increments_i;
    bool draw_wraps;
    bool logic_resets_vf;
    bool jump_uses_vx;
} Chip8Quirks;

typedef struct Chip8 {
    uint8_t memory[CHIP8_MEM_SIZE];
    uint8_t v[16];
    uint16_t i;
    uint16_t pc;
    uint16_t stack[16];
    uint8_t sp;
    uint8_t delay_timer;
    uint8_t sound_timer;
    uint8_t rpl[8];
    uint8_t keypad[16];
    uint8_t display[CHIP8_SUPER_WIDTH * CHIP8_SUPER_HEIGHT];
    bool high_resolution;
    bool draw_flag;
    bool halted;
    bool wait_for_key;
    uint8_t wait_register;
    uint32_t rng_state;
    Chip8Quirks quirks;
    uint16_t last_opcode;
} Chip8;

void chip8_init(Chip8 *chip8);
void chip8_set_quirks(Chip8 *chip8, Chip8Quirks quirks);
int chip8_display_width(const Chip8 *chip8);
int chip8_display_height(const Chip8 *chip8);
bool chip8_load_rom(Chip8 *chip8, const char *path, char *error, size_t error_size);
bool chip8_cycle(Chip8 *chip8, char *error, size_t error_size);
void chip8_tick_timers(Chip8 *chip8);
void chip8_set_key(Chip8 *chip8, uint8_t key, bool pressed);

#endif
