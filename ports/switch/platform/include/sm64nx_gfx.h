#pragma once

#include "pc/gfx/gfx_rendering_api.h"
#include "pc/gfx/gfx_window_manager_api.h"

typedef struct Sm64NxGfxRendererLifecycleProbeStatus {
    bool init_ok;
    bool start_frame_ok;
    bool finish_render_ok;
    bool solid_triangle_ok;
    bool dynamic_vbo_ok;
    bool state_surface_ok;
    bool rgba_texture_ok;
    bool shutdown_ok;
    bool queue_error;
    int acquired_slot;
    int presented_frames;
    int draw_triangle_calls;
    int drawn_triangles;
    int textured_triangles;
    int texture_uploads;
    int sampler_updates;
} Sm64NxGfxRendererLifecycleProbeStatus;

extern struct GfxWindowManagerAPI gfx_switch_wm_api;
extern struct GfxRenderingAPI gfx_switch_renderer_api;

Sm64NxGfxRendererLifecycleProbeStatus sm64nx_gfx_renderer_lifecycle_probe(void);
