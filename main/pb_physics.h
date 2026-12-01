#pragma once

#include <stdbool.h>
#include <stdint.h>

#define PB_W 320
#define PB_H 240
#define PB_BALL_R 4
#define PB_BUMPER_MAX 6

typedef struct {
    float x, y;
    float vx, vy;
} pb_ball_t;

typedef struct {
    float pivot_x, pivot_y;
    float length;
    float rest_angle;
    float active_angle;
    float angle;
    bool left;
} pb_flipper_t;

typedef struct {
    float x, y, r;
    int score;
    uint8_t cool;
} pb_bumper_t;

typedef struct {
    float x, y, w, h;
} pb_rect_t;

typedef struct {
    pb_ball_t ball;
    pb_flipper_t left;
    pb_flipper_t right;
    pb_bumper_t bumpers[PB_BUMPER_MAX];
    int bumper_count;
    pb_rect_t portal;
    bool portal_open;
    float gravity;
    float max_speed;
    float flipper_width;
    float prev_left_angle;
    float prev_right_angle;
    int last_score;
    bool hit_portal;
    bool drained;
} pb_world_t;

void pb_world_reset_flippers(pb_world_t *world, float flipper_width);
void pb_world_set_ball(pb_world_t *world, float x, float y, float vx, float vy);
void pb_world_launch(pb_world_t *world, float speed);
void pb_world_set_flipper_input(pb_world_t *world, bool left_up, bool right_up);
int pb_world_step(pb_world_t *world, float dt);
bool pb_point_in_rect(float x, float y, const pb_rect_t *rect);
