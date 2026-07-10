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
    bool shutdown_ok;
    int acquired_slot;
} Sm64NxDekoProbeStatus;

Sm64NxDekoProbeStatus sm64nx_deko_probe_clear(void);
