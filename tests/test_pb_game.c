#include "pb_game.h"

#include <assert.h>
#include <stdio.h>

int main(void) {
    pb_game_t game;
    pb_game_init_new(&game, PB_DIFF_NORMAL);
    assert(game.lives == 3);
    assert(game.phase == PB_PHASE_READY);
    assert(pb_game_launch(&game));
    assert(game.phase == PB_PHASE_PLAY);
    pb_game_toggle_pause(&game);
    assert(game.phase == PB_PHASE_PAUSE);
    pb_game_toggle_pause(&game);
    assert(game.phase == PB_PHASE_PLAY);
    assert(game.table == 0);
    pb_game_load_table(&game, 1);
    assert(game.table == 1);
    puts("test_pb_game: PASS");
    return 0;
}
