#include "pb_app.h"

#include "bsp_audio.h"
#include "bsp_battery.h"
#include "bsp_button.h"
#include "bsp_display.h"
#include "bsp_i2c.h"
#include "bsp_pins.h"
#include "key_guard.h"
#include "pb_audio.h"
#include "pb_game.h"
#include "pb_store.h"
#include "pb_ui.h"

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "nvs.h"
#include "nvs_flash.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

static const char *TAG = "pb";

#define KEY_GUARD_MAX_US (10LL * 1000 * 1000)
#define IDLE_US (90LL * 1000 * 1000)

typedef struct {
    bsp_btn_t btn;
    bsp_btn_ev_t event;
} input_event_t;

static pb_game_t s_game;
static pb_ui_state_t s_ui;
static pb_score_row_t s_scores[PB_SCORE_MAX];
static bool s_has_save;
static bool s_sound_on;
static bool s_left;
static bool s_right;
static bool s_swallow;
static int64_t s_idle_us;
static int s_prev_score;
static pb_phase_t s_prev_phase;
static QueueHandle_t s_q;
static volatile bool s_ready;
static key_guard_t s_guard;

static void save_scores(void);
static void save_run(void);
static void show_current(void);

static int menu_count(void) {
    if (s_ui.screen == PB_SCR_DIFF) return 4;
    if (s_ui.screen == PB_SCR_SCORES) return 2;
    if (s_ui.screen == PB_SCR_CLEAR_ASK) return 2;
    return s_has_save ? 4 : 3;
}

static void clamp_focus(void) {
    int n = menu_count();
    if (s_ui.focus < 0) s_ui.focus = 0;
    if (s_ui.focus >= n) s_ui.focus = n - 1;
}

static void load_nvs(void) {
    nvs_handle_t h;
    if (nvs_open("pinball", NVS_READONLY, &h) != ESP_OK) return;
    uint8_t blob[128];
    size_t len = sizeof(blob);
    if (nvs_get_blob(h, "scores", blob, &len) == ESP_OK) {
        pb_scores_unpack(blob, len, s_scores);
    }
    uint8_t sound = 0;
    if (nvs_get_u8(h, "sound", &sound) == ESP_OK) s_sound_on = sound != 0;
    len = sizeof(blob);
    if (nvs_get_blob(h, "run", blob, &len) == ESP_OK) {
        if (pb_run_unpack(blob, len, &s_game)) {
            s_has_save = true;
            s_sound_on = s_game.sound_on;
        }
    }
    nvs_close(h);
}

static void save_scores(void) {
    nvs_handle_t h;
    if (nvs_open("pinball", NVS_READWRITE, &h) != ESP_OK) return;
    uint8_t blob[128];
    size_t n = pb_scores_pack(s_scores, blob, sizeof(blob));
    if (n) nvs_set_blob(h, "scores", blob, n);
    nvs_set_u8(h, "sound", s_sound_on ? 1 : 0);
    nvs_commit(h);
    nvs_close(h);
}

static void save_run(void) {
    nvs_handle_t h;
    if (nvs_open("pinball", NVS_READWRITE, &h) != ESP_OK) return;
    s_game.sound_on = s_sound_on;
    uint8_t blob[128];
    size_t n = pb_run_pack(&s_game, blob, sizeof(blob));
    if (n) nvs_set_blob(h, "run", blob, n);
    nvs_set_u8(h, "sound", s_sound_on ? 1 : 0);
    nvs_commit(h);
    nvs_close(h);
    s_has_save = true;
}

static void clear_run(void) {
    nvs_handle_t h;
    if (nvs_open("pinball", NVS_READWRITE, &h) == ESP_OK) {
        nvs_erase_key(h, "run");
        nvs_commit(h);
        nvs_close(h);
    }
    s_has_save = false;
}

static void record_score_if_needed(void) {
    if (s_game.score <= 0) return;
    pb_score_row_t row = {0};
    row.score = (uint32_t)s_game.score;
    row.diff = (uint8_t)s_game.diff;
    row.table = (uint8_t)s_game.table;
    time_t now = time(NULL);
    struct tm tm_now;
    localtime_r(&now, &tm_now);
    if (tm_now.tm_year + 1900 >= 2024) {
        row.year = (uint16_t)(tm_now.tm_year + 1900);
        row.month = (uint8_t)(tm_now.tm_mon + 1);
        row.day = (uint8_t)tm_now.tm_mday;
    }
    pb_scores_insert(s_scores, &row);
    save_scores();
}

static void show_current(void) {
    clamp_focus();
    if (!bsp_lvgl_lock(500)) return;
    if (s_ui.screen == PB_SCR_MENU) pb_ui_show_menu(&s_ui, s_has_save, s_sound_on);
    else if (s_ui.screen == PB_SCR_DIFF) pb_ui_show_diff(&s_ui);
    else if (s_ui.screen == PB_SCR_SCORES || s_ui.screen == PB_SCR_CLEAR_ASK) {
        pb_ui_show_scores(&s_ui, s_scores, s_ui.screen == PB_SCR_CLEAR_ASK);
    } else pb_ui_show_play(&s_game);
    bsp_lvgl_unlock();
}

static void enter_play(void) {
    s_ui.screen = PB_SCR_PLAY;
    s_prev_score = s_game.score;
    s_prev_phase = s_game.phase;
    pb_audio_set_enabled(s_sound_on);
    show_current();
    save_run();
}

static void activate_menu(void) {
    if (s_ui.screen == PB_SCR_DIFF) {
        if (s_ui.focus == 3) {
            s_ui.screen = PB_SCR_MENU;
            s_ui.focus = 0;
        } else {
            pb_game_init_new(&s_game, (pb_diff_t)s_ui.focus);
            s_game.sound_on = s_sound_on;
            enter_play();
            return;
        }
    } else if (s_ui.screen == PB_SCR_CLEAR_ASK) {
        if (s_ui.focus == 0) {
            pb_scores_clear(s_scores);
            save_scores();
        }
        s_ui.screen = PB_SCR_SCORES;
        s_ui.focus = 0;
    } else if (s_ui.screen == PB_SCR_SCORES) {
        if (s_ui.focus == 1) {
            s_ui.screen = PB_SCR_CLEAR_ASK;
            s_ui.focus = 1;
        } else {
            s_ui.screen = PB_SCR_MENU;
            s_ui.focus = 0;
        }
    } else {
        int idx = s_ui.focus;
        if (!s_has_save) {
            if (idx == 0) {
                s_ui.screen = PB_SCR_DIFF;
                s_ui.focus = 1;
            } else if (idx == 1) {
                s_ui.screen = PB_SCR_SCORES;
                s_ui.focus = 0;
            } else {
                s_sound_on = !s_sound_on;
                pb_audio_set_enabled(s_sound_on);
                save_scores();
            }
        } else {
            if (idx == 0) {
                enter_play();
                return;
            } else if (idx == 1) {
                s_ui.screen = PB_SCR_DIFF;
                s_ui.focus = 1;
            } else if (idx == 2) {
                s_ui.screen = PB_SCR_SCORES;
                s_ui.focus = 0;
            } else {
                s_sound_on = !s_sound_on;
                pb_audio_set_enabled(s_sound_on);
                save_scores();
            }
        }
    }
    show_current();
}

static void handle_key(const input_event_t *in) {
    s_idle_us = esp_timer_get_time();
    if (in->btn == BSP_BTN_OK && in->event == BSP_BTN_LONG) {
        s_swallow = true;
        if (s_ui.screen == PB_SCR_PLAY) {
            if (s_game.phase == PB_PHASE_OVER || s_game.phase == PB_PHASE_CLEAR) {
                record_score_if_needed();
                clear_run();
            } else {
                save_run();
            }
            s_ui.screen = PB_SCR_MENU;
            s_ui.focus = 0;
            show_current();
        }
        return;
    }
    if (in->btn == BSP_BTN_OK && in->event == BSP_BTN_CLICK) {
        if (s_swallow) {
            s_swallow = false;
            return;
        }
        if (s_ui.screen != PB_SCR_PLAY) {
            activate_menu();
            return;
        }
        if (s_game.phase == PB_PHASE_READY) {
            if (pb_game_launch(&s_game)) pb_audio_play(PB_SFX_FLIP);
        } else if (s_game.phase == PB_PHASE_PLAY || s_game.phase == PB_PHASE_PAUSE) {
            pb_game_toggle_pause(&s_game);
            pb_audio_play(PB_SFX_PAUSE);
            save_run();
        } else if (s_game.phase == PB_PHASE_OVER || s_game.phase == PB_PHASE_CLEAR) {
            record_score_if_needed();
            clear_run();
            s_ui.screen = PB_SCR_MENU;
            s_ui.focus = 0;
            show_current();
            return;
        }
        if (bsp_lvgl_lock(100)) {
            pb_ui_update_play(&s_game);
            bsp_lvgl_unlock();
        }
        return;
    }
    if (in->btn == BSP_BTN_UP || in->btn == BSP_BTN_DOWN) {
        bool press = in->event == BSP_BTN_PRESS || in->event == BSP_BTN_LONG;
        bool release = in->event == BSP_BTN_RELEASE || in->event == BSP_BTN_CLICK;
        if (s_ui.screen == PB_SCR_PLAY) {
            if (in->btn == BSP_BTN_UP) {
                if (press) s_left = true;
                if (release) s_left = false;
            } else {
                if (press) s_right = true;
                if (release) s_right = false;
            }
            if (press) pb_audio_play(PB_SFX_FLIP);
            pb_game_set_input(&s_game, s_left, s_right);
            return;
        }
        if (in->event == BSP_BTN_CLICK || in->event == BSP_BTN_PRESS) {
            int dir = in->btn == BSP_BTN_UP ? -1 : 1;
            s_ui.focus += dir;
            clamp_focus();
            show_current();
        }
    }
}

static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    if (key_guard_consume(&s_guard, ev == BSP_BTN_RELEASE, esp_timer_get_time())) return;
    if (!s_ready || !s_q) return;
    input_event_t in = {.btn = btn, .event = ev};
    (void)xQueueSend(s_q, &in, 0);
}

static void maybe_sleep(void) {
    if (s_ui.screen == PB_SCR_PLAY && s_game.phase == PB_PHASE_PLAY) return;
    if (esp_timer_get_time() - s_idle_us < IDLE_US) return;
    int mv = bsp_button_read_mv();
    if (mv >= 0 && mv < BSP_BTN_MV_RELEASED_MIN) return;
    save_run();
    pb_audio_set_enabled(false);
    int level = 0;
    if (bsp_button_prepare_deep_sleep(&level) != ESP_OK) esp_restart();
    esp_deep_sleep_enable_gpio_wakeup(1ULL << BSP_BTN_GPIO, ESP_GPIO_WAKEUP_GPIO_LOW);
    bsp_battery_sleep();
    bsp_audio_sleep();
    bsp_audio_prepare_deep_sleep();
    bsp_i2c_prepare_deep_sleep();
    if (!bsp_lvgl_lock(1000)) esp_restart();
    bsp_display_prepare_deep_sleep();
    esp_deep_sleep_start();
    esp_restart();
}

static void tick_play(void) {
    if (s_ui.screen != PB_SCR_PLAY) return;
    pb_game_set_input(&s_game, s_left, s_right);
    if (s_game.phase != PB_PHASE_PAUSE) pb_game_tick(&s_game, 0.033f);

    if (s_game.score > s_prev_score) pb_audio_play(PB_SFX_SCORE);
    if (s_prev_phase != PB_PHASE_PORTAL && s_game.phase == PB_PHASE_PORTAL) pb_audio_play(PB_SFX_PORTAL);
    if (s_prev_phase != PB_PHASE_DEAD && s_game.phase == PB_PHASE_DEAD) pb_audio_play(PB_SFX_LIFE);
    s_prev_score = s_game.score;
    s_prev_phase = s_game.phase;

    if (bsp_lvgl_lock(50)) {
        pb_ui_update_play(&s_game);
        bsp_lvgl_unlock();
    }
    static int save_div;
    if (++save_div >= 150) { // ~5 s at 33 ms ticks
        save_div = 0;
        save_run();
    }
}

void pb_app_start(void) {
    ESP_LOGI(TAG, "space pinball start");
    uint32_t wake = esp_sleep_get_wakeup_causes();
    if (wake & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
        key_guard_arm(&s_guard, esp_timer_get_time(), KEY_GUARD_MAX_US);
    }

    bsp_i2c_init();
    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "display failed");
        return;
    }
    // Landscape: hold long edges top/bottom. If upside-down on device, switch to 270.
    if (bsp_lvgl_lock(1000)) {
        lv_display_set_rotation(lv_display_get_default(), LV_DISPLAY_ROTATION_90);
        pb_ui_init();
        bsp_lvgl_unlock();
    }
    bsp_display_backlight(100);

    nvs_flash_init();
    pb_scores_clear(s_scores);
    s_sound_on = false;
    load_nvs();
    pb_audio_start();
    pb_audio_set_enabled(s_sound_on);
    bsp_battery_init();

    s_q = xQueueCreate(12, sizeof(input_event_t));
    s_idle_us = esp_timer_get_time();
    if (bsp_button_init(on_key, NULL) == ESP_OK && s_guard.armed) {
        key_guard_sync_released(&s_guard, bsp_button_read_mv() >= BSP_BTN_MV_RELEASED_MIN);
    }

    s_ui.screen = PB_SCR_MENU;
    s_ui.focus = 0;
    show_current();
    s_ready = true;

    for (;;) {
        input_event_t in;
        if (xQueueReceive(s_q, &in, pdMS_TO_TICKS(33)) == pdTRUE) handle_key(&in);
        tick_play();
        maybe_sleep();
    }
}
