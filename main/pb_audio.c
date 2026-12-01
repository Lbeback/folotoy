#include "pb_audio.h"

#include "bsp_audio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <string.h>

static const char *TAG = "pb_audio";

static QueueHandle_t s_q;
static bool s_enabled;

static void tone(int hz, int ms, int amp) {
    int16_t buf[256];
    int period = hz > 0 ? 16000 / hz : 16;
    int phase = 0;
    int left = 16000 * ms / 1000;
    while (left > 0) {
        int n = left < 256 ? left : 256;
        for (int i = 0; i < n; i++) {
            buf[i] = (int16_t)((phase < period / 2) ? amp : -amp);
            if (++phase >= period) phase = 0;
        }
        if (bsp_audio_write(buf, (size_t)n * sizeof(int16_t)) != ESP_OK) break;
        left -= n;
    }
}

static void task(void *arg) {
    (void)arg;
    for (;;) {
        int id = 0;
        if (xQueueReceive(s_q, &id, portMAX_DELAY) != pdTRUE) continue;
        if (!s_enabled || id <= 0) continue;
        if (bsp_audio_set_format(16000, 16, 1) != ESP_OK) continue;
        bsp_audio_set_volume(65);
        switch (id) {
        case PB_SFX_FLIP: tone(700, 40, 4000); break;
        case PB_SFX_BUMP: tone(520, 50, 5000); break;
        case PB_SFX_SCORE: tone(980, 45, 4500); break;
        case PB_SFX_PORTAL: tone(440, 40, 5000); tone(880, 80, 5000); break;
        case PB_SFX_LIFE: tone(220, 120, 5000); break;
        case PB_SFX_PAUSE: tone(330, 60, 3500); break;
        default: break;
        }
    }
}

esp_err_t pb_audio_start(void) {
    if (bsp_audio_init() != ESP_OK) {
        ESP_LOGW(TAG, "audio init failed; mute only");
        return ESP_FAIL;
    }
    s_q = xQueueCreate(6, sizeof(int));
    if (!s_q) return ESP_ERR_NO_MEM;
    if (xTaskCreate(task, "pb_sfx", 3072, NULL, 3, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    return ESP_OK;
}

void pb_audio_set_enabled(bool on) {
    s_enabled = on;
}

void pb_audio_play(int id) {
    if (!s_enabled || !s_q) return;
    (void)xQueueSend(s_q, &id, 0);
}
