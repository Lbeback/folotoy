#include "pb_game.h"

#include <stdio.h>
#include <string.h>

const char *pb_diff_name(pb_diff_t diff) {
    if (diff == PB_DIFF_EASY) return "简单";
    if (diff == PB_DIFF_HARD) return "困难";
    return "普通";
}

const char *pb_table_name(int table) {
    if (table == 1) return "轨道";
    if (table == 2) return "核心";
    return "地表";
}

static void apply_diff(pb_game_t *game) {
    float width = 10.0f;
    float gravity = 140.0f;
    float max_speed = 220.0f;
    if (game->diff == PB_DIFF_EASY) {
        width = 14.0f;
        gravity = 120.0f;
        max_speed = 180.0f;
    } else if (game->diff == PB_DIFF_HARD) {
        width = 8.0f;
        gravity = 170.0f;
        max_speed = 280.0f;
    }
    pb_world_reset_flippers(&game->world, width);
    game->world.gravity = gravity;
    game->world.max_speed = max_speed;
}

void pb_game_load_table(pb_game_t *game, int table) {
    if (table < 0) table = 0;
    if (table >= PB_TABLE_COUNT) table = PB_TABLE_COUNT - 1;
    game->table = table;
    snprintf(game->table_name, sizeof(game->table_name), "%s", pb_table_name(table));
    apply_diff(game);
    memset(game->world.bumpers, 0, sizeof(game->world.bumpers));
    game->world.bumper_count = 0;
    game->world.portal_open = false;
    game->objective = 0;

    if (table == 0) {
        game->objective_need = game->diff == PB_DIFF_HARD ? 6 : 4;
        game->world.bumpers[0] = (pb_bumper_t){110, 90, 12, 50, 0};
        game->world.bumpers[1] = (pb_bumper_t){210, 90, 12, 50, 0};
        game->world.bumpers[2] = (pb_bumper_t){160, 130, 14, 80, 0};
        game->world.bumper_count = 3;
        game->world.portal = (pb_rect_t){140, 36, 40, 22};
    } else if (table == 1) {
        game->objective_need = game->diff == PB_DIFF_EASY ? 5 : 7;
        game->world.bumpers[0] = (pb_bumper_t){90, 80, 11, 60, 0};
        game->world.bumpers[1] = (pb_bumper_t){230, 80, 11, 60, 0};
        game->world.bumpers[2] = (pb_bumper_t){160, 100, 13, 90, 0};
        game->world.bumpers[3] = (pb_bumper_t){160, 150, 10, 40, 0};
        game->world.bumper_count = 4;
        game->world.portal = (pb_rect_t){136, 32, 48, 24};
    } else {
        game->objective_need = game->diff == PB_DIFF_HARD ? 9 : 6;
        game->world.bumpers[0] = (pb_bumper_t){100, 70, 10, 70, 0};
        game->world.bumpers[1] = (pb_bumper_t){220, 70, 10, 70, 0};
        game->world.bumpers[2] = (pb_bumper_t){160, 95, 16, 120, 0};
        game->world.bumpers[3] = (pb_bumper_t){120, 145, 11, 50, 0};
        game->world.bumpers[4] = (pb_bumper_t){200, 145, 11, 50, 0};
        game->world.bumper_count = 5;
        game->world.portal = (pb_rect_t){132, 30, 56, 26};
    }
    if (game->diff == PB_DIFF_EASY) {
        game->world.portal.w += 12;
        game->world.portal.x -= 6;
    } else if (game->diff == PB_DIFF_HARD) {
        game->world.portal.w -= 8;
        game->world.portal.x += 4;
    }
}

void pb_game_cradle(pb_game_t *game) {
    pb_world_set_ball(&game->world, PB_W - 28.0f, PB_H - 50.0f, 0, 0);
    game->phase = PB_PHASE_READY;
}

void pb_game_init_new(pb_game_t *game, pb_diff_t diff) {
    memset(game, 0, sizeof(*game));
    game->diff = diff;
    game->lives = PB_LIVES_MAX;
    game->sound_on = false;
    pb_game_load_table(game, 0);
    pb_game_cradle(game);
}

void pb_game_set_input(pb_game_t *game, bool left, bool right) {
    game->left_held = left;
    game->right_held = right;
    if (game->phase == PB_PHASE_PLAY || game->phase == PB_PHASE_READY) {
        pb_world_set_flipper_input(&game->world, left, right);
    }
}

bool pb_game_launch(pb_game_t *game) {
    if (game->phase != PB_PHASE_READY) return false;
    float speed = game->diff == PB_DIFF_HARD ? 210.0f : (game->diff == PB_DIFF_EASY ? 150.0f : 180.0f);
    pb_world_launch(&game->world, speed);
    game->phase = PB_PHASE_PLAY;
    return true;
}

void pb_game_toggle_pause(pb_game_t *game) {
    if (game->phase == PB_PHASE_PLAY) game->phase = PB_PHASE_PAUSE;
    else if (game->phase == PB_PHASE_PAUSE) game->phase = PB_PHASE_PLAY;
}

void pb_game_tick(pb_game_t *game, float dt) {
    if (game->phase == PB_PHASE_PORTAL) {
        if (++game->portal_ticks > 18) {
            game->portal_ticks = 0;
            if (game->table + 1 < PB_TABLE_COUNT) {
                pb_game_load_table(game, game->table + 1);
                pb_game_cradle(game);
            } else {
                game->endless = true;
                game->score += 500;
                pb_game_load_table(game, 2);
                game->world.portal_open = true;
                pb_game_cradle(game);
            }
        }
        return;
    }
    if (game->phase == PB_PHASE_DROP) {
        if (++game->drop_ticks > 18) {
            game->drop_ticks = 0;
            pb_game_load_table(game, game->table - 1);
            pb_game_cradle(game);
        }
        return;
    }
    if (game->phase == PB_PHASE_DEAD) {
        if (++game->drop_ticks > 24) {
            game->drop_ticks = 0;
            if (game->lives <= 0) game->phase = PB_PHASE_OVER;
            else pb_game_cradle(game);
        }
        return;
    }
    if (game->phase == PB_PHASE_CLEAR) {
        if (++game->drop_ticks > 40) {
            game->phase = PB_PHASE_OVER;
        }
        return;
    }
    if (game->phase != PB_PHASE_PLAY) return;

    pb_world_set_flipper_input(&game->world, game->left_held, game->right_held);
    int gained = pb_world_step(&game->world, dt);
    if (gained > 0) {
        if (game->combo_ticks > 0) game->combo++;
        else game->combo = 1;
        game->combo_ticks = 45;
        int mult = game->combo > 3 ? 3 : game->combo;
        game->score += gained * mult * (game->table + 1);
        game->objective += 1;
        if (game->objective >= game->objective_need) {
            game->world.portal_open = true;
        }
    }
    if (game->combo_ticks > 0) game->combo_ticks--;

    if (game->world.hit_portal) {
        game->score += 200 * (game->table + 1);
        if (game->endless) {
            game->score += 100;
            pb_game_cradle(game);
            return;
        }
        if (game->table + 1 >= PB_TABLE_COUNT) {
            game->score += 1000;
            game->phase = PB_PHASE_CLEAR;
            game->drop_ticks = 0;
        } else {
            game->phase = PB_PHASE_PORTAL;
            game->portal_ticks = 0;
        }
        return;
    }

    if (game->world.drained) {
        if (game->table > 0) {
            game->phase = PB_PHASE_DROP;
            game->drop_ticks = 0;
        } else {
            game->lives -= 1;
            game->phase = PB_PHASE_DEAD;
            game->drop_ticks = 0;
        }
    }
}
