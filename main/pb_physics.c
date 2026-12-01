#include "pb_physics.h"

#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

bool pb_point_in_rect(float x, float y, const pb_rect_t *rect) {
    return x >= rect->x && x <= rect->x + rect->w && y >= rect->y && y <= rect->y + rect->h;
}

static float clampf(float v, float lo, float hi) {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

static float len2(float x, float y) {
    return x * x + y * y;
}

static void norm(float *x, float *y) {
    float l = sqrtf(len2(*x, *y));
    if (l < 0.0001f) {
        *x = 0;
        *y = -1;
        return;
    }
    *x /= l;
    *y /= l;
}

void pb_world_reset_flippers(pb_world_t *world, float flipper_width) {
    world->flipper_width = flipper_width;
    world->left = (pb_flipper_t){
        .pivot_x = 88.0f, .pivot_y = 208.0f, .length = 54.0f,
        .rest_angle = 0.35f, .active_angle = -0.55f, .angle = 0.35f, .left = true,
    };
    world->right = (pb_flipper_t){
        .pivot_x = 232.0f, .pivot_y = 208.0f, .length = 54.0f,
        .rest_angle = (float)M_PI - 0.35f, .active_angle = (float)M_PI + 0.55f,
        .angle = (float)M_PI - 0.35f, .left = false,
    };
    world->prev_left_angle = world->left.angle;
    world->prev_right_angle = world->right.angle;
}

void pb_world_set_ball(pb_world_t *world, float x, float y, float vx, float vy) {
    world->ball.x = x;
    world->ball.y = y;
    world->ball.vx = vx;
    world->ball.vy = vy;
    world->last_score = 0;
    world->hit_portal = false;
    world->drained = false;
}

void pb_world_launch(pb_world_t *world, float speed) {
    world->ball.x = PB_W - 28.0f;
    world->ball.y = PB_H - 70.0f;
    world->ball.vx = -speed * 0.15f;
    world->ball.vy = -speed;
    world->drained = false;
    world->hit_portal = false;
}

void pb_world_set_flipper_input(pb_world_t *world, bool left_up, bool right_up) {
    float target_l = left_up ? world->left.active_angle : world->left.rest_angle;
    float target_r = right_up ? world->right.active_angle : world->right.rest_angle;
    world->left.angle += (target_l - world->left.angle) * 0.45f;
    world->right.angle += (target_r - world->right.angle) * 0.45f;
}

static void flipper_tip(const pb_flipper_t *f, float *tx, float *ty) {
    *tx = f->pivot_x + cosf(f->angle) * f->length;
    *ty = f->pivot_y + sinf(f->angle) * f->length;
}

static bool collide_flipper(pb_ball_t *ball, const pb_flipper_t *f, float width, bool rising) {
    float tip_x, tip_y;
    flipper_tip(f, &tip_x, &tip_y);
    float ax = f->pivot_x, ay = f->pivot_y;
    float bx = tip_x, by = tip_y;
    float abx = bx - ax, aby = by - ay;
    float apx = ball->x - ax, apy = ball->y - ay;
    float ab2 = len2(abx, aby);
    if (ab2 < 0.001f) return false;
    float t = clampf((apx * abx + apy * aby) / ab2, 0.0f, 1.0f);
    float cx = ax + abx * t, cy = ay + aby * t;
    float dx = ball->x - cx, dy = ball->y - cy;
    float dist2 = len2(dx, dy);
    float rad = PB_BALL_R + width * 0.5f;
    if (dist2 > rad * rad) return false;

    float nx = dx, ny = dy;
    norm(&nx, &ny);
    float overlap = rad - sqrtf(dist2);
    ball->x += nx * overlap;
    ball->y += ny * overlap;
    float vn = ball->vx * nx + ball->vy * ny;
    if (vn < 0.0f) {
        ball->vx -= 2.0f * vn * nx;
        ball->vy -= 2.0f * vn * ny;
    }
    if (rising) {
        ball->vx += nx * 55.0f;
        ball->vy += ny * 55.0f - 30.0f;
    }
    return true;
}

static bool collide_bumper(pb_ball_t *ball, pb_bumper_t *b) {
    float dx = ball->x - b->x, dy = ball->y - b->y;
    float rad = PB_BALL_R + b->r;
    float d2 = len2(dx, dy);
    if (d2 > rad * rad || d2 < 0.0001f) return false;
    float d = sqrtf(d2);
    float nx = dx / d, ny = dy / d;
    float overlap = rad - d;
    ball->x += nx * overlap;
    ball->y += ny * overlap;
    float vn = ball->vx * nx + ball->vy * ny;
    if (vn < 0.0f) {
        ball->vx -= 2.2f * vn * nx;
        ball->vy -= 2.2f * vn * ny;
    }
    ball->vx += nx * 40.0f;
    ball->vy += ny * 40.0f;
    return true;
}

static void bounce_walls(pb_ball_t *ball) {
    if (ball->x < PB_BALL_R) {
        ball->x = PB_BALL_R;
        ball->vx = fabsf(ball->vx);
    }
    if (ball->x > PB_W - PB_BALL_R) {
        ball->x = PB_W - PB_BALL_R;
        ball->vx = -fabsf(ball->vx);
    }
    if (ball->y < PB_BALL_R + 18.0f) {
        ball->y = PB_BALL_R + 18.0f;
        ball->vy = fabsf(ball->vy);
    }
}

int pb_world_step(pb_world_t *world, float dt) {
    world->last_score = 0;
    world->hit_portal = false;
    if (world->drained) return 0;

    pb_ball_t *ball = &world->ball;
    ball->vy += world->gravity * dt;
    ball->x += ball->vx * dt;
    ball->y += ball->vy * dt;

    float speed = sqrtf(len2(ball->vx, ball->vy));
    if (speed > world->max_speed) {
        ball->vx *= world->max_speed / speed;
        ball->vy *= world->max_speed / speed;
    }

    bounce_walls(ball);

    bool rise_l = world->left.angle < world->prev_left_angle - 0.02f;
    bool rise_r = world->right.angle > world->prev_right_angle + 0.02f;
    world->prev_left_angle = world->left.angle;
    world->prev_right_angle = world->right.angle;

    collide_flipper(ball, &world->left, world->flipper_width, rise_l);
    collide_flipper(ball, &world->right, world->flipper_width, rise_r);

    for (int i = 0; i < world->bumper_count; i++) {
        if (world->bumpers[i].cool > 0) {
            world->bumpers[i].cool--;
            continue;
        }
        if (collide_bumper(ball, &world->bumpers[i])) {
            world->bumpers[i].cool = 8;
            world->last_score += world->bumpers[i].score;
        }
    }

    if (world->portal_open && pb_point_in_rect(ball->x, ball->y, &world->portal)) {
        world->hit_portal = true;
    }

    // Drain: between flippers near the bottom.
    if (ball->y > PB_H - 8.0f && ball->x > 120.0f && ball->x < 200.0f) {
        world->drained = true;
    }
    return world->last_score;
}
