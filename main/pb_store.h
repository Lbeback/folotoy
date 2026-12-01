#pragma once

#include "pb_game.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PB_SCORE_MAX 8

typedef struct {
    uint32_t score;
    uint8_t diff;
    uint8_t table;
    uint16_t year;
    uint8_t month;
    uint8_t day;
} pb_score_row_t;

size_t pb_scores_pack(const pb_score_row_t *rows, uint8_t *out, size_t cap);
bool pb_scores_unpack(const uint8_t *in, size_t len, pb_score_row_t *rows);
int pb_scores_insert(pb_score_row_t *rows, const pb_score_row_t *item);
void pb_scores_clear(pb_score_row_t *rows);

size_t pb_run_pack(const pb_game_t *game, uint8_t *out, size_t cap);
bool pb_run_unpack(const uint8_t *in, size_t len, pb_game_t *game);
