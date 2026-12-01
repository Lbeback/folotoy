#include "pb_store.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    pb_score_row_t rows[PB_SCORE_MAX];
    pb_scores_clear(rows);
    pb_score_row_t a = {.score = 100, .diff = 1, .table = 0, .year = 2026, .month = 12, .day = 1};
    pb_score_row_t b = {.score = 300, .diff = 2, .table = 2, .year = 2026, .month = 12, .day = 1};
    assert(pb_scores_insert(rows, &a) >= 0);
    assert(pb_scores_insert(rows, &b) >= 0);
    assert(rows[0].score == 300);
    assert(rows[1].score == 100);
    uint8_t blob[128];
    size_t n = pb_scores_pack(rows, blob, sizeof(blob));
    pb_score_row_t loaded[PB_SCORE_MAX];
    assert(pb_scores_unpack(blob, n, loaded));
    assert(loaded[0].score == 300);

    pb_game_t game;
    pb_game_init_new(&game, PB_DIFF_HARD);
    game.score = 1234;
    game.lives = 2;
    game.sound_on = true;
    pb_game_launch(&game);
    n = pb_run_pack(&game, blob, sizeof(blob));
    pb_game_t again;
    assert(pb_run_unpack(blob, n, &again));
    assert(again.score == 1234);
    assert(again.lives == 2);
    assert(again.sound_on);
    assert(again.diff == PB_DIFF_HARD);
    puts("test_pb_store: PASS");
    return 0;
}
