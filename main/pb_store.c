#include "pb_store.h"

#include <string.h>

#define PB_SCORE_VER 1
#define PB_RUN_VER 1

static int cmp_row(const pb_score_row_t *a, const pb_score_row_t *b) {
    if (a->score != b->score) return a->score > b->score ? -1 : 1;
    if (a->table != b->table) return a->table > b->table ? -1 : 1;
    if (a->diff != b->diff) return a->diff > b->diff ? -1 : 1;
    return 0;
}

void pb_scores_clear(pb_score_row_t *rows) {
    memset(rows, 0, sizeof(pb_score_row_t) * PB_SCORE_MAX);
}

size_t pb_scores_pack(const pb_score_row_t *rows, uint8_t *out, size_t cap) {
    size_t need = 2 + PB_SCORE_MAX * 10;
    if (!rows || !out || cap < need) return 0;
    out[0] = PB_SCORE_VER;
    out[1] = PB_SCORE_MAX;
    size_t o = 2;
    for (int i = 0; i < PB_SCORE_MAX; i++) {
        out[o++] = (uint8_t)(rows[i].score & 0xff);
        out[o++] = (uint8_t)((rows[i].score >> 8) & 0xff);
        out[o++] = (uint8_t)((rows[i].score >> 16) & 0xff);
        out[o++] = (uint8_t)((rows[i].score >> 24) & 0xff);
        out[o++] = rows[i].diff;
        out[o++] = rows[i].table;
        out[o++] = (uint8_t)(rows[i].year & 0xff);
        out[o++] = (uint8_t)((rows[i].year >> 8) & 0xff);
        out[o++] = rows[i].month;
        out[o++] = rows[i].day;
    }
    return o;
}

bool pb_scores_unpack(const uint8_t *in, size_t len, pb_score_row_t *rows) {
    if (!in || !rows || len < 2 || in[0] != PB_SCORE_VER || in[1] != PB_SCORE_MAX) return false;
    if (len < 2 + PB_SCORE_MAX * 10) return false;
    pb_scores_clear(rows);
    size_t o = 2;
    for (int i = 0; i < PB_SCORE_MAX; i++) {
        rows[i].score = (uint32_t)in[o] | ((uint32_t)in[o + 1] << 8) |
                        ((uint32_t)in[o + 2] << 16) | ((uint32_t)in[o + 3] << 24);
        o += 4;
        rows[i].diff = in[o++];
        rows[i].table = in[o++];
        rows[i].year = (uint16_t)in[o] | ((uint16_t)in[o + 1] << 8);
        o += 2;
        rows[i].month = in[o++];
        rows[i].day = in[o++];
    }
    return true;
}

int pb_scores_insert(pb_score_row_t *rows, const pb_score_row_t *item) {
    if (!rows || !item || item->score == 0) return -1;
    pb_score_row_t tmp[PB_SCORE_MAX + 1];
    memcpy(tmp, rows, sizeof(pb_score_row_t) * PB_SCORE_MAX);
    tmp[PB_SCORE_MAX] = *item;
    for (int i = 0; i < PB_SCORE_MAX; i++) {
        for (int j = i + 1; j < PB_SCORE_MAX + 1; j++) {
            if (cmp_row(&tmp[i], &tmp[j]) > 0) {
                pb_score_row_t swap = tmp[i];
                tmp[i] = tmp[j];
                tmp[j] = swap;
            }
        }
    }
    memcpy(rows, tmp, sizeof(pb_score_row_t) * PB_SCORE_MAX);
    for (int i = 0; i < PB_SCORE_MAX; i++) {
        if (rows[i].score == item->score && rows[i].diff == item->diff &&
            rows[i].table == item->table && rows[i].year == item->year &&
            rows[i].month == item->month && rows[i].day == item->day) {
            return i;
        }
    }
    return -1;
}

size_t pb_run_pack(const pb_game_t *game, uint8_t *out, size_t cap) {
    if (!game || !out || cap < 64) return 0;
    memset(out, 0, 64);
    out[0] = PB_RUN_VER;
    out[1] = (uint8_t)game->diff;
    out[2] = (uint8_t)game->phase;
    out[3] = (uint8_t)game->table;
    out[4] = (uint8_t)game->lives;
    out[5] = game->sound_on ? 1 : 0;
    out[6] = game->endless ? 1 : 0;
    uint32_t score = (uint32_t)game->score;
    out[7] = (uint8_t)(score & 0xff);
    out[8] = (uint8_t)((score >> 8) & 0xff);
    out[9] = (uint8_t)((score >> 16) & 0xff);
    out[10] = (uint8_t)((score >> 24) & 0xff);
    out[11] = (uint8_t)game->objective;
    out[12] = (uint8_t)game->objective_need;
    memcpy(out + 16, &game->world.ball, sizeof(pb_ball_t));
    out[16 + sizeof(pb_ball_t)] = game->world.portal_open ? 1 : 0;
    return 64;
}

bool pb_run_unpack(const uint8_t *in, size_t len, pb_game_t *game) {
    if (!in || !game || len < 64 || in[0] != PB_RUN_VER) return false;
    pb_diff_t diff = (pb_diff_t)in[1];
    int table = in[3];
    pb_game_init_new(game, diff);
    pb_game_load_table(game, table);
    game->phase = (pb_phase_t)in[2];
    game->lives = in[4];
    game->sound_on = in[5] != 0;
    game->endless = in[6] != 0;
    game->score = (int)((uint32_t)in[7] | ((uint32_t)in[8] << 8) |
                        ((uint32_t)in[9] << 16) | ((uint32_t)in[10] << 24));
    game->objective = in[11];
    game->objective_need = in[12];
    memcpy(&game->world.ball, in + 16, sizeof(pb_ball_t));
    game->world.portal_open = in[16 + sizeof(pb_ball_t)] != 0;
    if (game->objective >= game->objective_need) game->world.portal_open = true;
    if (game->phase != PB_PHASE_PLAY && game->phase != PB_PHASE_PAUSE &&
        game->phase != PB_PHASE_READY) {
        pb_game_cradle(game);
    }
    return true;
}
