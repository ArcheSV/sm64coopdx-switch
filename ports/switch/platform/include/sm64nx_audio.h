#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "pc/audio/audio_api.h"

typedef struct Sm64NxAudioProbeStatus {
    bool init_ok;
    bool play_ok;
    uint32_t sample_rate;
    uint32_t channel_count;
    uint32_t pcm_format;
    uint32_t init_result;
    uint32_t play_result;
} Sm64NxAudioProbeStatus;

extern struct AudioAPI audio_switch;

Sm64NxAudioProbeStatus sm64nx_audio_probe_play_tone(uint32_t frequency_hz);
bool sm64nx_audio_play_test_tone(uint32_t frequency_hz);
uint32_t sm64nx_audio_last_result(void);
