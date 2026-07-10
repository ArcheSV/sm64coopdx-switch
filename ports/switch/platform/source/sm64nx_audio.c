#include "sm64nx_audio.h"

#include <malloc.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include <switch.h>

#define SM64NX_AUDIO_INPUT_RATE 32000U
#define SM64NX_AUDIO_OUTPUT_RATE 48000U
#define SM64NX_AUDIO_CHANNELS 2U
#define SM64NX_AUDIO_BYTES_PER_SAMPLE sizeof(int16_t)
#define SM64NX_AUDIO_SLOT_COUNT 6U
#define SM64NX_AUDIO_SLOT_CAPACITY (64U * 1024U)
#define SM64NX_AUDIO_RELEASE_WAIT_NS 20000000ULL
#define SM64NX_AUDIO_TEST_FRAMES (SM64NX_AUDIO_INPUT_RATE / 12U)
#define SM64NX_AUDIO_TEST_AMPLITUDE 6000

typedef struct Sm64NxAudioSlot {
    AudioOutBuffer descriptor;
    uint8_t* samples;
    bool in_flight;
} Sm64NxAudioSlot;

static bool s_audio_initialized = false;
static uint32_t s_last_init_result = 0;
static uint32_t s_last_play_result = 0;
static Sm64NxAudioSlot s_slots[SM64NX_AUDIO_SLOT_COUNT];

static void sm64nx_audio_free_slots(void) {
    for (uint32_t i = 0; i < SM64NX_AUDIO_SLOT_COUNT; ++i) {
        free(s_slots[i].samples);
        memset(&s_slots[i], 0, sizeof(s_slots[i]));
    }
}

static bool sm64nx_audio_allocate_slots(void) {
    for (uint32_t i = 0; i < SM64NX_AUDIO_SLOT_COUNT; ++i) {
        s_slots[i].samples = memalign(0x1000, SM64NX_AUDIO_SLOT_CAPACITY);
        if (s_slots[i].samples == NULL) {
            sm64nx_audio_free_slots();
            return false;
        }
        memset(s_slots[i].samples, 0, SM64NX_AUDIO_SLOT_CAPACITY);
        s_slots[i].descriptor.next = NULL;
        s_slots[i].descriptor.buffer = s_slots[i].samples;
        s_slots[i].descriptor.buffer_size = SM64NX_AUDIO_SLOT_CAPACITY;
    }
    return true;
}

static void sm64nx_audio_mark_released(AudioOutBuffer* released) {
    if (released == NULL) return;
    for (uint32_t i = 0; i < SM64NX_AUDIO_SLOT_COUNT; ++i) {
        if (&s_slots[i].descriptor == released) {
            s_slots[i].in_flight = false;
            return;
        }
    }
}

static void sm64nx_audio_reclaim_released(void) {
    if (!s_audio_initialized) return;

    for (uint32_t i = 0; i < SM64NX_AUDIO_SLOT_COUNT; ++i) {
        AudioOutBuffer* released = NULL;
        u32 released_count = 0;
        Result rc = audoutGetReleasedAudioOutBuffer(&released, &released_count);
        if (R_FAILED(rc)) {
            s_last_play_result = rc;
            return;
        }
        if (released_count == 0 || released == NULL) return;
        sm64nx_audio_mark_released(released);
    }
}

static Sm64NxAudioSlot* sm64nx_audio_find_free_slot(void) {
    for (uint32_t i = 0; i < SM64NX_AUDIO_SLOT_COUNT; ++i) {
        if (!s_slots[i].in_flight) return &s_slots[i];
    }
    return NULL;
}

static Sm64NxAudioSlot* sm64nx_audio_wait_for_slot(void) {
    Sm64NxAudioSlot* slot = sm64nx_audio_find_free_slot();
    if (slot != NULL) return slot;

    AudioOutBuffer* released = NULL;
    u32 released_count = 0;
    Result rc = audoutWaitPlayFinish(&released, &released_count, SM64NX_AUDIO_RELEASE_WAIT_NS);
    if (R_FAILED(rc)) {
        s_last_play_result = rc;
        return NULL;
    }
    if (released_count != 0) sm64nx_audio_mark_released(released);
    sm64nx_audio_reclaim_released();
    return sm64nx_audio_find_free_slot();
}

static size_t sm64nx_audio_resample_stereo(const int16_t* input, size_t input_frames,
                                           int16_t* output, size_t output_capacity_frames) {
    if (input == NULL || output == NULL || input_frames == 0) return 0;

    const uint64_t output_frames_64 =
        ((uint64_t)input_frames * SM64NX_AUDIO_OUTPUT_RATE + SM64NX_AUDIO_INPUT_RATE - 1U) /
        SM64NX_AUDIO_INPUT_RATE;
    if (output_frames_64 == 0 || output_frames_64 > output_capacity_frames) return 0;
    const size_t output_frames = (size_t)output_frames_64;

    for (size_t output_frame = 0; output_frame < output_frames; ++output_frame) {
        const uint64_t source_position = (uint64_t)output_frame * SM64NX_AUDIO_INPUT_RATE;
        size_t source_frame = (size_t)(source_position / SM64NX_AUDIO_OUTPUT_RATE);
        const uint32_t fraction = (uint32_t)(source_position % SM64NX_AUDIO_OUTPUT_RATE);
        if (source_frame >= input_frames) source_frame = input_frames - 1U;
        const size_t next_frame = source_frame + 1U < input_frames ? source_frame + 1U : source_frame;

        for (size_t channel = 0; channel < SM64NX_AUDIO_CHANNELS; ++channel) {
            const int32_t first = input[source_frame * SM64NX_AUDIO_CHANNELS + channel];
            const int32_t second = input[next_frame * SM64NX_AUDIO_CHANNELS + channel];
            const int64_t mixed =
                (int64_t)first * (SM64NX_AUDIO_OUTPUT_RATE - fraction) +
                (int64_t)second * fraction;
            output[output_frame * SM64NX_AUDIO_CHANNELS + channel] =
                (int16_t)(mixed / SM64NX_AUDIO_OUTPUT_RATE);
        }
    }
    return output_frames;
}

static bool audio_switch_init(void) {
    if (s_audio_initialized) return true;

    Result rc = audoutInitialize();
    s_last_init_result = rc;
    if (R_FAILED(rc)) return false;

    if (audoutGetSampleRate() != SM64NX_AUDIO_OUTPUT_RATE ||
        audoutGetChannelCount() != SM64NX_AUDIO_CHANNELS ||
        audoutGetPcmFormat() != PcmFormat_Int16) {
        s_last_init_result = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        audoutExit();
        return false;
    }

    if (!sm64nx_audio_allocate_slots()) {
        s_last_init_result = MAKERESULT(Module_Libnx, LibnxError_OutOfMemory);
        audoutExit();
        return false;
    }

    rc = audoutStartAudioOut();
    s_last_init_result = rc;
    if (R_FAILED(rc)) {
        sm64nx_audio_free_slots();
        audoutExit();
        return false;
    }

    s_audio_initialized = true;
    return true;
}

static int audio_switch_buffered(void) {
    if (!s_audio_initialized) return 0;
    sm64nx_audio_reclaim_released();

    u32 count = 0;
    if (R_SUCCEEDED(audoutGetAudioOutBufferCount(&count))) return (int)count;

    for (uint32_t i = 0; i < SM64NX_AUDIO_SLOT_COUNT; ++i) {
        if (s_slots[i].in_flight) ++count;
    }
    return (int)count;
}

static int audio_switch_get_desired_buffered(void) {
    return 2;
}

static void audio_switch_play(const uint8_t* buffer, size_t length) {
    s_last_play_result = 0;
    if (buffer == NULL || length < SM64NX_AUDIO_CHANNELS * SM64NX_AUDIO_BYTES_PER_SAMPLE) return;
    if (!audio_switch_init()) {
        s_last_play_result = s_last_init_result;
        return;
    }

    const size_t input_frame_size = SM64NX_AUDIO_CHANNELS * SM64NX_AUDIO_BYTES_PER_SAMPLE;
    const size_t input_frames = length / input_frame_size;
    Sm64NxAudioSlot* slot = sm64nx_audio_wait_for_slot();
    if (slot == NULL) return;

    const size_t output_capacity_frames =
        SM64NX_AUDIO_SLOT_CAPACITY / (SM64NX_AUDIO_CHANNELS * SM64NX_AUDIO_BYTES_PER_SAMPLE);
    const size_t output_frames = sm64nx_audio_resample_stereo((const int16_t*)buffer,
                                                               input_frames,
                                                               (int16_t*)slot->samples,
                                                               output_capacity_frames);
    if (output_frames == 0) {
        s_last_play_result = MAKERESULT(Module_Libnx, LibnxError_BadInput);
        return;
    }

    const size_t output_bytes = output_frames * SM64NX_AUDIO_CHANNELS * SM64NX_AUDIO_BYTES_PER_SAMPLE;
    slot->descriptor.data_size = output_bytes;
    slot->descriptor.data_offset = 0;
    Result rc = audoutAppendAudioOutBuffer(&slot->descriptor);
    s_last_play_result = rc;
    if (R_SUCCEEDED(rc)) slot->in_flight = true;
}

static void audio_switch_shutdown(void) {
    if (!s_audio_initialized) {
        sm64nx_audio_free_slots();
        return;
    }

    audoutStopAudioOut();
    bool flushed = false;
    audoutFlushAudioOutBuffers(&flushed);
    (void)flushed;
    audoutExit();
    s_audio_initialized = false;
    sm64nx_audio_free_slots();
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
    static int16_t tone[SM64NX_AUDIO_TEST_FRAMES * SM64NX_AUDIO_CHANNELS];
    if (frequency_hz == 0) frequency_hz = 440;

    uint32_t half_period = SM64NX_AUDIO_INPUT_RATE / (frequency_hz * 2U);
    if (half_period == 0) half_period = 1;
    for (uint32_t i = 0; i < SM64NX_AUDIO_TEST_FRAMES; ++i) {
        const int16_t sample = ((i / half_period) & 1U)
            ? SM64NX_AUDIO_TEST_AMPLITUDE
            : -SM64NX_AUDIO_TEST_AMPLITUDE;
        tone[i * 2U] = sample;
        tone[i * 2U + 1U] = sample;
    }

    audio_switch.play((const uint8_t*)tone, sizeof(tone));
    return s_last_play_result == 0;
}

Sm64NxAudioProbeStatus sm64nx_audio_probe_play_tone(uint32_t frequency_hz) {
    Sm64NxAudioProbeStatus status = { 0 };
    status.init_ok = audio_switch.init();
    status.init_result = s_last_init_result;
    if (!status.init_ok) return status;

    status.sample_rate = audoutGetSampleRate();
    status.channel_count = audoutGetChannelCount();
    status.pcm_format = audoutGetPcmFormat();
    status.play_ok = sm64nx_audio_play_test_tone(frequency_hz);
    status.play_result = s_last_play_result;
    return status;
}
