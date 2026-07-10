#include "sm64nx_audio.h"

#include <malloc.h>
#include <stdlib.h>
#include <string.h>

#include <switch.h>

#define SM64NX_AUDIO_TEST_SAMPLE_RATE 48000U
#define SM64NX_AUDIO_TEST_CHANNELS 2U
#define SM64NX_AUDIO_TEST_FRAMES (SM64NX_AUDIO_TEST_SAMPLE_RATE / 12U)
#define SM64NX_AUDIO_TEST_AMPLITUDE 6000

static bool s_audio_initialized = false;
static uint32_t s_last_init_result = 0;
static uint32_t s_last_play_result = 0;

static bool audio_switch_init(void) {
    if (s_audio_initialized) {
        return true;
    }

    Result rc = audoutInitialize();
    s_last_init_result = rc;
    if (R_FAILED(rc)) {
        return false;
    }

    rc = audoutStartAudioOut();
    s_last_init_result = rc;
    if (R_FAILED(rc)) {
        audoutExit();
        return false;
    }

    s_audio_initialized = true;
    return true;
}

static int audio_switch_buffered(void) {
    if (!s_audio_initialized) {
        return 0;
    }

    u32 count = 0;
    if (R_FAILED(audoutGetAudioOutBufferCount(&count))) {
        return 0;
    }

    return (int)count;
}

static int audio_switch_get_desired_buffered(void) {
    return 2;
}

static void audio_switch_play(const uint8_t* buf, size_t len) {
    s_last_play_result = 0;

    if (buf == NULL || len == 0) {
        return;
    }

    if (!audio_switch_init()) {
        s_last_play_result = s_last_init_result;
        return;
    }

    const size_t buffer_size = (len + 0xfffU) & ~0xfffU;
    uint8_t* out_buf_data = memalign(0x1000, buffer_size);
    if (out_buf_data == NULL) {
        s_last_play_result = MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
        return;
    }

    memset(out_buf_data, 0, buffer_size);
    memcpy(out_buf_data, buf, len);

    AudioOutBuffer out_buf = {
        .next = NULL,
        .buffer = out_buf_data,
        .buffer_size = buffer_size,
        .data_size = len,
        .data_offset = 0,
    };
    AudioOutBuffer* released_buf = NULL;

    s_last_play_result = audoutPlayBuffer(&out_buf, &released_buf);
    free(out_buf_data);
}

static void audio_switch_shutdown(void) {
    if (!s_audio_initialized) {
        return;
    }

    audoutStopAudioOut();
    audoutExit();
    s_audio_initialized = false;
}

struct AudioAPI audio_switch = {
    audio_switch_init,
    audio_switch_buffered,
    audio_switch_get_desired_buffered,
    audio_switch_play,
    audio_switch_shutdown,
};

uint32_t sm64nx_audio_last_result(void) {
    return s_last_play_result != 0 ? s_last_play_result : s_last_init_result;
}

bool sm64nx_audio_play_test_tone(uint32_t frequency_hz) {
    static int16_t tone[SM64NX_AUDIO_TEST_FRAMES * SM64NX_AUDIO_TEST_CHANNELS];

    if (frequency_hz == 0) {
        frequency_hz = 440;
    }

    uint32_t half_period = SM64NX_AUDIO_TEST_SAMPLE_RATE / (frequency_hz * 2U);
    if (half_period == 0) {
        half_period = 1;
    }

    for (uint32_t i = 0; i < SM64NX_AUDIO_TEST_FRAMES; ++i) {
        const int16_t sample = ((i / half_period) & 1U) ? SM64NX_AUDIO_TEST_AMPLITUDE : -SM64NX_AUDIO_TEST_AMPLITUDE;
        tone[(i * 2U) + 0U] = sample;
        tone[(i * 2U) + 1U] = sample;
    }

    audio_switch.play((const uint8_t*)tone, sizeof(tone));
    return s_last_play_result == 0;
}

Sm64NxAudioProbeStatus sm64nx_audio_probe_play_tone(uint32_t frequency_hz) {
    Sm64NxAudioProbeStatus status = { 0 };

    status.init_ok = audio_switch.init();
    status.init_result = s_last_init_result;
    if (!status.init_ok) {
        return status;
    }

    status.sample_rate = audoutGetSampleRate();
    status.channel_count = audoutGetChannelCount();
    status.pcm_format = audoutGetPcmFormat();
    status.play_ok = sm64nx_audio_play_test_tone(frequency_hz);
    status.play_result = s_last_play_result;

    return status;
}
