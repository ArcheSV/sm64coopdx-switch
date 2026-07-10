#pragma once

#include "pc/gfx/gfx_rendering_api.h"
#include "pc/gfx/gfx_window_manager_api.h"

typedef struct Sm64NxGfxRendererLifecycleProbeStatus {
    bool init_ok;
    bool start_frame_ok;
    bool finish_render_ok;
    bool solid_triangle_ok;
    bool shutdown_ok;
    bool queue_error;
    int acquired_slot;
    int presented_frames;
} Sm64NxGfxRendererLifecycleProbeStatus;

extern struct GfxWindowManagerAPI gfx_switch_wm_api;
extern struct GfxRenderingAPI gfx_switch_renderer_api;

Sm64NxGfxRendererLifecycleProbeStatus sm64nx_gfx_renderer_lifecycle_probe(void);
