#pragma once

#include "esp_err.h"
#include <stdbool.h>

enum {
    PB_SFX_FLIP = 1,
    PB_SFX_BUMP,
    PB_SFX_SCORE,
    PB_SFX_PORTAL,
    PB_SFX_LIFE,
    PB_SFX_PAUSE,
};

esp_err_t pb_audio_start(void);
void pb_audio_set_enabled(bool on);
void pb_audio_play(int id);
