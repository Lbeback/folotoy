#include "pb_ui.h"

#include "lvgl.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

LV_FONT_DECLARE(pb_font_16);

static lv_font_t s_font;
static bool s_font_ok;
static lv_obj_t *s_scr;
static lv_obj_t *s_ball;
static lv_obj_t *s_left;
static lv_obj_t *s_right;
static lv_obj_t *s_portal;
static lv_obj_t *s_bumpers[PB_BUMPER_MAX];
static lv_obj_t *s_hud;
static lv_obj_t *s_banner;
static int s_bumper_n;

static const lv_font_t *font(void) {
    return s_font_ok ? &s_font : &lv_font_montserrat_14;
}

void pb_ui_init(void) {
    s_font = pb_font_16;
    s_font.fallback = &lv_font_montserrat_14;
    s_font_ok = true;
}

static uint32_t table_bg(int table) {
    if (table == 1) return 0x2A1F4D;
    if (table == 2) return 0x4A2318;
    return 0x1A2A3A;
}

static void wipe(void) {
    if (s_scr) {
        lv_obj_delete(s_scr);
        s_scr = NULL;
    }
    s_ball = s_left = s_right = s_portal = s_hud = s_banner = NULL;
    memset(s_bumpers, 0, sizeof(s_bumpers));
    s_bumper_n = 0;
}

static lv_obj_t *label_at(lv_obj_t *parent, int x, int y, int w, const char *text, uint32_t color) {
    lv_obj_t *lab = lv_label_create(parent);
    lv_obj_set_pos(lab, x, y);
    lv_obj_set_width(lab, w);
    lv_obj_set_style_text_font(lab, font(), 0);
    lv_obj_set_style_text_color(lab, lv_color_hex(color), 0);
    lv_label_set_text(lab, text);
    return lab;
}

static void menu_row_y(lv_obj_t *parent, int index, int focus, int y, const char *text) {
    bool on = index == focus;
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_set_pos(row, 40, y);
    lv_obj_set_size(row, 240, 30);
    lv_obj_set_style_radius(row, 6, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(row, lv_color_hex(on ? 0xC45C26 : 0x243040), 0);
    lv_obj_t *lab = lv_label_create(row);
    lv_obj_set_style_text_font(lab, font(), 0);
    lv_obj_set_style_text_color(lab, lv_color_hex(0xF5EBD8), 0);
    lv_label_set_text(lab, text);
    lv_obj_align(lab, LV_ALIGN_LEFT_MID, 10, 0);
}

static void menu_row(lv_obj_t *parent, int index, int focus, const char *text) {
    menu_row_y(parent, index, focus, 52 + index * 34, text);
}

void pb_ui_show_menu(const pb_ui_state_t *ui, bool has_save, bool sound_on) {
    wipe();
    s_scr = lv_obj_create(NULL);
    lv_obj_remove_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(0x121820), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    label_at(s_scr, 40, 16, 240, "太空弹球", 0xF5EBD8);
    int i = 0;
    if (has_save) menu_row(s_scr, i++, ui->focus, "继续游戏");
    menu_row(s_scr, i++, ui->focus, "新开一局");
    menu_row(s_scr, i++, ui->focus, "历史记录");
    char sound[24];
    snprintf(sound, sizeof(sound), "声音  %s", sound_on ? "开" : "关");
    menu_row(s_scr, i++, ui->focus, sound);
    lv_screen_load(s_scr);
}

void pb_ui_show_diff(const pb_ui_state_t *ui) {
    wipe();
    s_scr = lv_obj_create(NULL);
    lv_obj_remove_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(0x121820), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    label_at(s_scr, 40, 16, 240, "选择难度", 0xF5EBD8);
    menu_row(s_scr, 0, ui->focus, "简单");
    menu_row(s_scr, 1, ui->focus, "普通");
    menu_row(s_scr, 2, ui->focus, "困难");
    menu_row(s_scr, 3, ui->focus, "返回");
    lv_screen_load(s_scr);
}

void pb_ui_show_scores(const pb_ui_state_t *ui, const pb_score_row_t *rows, bool ask_clear) {
    wipe();
    s_scr = lv_obj_create(NULL);
    lv_obj_remove_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(0x121820), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);
    label_at(s_scr, 20, 8, 280, ask_clear ? "清空记录？" : "历史记录", 0xF5EBD8);
    if (ask_clear) {
        menu_row_y(s_scr, 0, ui->focus, 80, "确认清空");
        menu_row_y(s_scr, 1, ui->focus, 114, "取消");
    } else {
        for (int i = 0; i < PB_SCORE_MAX; i++) {
            char line[48];
            if (rows[i].score == 0) snprintf(line, sizeof(line), "%d. --", i + 1);
            else {
                snprintf(line, sizeof(line), "%d. %lu %s %s",
                         i + 1, (unsigned long)rows[i].score,
                         pb_diff_name((pb_diff_t)rows[i].diff),
                         pb_table_name(rows[i].table));
            }
            label_at(s_scr, 24, 32 + i * 16, 270, line, 0xD8C8B0);
        }
        menu_row_y(s_scr, 0, ui->focus, 168, "返回");
        menu_row_y(s_scr, 1, ui->focus, 200, "清空记录");
    }
    lv_screen_load(s_scr);
}

static lv_obj_t *circle(lv_obj_t *parent, int x, int y, int d, uint32_t color) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_set_size(o, d, d);
    lv_obj_set_pos(o, x - d / 2, y - d / 2);
    lv_obj_set_style_radius(o, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(o, 0, 0);
    lv_obj_set_style_pad_all(o, 0, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(o, lv_color_hex(color), 0);
    return o;
}

static void place_flipper(lv_obj_t *obj, const pb_flipper_t *f, float width) {
    float tip_x = f->pivot_x + cosf(f->angle) * f->length;
    float tip_y = f->pivot_y + sinf(f->angle) * f->length;
    float mx = (f->pivot_x + tip_x) * 0.5f;
    float my = (f->pivot_y + tip_y) * 0.5f;
    lv_obj_set_size(obj, (int)f->length, (int)width);
    lv_obj_set_style_transform_pivot_x(obj, 0, 0);
    lv_obj_set_style_transform_pivot_y(obj, (int)(width * 0.5f), 0);
    lv_obj_set_pos(obj, (int)f->pivot_x, (int)(f->pivot_y - width * 0.5f));
    int deg = (int)(f->angle * 180.0f / 3.1415926f);
    lv_obj_set_style_transform_rotation(obj, deg * 10, 0); // LVGL uses 0.1 deg
    (void)mx;
    (void)my;
}

void pb_ui_show_play(const pb_game_t *game) {
    wipe();
    s_scr = lv_obj_create(NULL);
    lv_obj_remove_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(table_bg(game->table)), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);

    s_hud = label_at(s_scr, 8, 2, 300, "", 0xF5EBD8);
    s_banner = label_at(s_scr, 90, 100, 140, "", 0xFFE08A);
    lv_obj_add_flag(s_banner, LV_OBJ_FLAG_HIDDEN);

    s_portal = lv_obj_create(s_scr);
    lv_obj_set_style_border_width(s_portal, 0, 0);
    lv_obj_set_style_pad_all(s_portal, 0, 0);
    lv_obj_set_style_radius(s_portal, 4, 0);
    lv_obj_set_style_bg_opa(s_portal, LV_OPA_COVER, 0);

    s_bumper_n = game->world.bumper_count;
    for (int i = 0; i < s_bumper_n; i++) {
        int d = (int)(game->world.bumpers[i].r * 2);
        s_bumpers[i] = circle(s_scr, (int)game->world.bumpers[i].x,
                              (int)game->world.bumpers[i].y, d, 0xE8A23A);
    }

    s_left = lv_obj_create(s_scr);
    s_right = lv_obj_create(s_scr);
    for (int i = 0; i < 2; i++) {
        lv_obj_t *f = i == 0 ? s_left : s_right;
        lv_obj_set_style_border_width(f, 0, 0);
        lv_obj_set_style_pad_all(f, 0, 0);
        lv_obj_set_style_radius(f, 3, 0);
        lv_obj_set_style_bg_opa(f, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(f, lv_color_hex(0xDCE6F0), 0);
    }
    s_ball = circle(s_scr, (int)game->world.ball.x, (int)game->world.ball.y,
                    PB_BALL_R * 2, 0xF4F4F4);
    pb_ui_update_play(game);
    lv_screen_load(s_scr);
}

void pb_ui_update_play(const pb_game_t *game) {
    if (!s_scr || !s_ball) return;
    char hud[64];
    snprintf(hud, sizeof(hud), "%s 分%d 命%d %s",
             game->table_name, game->score, game->lives, pb_diff_name(game->diff));
    lv_label_set_text(s_hud, hud);

    lv_obj_set_pos(s_ball, (int)game->world.ball.x - PB_BALL_R,
                   (int)game->world.ball.y - PB_BALL_R);
    place_flipper(s_left, &game->world.left, game->world.flipper_width);
    place_flipper(s_right, &game->world.right, game->world.flipper_width);

    if (game->world.portal_open) {
        lv_obj_clear_flag(s_portal, LV_OBJ_FLAG_HIDDEN);
        lv_obj_set_pos(s_portal, (int)game->world.portal.x, (int)game->world.portal.y);
        lv_obj_set_size(s_portal, (int)game->world.portal.w, (int)game->world.portal.h);
        lv_obj_set_style_bg_color(s_portal, lv_color_hex(0x4FD1C5), 0);
    } else {
        lv_obj_add_flag(s_portal, LV_OBJ_FLAG_HIDDEN);
    }

    const char *banner = NULL;
    if (game->phase == PB_PHASE_PAUSE) banner = "暂停";
    else if (game->phase == PB_PHASE_PORTAL) banner = "传送";
    else if (game->phase == PB_PHASE_DROP) banner = "掉回下层";
    else if (game->phase == PB_PHASE_DEAD) banner = "掉命";
    else if (game->phase == PB_PHASE_CLEAR) banner = "通关";
    else if (game->phase == PB_PHASE_OVER) banner = "结束";
    else if (game->phase == PB_PHASE_READY) banner = "OK发球";
    if (banner) {
        lv_label_set_text(s_banner, banner);
        lv_obj_clear_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(s_banner, LV_OBJ_FLAG_HIDDEN);
    }
}
