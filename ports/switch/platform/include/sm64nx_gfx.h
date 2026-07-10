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
    bool djui_no_rom_frame_ok;
    bool shutdown_ok;
    bool queue_error;
    int acquired_slot;
    int presented_frames;
    int draw_triangle_calls;
    int drawn_triangles;
    int textured_triangles;
    int djui_frame_triangles;
    int texture_uploads;
    int sampler_updates;
} Sm64NxGfxRendererLifecycleProbeStatus;

typedef struct Sm64NxGfxPcFrameProbeStatus {
    bool init_ok;
    bool run_ok;
    bool finish_ok;
    bool shutdown_ok;
    bool queue_error;
    bool texture_backend_skipped;
    int presented_frames;
    int draw_triangle_calls;
    int drawn_triangles;
    int textured_triangles;
    int skipped_textured_triangles;
    int texture_uploads;
    int sampler_updates;
} Sm64NxGfxPcFrameProbeStatus;

extern struct GfxWindowManagerAPI gfx_switch_wm_api;
extern struct GfxRenderingAPI gfx_switch_renderer_api;

Sm64NxGfxRendererLifecycleProbeStatus sm64nx_gfx_renderer_lifecycle_probe(void);
Sm64NxGfxPcFrameProbeStatus sm64nx_gfx_pc_displaylist_frame_probe(void);
void sm64nx_gfx_renderer_set_deko_probe_enabled(bool enabled);
void sm64nx_gfx_renderer_set_texture_backend_enabled(bool enabled);
void sm64nx_gfx_renderer_hold_probe_frame(void);
Sm64NxGfxPcFrameProbeStatus sm64nx_gfx_renderer_snapshot_pc_frame_probe(void);
