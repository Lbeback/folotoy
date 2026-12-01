#include "pb_physics.h"

#include <assert.h>
#include <stdio.h>

int main(void) {
    pb_world_t world = {0};
    pb_world_reset_flippers(&world, 10.0f);
    world.gravity = 140.0f;
    world.max_speed = 220.0f;
    pb_world_launch(&world, 180.0f);
    assert(world.ball.vy < 0);
    for (int i = 0; i < 30; i++) {
        pb_world_set_flipper_input(&world, true, false);
        pb_world_step(&world, 0.016f);
    }
    assert(world.ball.y < PB_H);
    world.portal_open = true;
    world.portal = (pb_rect_t){0, 0, 50, 50};
    pb_world_set_ball(&world, 10, 10, 0, 0);
    pb_world_step(&world, 0.016f);
    assert(world.hit_portal);
    pb_world_set_ball(&world, 160, PB_H - 4, 0, 10);
    pb_world_step(&world, 0.05f);
    assert(world.drained);
    puts("test_pb_physics: PASS");
    return 0;
}
