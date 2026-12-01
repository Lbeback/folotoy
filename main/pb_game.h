#pragma once

#include "pb_physics.h"

#include <stdbool.h>
#include <stdint.h>

#define PB_LIVES_MAX 3
#define PB_TABLE_COUNT 3

typedef enum {
    PB_DIFF_EASY = 0,
    PB_DIFF_NORMAL = 1,
    PB_DIFF_HARD = 2,
} pb_diff_t;

typedef enum {
    PB_PHASE_MENU = 0,
    PB_PHASE_READY,
    PB_PHASE_PLAY,
    PB_PHASE_PAUSE,
    PB_PHASE_PORTAL,
    PB_PHASE_DROP,
    PB_PHASE_DEAD,
    PB_PHASE_CLEAR,
    PB_PHASE_OVER,
} pb_phase_t;

typedef struct {
    pb_world_t world;
    pb_diff_t diff;
    pb_phase_t phase;
    int table;
    int lives;
    int score;
    int objective;
    int objective_need;
    int combo;
    int combo_ticks;
    bool endless;
    bool sound_on;
    bool left_held;
    bool right_held;
    int portal_ticks;
    int drop_ticks;
    char table_name[12];
} pb_game_t;

void pb_game_init_new(pb_game_t *game, pb_diff_t diff);
void pb_game_load_table(pb_game_t *game, int table);
void pb_game_cradle(pb_game_t *game);
void pb_game_set_input(pb_game_t *game, bool left, bool right);
bool pb_game_launch(pb_game_t *game);
void pb_game_toggle_pause(pb_game_t *game);
void pb_game_tick(pb_game_t *game, float dt);
const char *pb_diff_name(pb_diff_t diff);
const char *pb_table_name(int table);
