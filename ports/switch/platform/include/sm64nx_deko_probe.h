#pragma once

#include <stdbool.h>

typedef struct Sm64NxDekoProbeStatus {
    bool device_ok;
    bool framebuffer_mem_ok;
    bool swapchain_ok;
    bool command_mem_ok;
    bool command_buffer_ok;
    bool command_lists_ok;
    bool queue_ok;
    bool acquire_ok;
    bool clear_present_ok;
    bool multi_present_ok;
    bool visible_sequence_ok;
    bool shutdown_ok;
    int acquired_slot;
    int present_count;
    int visible_frame_count;
} Sm64NxDekoProbeStatus;

Sm64NxDekoProbeStatus sm64nx_deko_probe_clear(void);
