#pragma once

#include "pb_game.h"
#include "pb_store.h"

#include <stdbool.h>

typedef enum {
    PB_SCR_MENU = 0,
    PB_SCR_DIFF,
    PB_SCR_PLAY,
    PB_SCR_SCORES,
    PB_SCR_CLEAR_ASK,
} pb_screen_t;

typedef struct {
    pb_screen_t screen;
    int focus;
    bool confirm_clear;
} pb_ui_state_t;

void pb_ui_init(void);
void pb_ui_show_menu(const pb_ui_state_t *ui, bool has_save, bool sound_on);
void pb_ui_show_diff(const pb_ui_state_t *ui);
void pb_ui_show_scores(const pb_ui_state_t *ui, const pb_score_row_t *rows, bool ask_clear);
void pb_ui_show_play(const pb_game_t *game);
void pb_ui_update_play(const pb_game_t *game);
