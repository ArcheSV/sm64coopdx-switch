#include "sm64nx_gfx.h"

#include <stdbool.h>

#include <ultra64.h>
#include "PR/gbi_extension.h"
#include "pc/gfx/gfx_pc.h"

#define SM64NX_GS_DP_SET_TEXTURE_OVERRIDE_DJUI(texture, w, h, fmt, siz) \
{{ \
    (_SHIFTL(G_TEXOVERRIDE_DJUI, 24, 8) | _SHIFTL((w), 16, 8) | _SHIFTL((h), 8, 8) | \
     _SHIFTL((fmt), 4, 4) | _SHIFTL((siz), 0, 4)), \
    (uintptr_t)(texture) \
}}

static Mtx sPcFrameProjection = { {
    { 0.01f, 0.00f, 0.00f, 0.00f },
    { 0.00f, 0.01f, 0.00f, 0.00f },
    { 0.00f, 0.00f, 1.00f, 0.00f },
    { 0.00f, 0.00f, 0.00f, 1.00f },
} };

static Mtx sPcFrameModelview = { {
    { 1.00f, 0.00f, 0.00f, 0.00f },
    { 0.00f, 1.00f, 0.00f, 0.00f },
    { 0.00f, 0.00f, 1.00f, 0.00f },
    { 0.00f, 0.00f, 0.00f, 1.00f },
} };

static const Vtx sPcFrameVertices[] = {
    {{{ -90, -55, 0 }, 0, { 0, 0 }, { 0x1c, 0x22, 0x2a, 0xff }}},
    {{{  90, -55, 0 }, 0, { 0, 0 }, { 0x1c, 0x22, 0x2a, 0xff }}},
    {{{  90,  55, 0 }, 0, { 0, 0 }, { 0x1c, 0x22, 0x2a, 0xff }}},
    {{{ -90,  55, 0 }, 0, { 0, 0 }, { 0x1c, 0x22, 0x2a, 0xff }}},

    {{{ -90,  30, 0 }, 0, { 0, 0 }, { 0x17, 0x62, 0xa8, 0xff }}},
    {{{  90,  30, 0 }, 0, { 0, 0 }, { 0x17, 0x62, 0xa8, 0xff }}},
    {{{  90,  55, 0 }, 0, { 0, 0 }, { 0x17, 0x62, 0xa8, 0xff }}},
    {{{ -90,  55, 0 }, 0, { 0, 0 }, { 0x17, 0x62, 0xa8, 0xff }}},

    {{{ -60, -25, 0 }, 0, { 0, 0 }, { 0x44, 0x49, 0x50, 0xff }}},
    {{{  60, -25, 0 }, 0, { 0, 0 }, { 0x44, 0x49, 0x50, 0xff }}},
    {{{  60, -10, 0 }, 0, { 0, 0 }, { 0x44, 0x49, 0x50, 0xff }}},
    {{{ -60, -10, 0 }, 0, { 0, 0 }, { 0x44, 0x49, 0x50, 0xff }}},

    {{{ -60, -25, 0 }, 0, { 0, 0 }, { 0x20, 0xb5, 0x5a, 0xff }}},
    {{{  25, -25, 0 }, 0, { 0, 0 }, { 0x20, 0xb5, 0x5a, 0xff }}},
    {{{  25, -10, 0 }, 0, { 0, 0 }, { 0x20, 0xb5, 0x5a, 0xff }}},
    {{{ -60, -10, 0 }, 0, { 0, 0 }, { 0x20, 0xb5, 0x5a, 0xff }}},
};

static const Gfx sPcFrameDisplayList[] = {
    gsSPMatrix(&sPcFrameProjection, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH),
    gsSPMatrix(&sPcFrameModelview, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH),
    gsSPClearGeometryMode(G_LIGHTING | G_CULL_BOTH),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPVertexNonGlobal(sPcFrameVertices, 16, 0),
    gsSP2Triangles(0, 1, 2, 0x0, 0, 2, 3, 0x0),
    gsSP2Triangles(4, 5, 6, 0x0, 4, 6, 7, 0x0),
    gsSP2Triangles(8, 9, 10, 0x0, 8, 10, 11, 0x0),
    gsSP2Triangles(12, 13, 14, 0x0, 12, 14, 15, 0x0),
    gsSPEndDisplayList(),
};

static const Gfx sPcFrameTexAddrDisplayList[] = {
    gsSPMatrix(&sPcFrameProjection, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH),
    gsSPMatrix(&sPcFrameModelview, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH),
    gsSPClearGeometryMode(G_LIGHTING | G_CULL_BOTH),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPVertexNonGlobal(sPcFrameVertices, 16, 0),
    gsSP2Triangles(0, 1, 2, 0x0, 0, 2, 3, 0x0),
    gsSP2Triangles(4, 5, 6, 0x0, 4, 6, 7, 0x0),
    gsSP2Triangles(8, 9, 10, 0x0, 8, 10, 11, 0x0),
    gsSP2Triangles(12, 13, 14, 0x0, 12, 14, 15, 0x0),
    gsSPTextureAddrDjui(1),
    gsSPTextureAddrDjui(0),
    gsSPEndDisplayList(),
};

static const uint8_t sPcFrameTexture[8 * 8 * 4] = {
    0xff, 0x30, 0x30, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff,
    0x30, 0xc0, 0xff, 0xff, 0x30, 0xc0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x30, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0x30, 0xc0, 0xff, 0xff,
    0x30, 0xc0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0x30, 0x30, 0xff,
    0xff, 0xe0, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0x30, 0xc0, 0xff, 0xff, 0x30, 0xc0, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff,
    0xff, 0xe0, 0x30, 0xff, 0x30, 0xc0, 0xff, 0xff, 0x30, 0xc0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x30, 0x30, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff,
    0x30, 0xc0, 0xff, 0xff, 0x30, 0xc0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x30, 0x30, 0xff,
    0xff, 0x30, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0x30, 0xc0, 0xff, 0xff,
    0x30, 0xc0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0x30, 0x30, 0xff,
    0xff, 0xe0, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0x30, 0xc0, 0xff, 0xff, 0x30, 0xc0, 0xff, 0xff,
    0xff, 0xff, 0xff, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff,
    0xff, 0xe0, 0x30, 0xff, 0x30, 0xc0, 0xff, 0xff, 0x30, 0xc0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
    0xff, 0x30, 0x30, 0xff, 0xff, 0x30, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff, 0xff, 0xe0, 0x30, 0xff,
    0x30, 0xc0, 0xff, 0xff, 0x30, 0xc0, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff,
};

static const Vtx sPcTexturedFrameVertices[] = {
    {{{ -25, -48, 0 }, 0, {    0, 2048 }, { 0xff, 0xff, 0xff, 0xff }}},
    {{{  65, -48, 0 }, 0, { 2048, 2048 }, { 0xff, 0xff, 0xff, 0xff }}},
    {{{  65,  20, 0 }, 0, { 2048,    0 }, { 0xff, 0xff, 0xff, 0xff }}},
    {{{ -25,  20, 0 }, 0, {    0,    0 }, { 0xff, 0xff, 0xff, 0xff }}},
};

static const Gfx sPcFrameTextureOverrideDisplayList[] = {
    gsSPMatrix(&sPcFrameProjection, G_MTX_PROJECTION | G_MTX_LOAD | G_MTX_NOPUSH),
    gsSPMatrix(&sPcFrameModelview, G_MTX_MODELVIEW | G_MTX_LOAD | G_MTX_NOPUSH),
    gsSPClearGeometryMode(G_LIGHTING | G_CULL_BOTH),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPVertexNonGlobal(sPcFrameVertices, 16, 0),
    gsSP2Triangles(0, 1, 2, 0x0, 0, 2, 3, 0x0),
    gsSP2Triangles(4, 5, 6, 0x0, 4, 6, 7, 0x0),
    gsSP2Triangles(8, 9, 10, 0x0, 8, 10, 11, 0x0),
    gsSP2Triangles(12, 13, 14, 0x0, 12, 14, 15, 0x0),
    gsSPTextureAddrDjui(1),
    SM64NX_GS_DP_SET_TEXTURE_OVERRIDE_DJUI(sPcFrameTexture, 3, 3, G_IM_FMT_RGBA, G_IM_SIZ_32b),
    gsSPExecuteDjui(G_TEXOVERRIDE_DJUI),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_ON),
    gsDPSetCombineMode(G_CC_DECALRGBA, G_CC_DECALRGBA),
    gsSPVertexNonGlobal(sPcTexturedFrameVertices, 4, 0),
    gsSP2Triangles(0, 1, 2, 0x0, 0, 2, 3, 0x0),
    gsSPTexture(0xFFFF, 0xFFFF, 0, G_TX_RENDERTILE, G_OFF),
    gsDPSetCombineMode(G_CC_SHADE, G_CC_SHADE),
    gsSPTextureAddrDjui(0),
    gsSPEndDisplayList(),
};

Sm64NxGfxPcFrameProbeStatus sm64nx_gfx_pc_displaylist_frame_probe(void) {
    Sm64NxGfxPcFrameProbeStatus status = { 0 };

    (void)sPcFrameDisplayList;
    (void)sPcFrameTexAddrDisplayList;
    (void)sPcTexturedFrameVertices;
    sm64nx_gfx_renderer_set_deko_probe_enabled(true);
    sm64nx_gfx_renderer_set_texture_backend_enabled(true);
    gfx_init(&gfx_switch_wm_api, &gfx_switch_renderer_api, "SM64CoopDX Switch gfx_pc frame probe");
    status = sm64nx_gfx_renderer_snapshot_pc_frame_probe();

    if (status.init_ok) {
        gfx_start_frame();
        gfx_run((Gfx*)sPcFrameTextureOverrideDisplayList);
        gfx_end_frame();
        sm64nx_gfx_renderer_hold_probe_frame();
        status = sm64nx_gfx_renderer_snapshot_pc_frame_probe();
    }

    gfx_shutdown();
    Sm64NxGfxPcFrameProbeStatus shutdown_status = sm64nx_gfx_renderer_snapshot_pc_frame_probe();
    status.shutdown_ok = shutdown_status.shutdown_ok;
    status.queue_error = status.queue_error || shutdown_status.queue_error;
    sm64nx_gfx_renderer_set_texture_backend_enabled(true);
    sm64nx_gfx_renderer_set_deko_probe_enabled(false);
    return status;
}
