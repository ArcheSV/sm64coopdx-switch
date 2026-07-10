#include "sm64nx_gfx.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <deko3d.h>
#include <switch.h>

#include "color_fsh_dksh.h"
#include "pc/gfx/gfx_cc.h"
#include "sm64nx_platform.h"
#include "texture_fsh_dksh.h"
#include "triangle_vsh_dksh.h"
#include "vbo_color_vsh_dksh.h"
#include "vbo_texture_vsh_dksh.h"

#define SM64NX_GFX_FB_COUNT 2U
#define SM64NX_GFX_FB_WIDTH 1280U
#define SM64NX_GFX_FB_HEIGHT 720U
#define SM64NX_GFX_CODE_MEM_SIZE (512U * 1024U)
#define SM64NX_GFX_COMMAND_MEM_SIZE (16U * 1024U * 1024U)
#define SM64NX_GFX_VERTEX_MEM_SIZE (16U * 1024U * 1024U)
#define SM64NX_GFX_DESCRIPTOR_MEM_SIZE (2U * 1024U * 1024U)
#define SM64NX_GFX_TEXTURE_MEM_SIZE (128U * 1024U * 1024U)
#define SM64NX_GFX_TEXTURE_UPLOAD_MEM_SIZE (32U * 1024U * 1024U)
#define SM64NX_GFX_TEXTURE_POOL_MAX 4097U
#define SM64NX_GFX_FALLBACK_TEXTURE_ID 1U
#define SM64NX_GFX_SHADER_POOL_MAX CC_MAX_SHADERS
#define SM64NX_GFX_TRANSIENT_SLICE_COUNT SM64NX_GFX_FB_COUNT
#define SM64NX_GFX_PROBE_HOLD_NS 500000000LL
#define SM64NX_GFX_TX_MIRROR 0x1U
#define SM64NX_GFX_TX_CLAMP 0x2U
#define SM64NX_GFX_SHADER_FLAG_COUNT 8

extern uint8_t gVertexColor[3];
extern int gShaderFlags[SM64NX_GFX_SHADER_FLAG_COUNT];
extern float gShaderFlagValues[SM64NX_GFX_SHADER_FLAG_COUNT];
extern void game_exit(void);

struct ShaderProgram {
    bool allocated;
    bool used_textures[2];
    bool use_alpha;
    bool use_fog;
    bool texture_edge;
    bool use_dither;
    bool use_2cycle;
    bool light_map;
    bool world_geometry;
    uint8_t num_inputs;
    uint8_t commands[SHADER_CMD_LENGTH];
    uint64_t hash;
};

typedef struct Sm64NxGfxTexture {
    bool valid;
    uint32_t storage_offset;
    uint32_t storage_size;
    uint32_t storage_alignment;
    DkImage image;
} Sm64NxGfxTexture;

typedef struct Sm64NxGfxCombinerVertex {
    float position[4];
    float texcoord[2][2];
    float fog[4];
    float light_map[2];
    float inputs[8][4];
} Sm64NxGfxCombinerVertex;

typedef struct Sm64NxGfxCombinerUniform {
    int32_t commands[4][4];
    int32_t options[4];
    int32_t texture_options[4];
    int32_t effect_options[4];
    float light_map_color[4];
    int32_t shader_flags[8];
    float shader_values[8];
    float frame[4];
} Sm64NxGfxCombinerUniform;

typedef struct Sm64NxGfxDescriptorSet {
    DkImageDescriptor images[2];
    DkSamplerDescriptor samplers[2];
} Sm64NxGfxDescriptorSet;

typedef struct Sm64NxGfxDrawAllocation {
    uint32_t uniform_offset;
    uint32_t uniform_size;
    uint32_t vertex_offset;
    uint32_t descriptor_offset;
} Sm64NxGfxDrawAllocation;

typedef struct Sm64NxGfxState {
    bool initialized;
    bool frame_active;
    bool had_error;
    bool frame_setup_ready;
    bool dynamic_vbo_ready;
    bool rgba_texture_ready;
    bool rgba_texture_triangle_drawn;
    bool djui_no_rom_frame_drawn;
    bool viewport_set;
    bool scissor_set;
    bool render_target_bound;
    bool pipeline_bound;
    bool descriptor_cache_invalidated;
    bool depth_test;
    bool depth_mask;
    bool zmode_decal;
    bool alpha_blend;
    bool bound_depth_test;
    bool bound_depth_mask;
    bool bound_zmode_decal;
    bool bound_alpha_blend;
    bool texture_backend_skipped;
    bool missing_texture_logged;
    bool texture_upload_pending;
    int acquired_slot;
    int transient_slice;
    uint32_t next_transient_slice;
    int presented_frames;
    int draw_triangle_calls;
    int drawn_triangles;
    int textured_triangles;
    int skipped_textured_triangles;
    int djui_frame_triangles;
    int texture_uploads;
    int sampler_updates;
    int current_texture_tile;
    int texture_upload_width;
    int texture_upload_height;
    uint32_t frame_draw_calls_start;
    uint32_t frame_texture_uploads_start;
    uint32_t frame_segments;
    uint64_t frame_start_ms;
    uint64_t frame_acquire_wait_ms;
    uint64_t stats_window_start_ms;
    uint32_t stats_window_frames;
    uint64_t stats_window_draw_calls;
    uint64_t stats_window_texture_uploads;
    uint64_t stats_window_segments;
    uint64_t stats_window_cpu_ms;
    uint64_t stats_window_acquire_wait_ms;
    uint32_t next_texture_id;
    uint32_t selected_texture_ids[2];
    uint32_t sampler_cms[2];
    uint32_t sampler_cmt[2];
    bool sampler_linear[2];
    int viewport[4];
    int scissor[4];
    int bound_viewport[4];
    int bound_scissor[4];
    struct ShaderProgram* active_shader;
    DkDevice device;
    DkMemBlock framebuffer_mem;
    DkImage framebuffers[SM64NX_GFX_FB_COUNT];
    DkMemBlock depth_mem;
    DkImage depth_buffer;
    DkSwapchain swapchain;
    DkMemBlock code_mem;
    uint32_t code_mem_offset;
    DkShader triangle_vertex_shader;
    DkShader color_vertex_shader;
    DkShader combiner_vertex_shader;
    DkShader color_fragment_shader;
    DkShader combiner_fragment_shader;
    DkMemBlock vertex_mem;
    uint32_t vertex_mem_offset;
    DkMemBlock descriptor_mem;
    uint32_t descriptor_mem_offset;
    DkMemBlock texture_mem;
    uint32_t texture_mem_offset;
    DkMemBlock texture_upload_mem;
    uint32_t texture_upload_mem_size;
    uint32_t texture_upload_mem_offset;
    DkMemBlock command_mem;
    DkCmdBuf command_buffers[SM64NX_GFX_TRANSIENT_SLICE_COUNT];
    DkFence transient_fences[SM64NX_GFX_TRANSIENT_SLICE_COUNT];
    DkCmdBuf command_buffer;
    DkQueue queue;
} Sm64NxGfxState;

_Static_assert((sizeof(Sm64NxGfxCombinerUniform) & 0xFU) == 0,
               "combiner uniform must follow std140 base alignment");
_Static_assert((offsetof(Sm64NxGfxDescriptorSet, samplers) % DK_SAMPLER_DESCRIPTOR_ALIGNMENT) == 0,
               "sampler descriptors must be aligned");

static const DkVtxAttribState sCombinerVertexAttributes[] = {
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, position),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, texcoord[0]),
      .size = DkVtxAttribSize_2x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, texcoord[1]),
      .size = DkVtxAttribSize_2x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, fog),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, light_map),
      .size = DkVtxAttribSize_2x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, inputs[0]),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, inputs[1]),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, inputs[2]),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, inputs[3]),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, inputs[4]),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, inputs[5]),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, inputs[6]),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
    { .bufferId = 0, .isFixed = 0, .offset = offsetof(Sm64NxGfxCombinerVertex, inputs[7]),
      .size = DkVtxAttribSize_4x32, .type = DkVtxAttribType_Float, .isBgra = 0 },
};

static const DkVtxBufferState sCombinerVertexBufferState = {
    .stride = sizeof(Sm64NxGfxCombinerVertex),
    .divisor = 0,
};

static bool sRendererEnabled = false;
static bool sTextureBackendEnabled = true;
static Sm64NxGfxState sRenderer;
static Sm64NxGfxTexture sTexturePool[SM64NX_GFX_TEXTURE_POOL_MAX];
static struct ShaderProgram sShaderPool[SM64NX_GFX_SHADER_POOL_MAX];
static struct ShaderProgram sFallbackShader;

static uint32_t sm64nx_gfx_align_u32(uint64_t value, uint32_t alignment) {
    return (uint32_t)((value + alignment - 1U) & ~(uint64_t)(alignment - 1U));
}

static uint32_t sm64nx_gfx_transient_base(uint32_t slice_size) {
    if (sRenderer.transient_slice < 0 ||
        sRenderer.transient_slice >= (int)SM64NX_GFX_TRANSIENT_SLICE_COUNT) {
        return 0;
    }
    return (uint32_t)sRenderer.transient_slice * slice_size;
}

static uint8_t* sm64nx_gfx_transient_cpu_addr(DkMemBlock memory, uint32_t slice_size,
                                               uint32_t offset) {
    return (uint8_t*)dkMemBlockGetCpuAddr(memory) + sm64nx_gfx_transient_base(slice_size) + offset;
}

static DkGpuAddr sm64nx_gfx_transient_gpu_addr(DkMemBlock memory, uint32_t slice_size,
                                                uint32_t offset) {
    return dkMemBlockGetGpuAddr(memory) + sm64nx_gfx_transient_base(slice_size) + offset;
}

static void sm64nx_gfx_reset_transient_memory(void) {
    sRenderer.vertex_mem_offset = 0;
    sRenderer.descriptor_mem_offset = 0;
    sRenderer.texture_upload_mem_offset = 0;
    sRenderer.texture_upload_pending = false;
    sRenderer.frame_setup_ready = false;
    sRenderer.render_target_bound = false;
    sRenderer.pipeline_bound = false;
    sRenderer.descriptor_cache_invalidated = false;
    if (sRenderer.command_buffer != NULL) {
        dkCmdBufClear(sRenderer.command_buffer);
        dkCmdBufAddMemory(sRenderer.command_buffer, sRenderer.command_mem,
                          sm64nx_gfx_transient_base(SM64NX_GFX_COMMAND_MEM_SIZE),
                          SM64NX_GFX_COMMAND_MEM_SIZE);
    }
}

static bool sm64nx_gfx_select_transient_slice(void) {
    const uint32_t slice = sRenderer.next_transient_slice;
    if (slice >= SM64NX_GFX_TRANSIENT_SLICE_COUNT ||
        sRenderer.command_buffers[slice] == NULL) {
        return false;
    }
    if (dkFenceWait(&sRenderer.transient_fences[slice], -1) != DkResult_Success) {
        sm64nx_append_log_line("graphics: transient fence wait failed");
        return false;
    }

    sRenderer.transient_slice = (int)slice;
    sRenderer.command_buffer = sRenderer.command_buffers[slice];
    sm64nx_gfx_reset_transient_memory();
    sRenderer.next_transient_slice = (slice + 1U) % SM64NX_GFX_TRANSIENT_SLICE_COUNT;
    return true;
}

static void sm64nx_gfx_destroy(bool preserve_error) {
    const bool had_error = sRenderer.had_error;

    if (sRenderer.queue != NULL) {
        if (!dkQueueIsInErrorState(sRenderer.queue)) {
            dkQueueFlush(sRenderer.queue);
            dkQueueWaitIdle(sRenderer.queue);
        }
        dkQueueDestroy(sRenderer.queue);
    }
    for (uint32_t i = 0; i < SM64NX_GFX_TRANSIENT_SLICE_COUNT; ++i) {
        if (sRenderer.command_buffers[i] != NULL) dkCmdBufDestroy(sRenderer.command_buffers[i]);
    }
    if (sRenderer.command_mem != NULL) dkMemBlockDestroy(sRenderer.command_mem);
    if (sRenderer.texture_upload_mem != NULL) dkMemBlockDestroy(sRenderer.texture_upload_mem);
    if (sRenderer.texture_mem != NULL) dkMemBlockDestroy(sRenderer.texture_mem);
    if (sRenderer.descriptor_mem != NULL) dkMemBlockDestroy(sRenderer.descriptor_mem);
    if (sRenderer.vertex_mem != NULL) dkMemBlockDestroy(sRenderer.vertex_mem);
    if (sRenderer.code_mem != NULL) dkMemBlockDestroy(sRenderer.code_mem);
    if (sRenderer.swapchain != NULL) dkSwapchainDestroy(sRenderer.swapchain);
    if (sRenderer.depth_mem != NULL) dkMemBlockDestroy(sRenderer.depth_mem);
    if (sRenderer.framebuffer_mem != NULL) dkMemBlockDestroy(sRenderer.framebuffer_mem);
    if (sRenderer.device != NULL) dkDeviceDestroy(sRenderer.device);

    memset(&sRenderer, 0, sizeof(sRenderer));
    memset(sTexturePool, 0, sizeof(sTexturePool));
    sRenderer.acquired_slot = -1;
    sRenderer.transient_slice = -1;
    sRenderer.current_texture_tile = -1;
    sRenderer.next_texture_id = SM64NX_GFX_FALLBACK_TEXTURE_ID + 1U;
    if (preserve_error) sRenderer.had_error = had_error;
}

static void sm64nx_gfx_mark_error(const char* reason) {
    if (reason != NULL) sm64nx_append_log_line(reason);
    sRenderer.had_error = true;
    sm64nx_append_log_line("graphics: deko queue error");
    sm64nx_gfx_destroy(true);
}

static bool sm64nx_gfx_wait_and_reclaim(void) {
    if (sRenderer.queue == NULL || sRenderer.command_buffer == NULL) return false;

    dkQueueFlush(sRenderer.queue);
    dkQueueWaitIdle(sRenderer.queue);
    if (dkQueueIsInErrorState(sRenderer.queue)) return false;

    sm64nx_gfx_reset_transient_memory();
    return true;
}

static void sm64nx_gfx_flush_texture_uploads(void) {
    if (!sRenderer.texture_upload_pending || sRenderer.command_buffer == NULL) return;

    // The copy-to-3D engine transition provides execution ordering. Only
    // invalidate the texture cache here; a full barrier per imported texture
    // serializes the entire frame and makes texture-heavy courses unusable.
    dkCmdBufBarrier(sRenderer.command_buffer, DkBarrier_None, DkInvalidateFlags_Image);
    sRenderer.texture_upload_pending = false;
}

static bool sm64nx_gfx_submit_pending_and_reclaim(void) {
    if (sRenderer.queue == NULL || sRenderer.command_buffer == NULL) return false;

    const bool split_frame = sRenderer.frame_active;
    sm64nx_gfx_flush_texture_uploads();
    dkCmdBufSignalFence(sRenderer.command_buffer,
                        &sRenderer.transient_fences[sRenderer.transient_slice], false);
    const DkCmdList commands = dkCmdBufFinishList(sRenderer.command_buffer);
    if (commands == 0) return false;

    dkQueueSubmitCommands(sRenderer.queue, commands);
    if (dkQueueIsInErrorState(sRenderer.queue)) return false;
    if (!sm64nx_gfx_wait_and_reclaim()) return false;

    if (split_frame) sRenderer.frame_segments++;
    return true;
}

static void sm64nx_gfx_shader_pool_reset(void) {
    memset(sShaderPool, 0, sizeof(sShaderPool));
    memset(&sFallbackShader, 0, sizeof(sFallbackShader));
    sFallbackShader.allocated = true;
    sFallbackShader.num_inputs = 1;
    sFallbackShader.commands[3] = SHADER_INPUT_1;
    sFallbackShader.commands[7] = SHADER_1;
}

static struct ShaderProgram* sm64nx_gfx_shader_pool_find(uint64_t hash) {
    for (size_t i = 0; i < SM64NX_GFX_SHADER_POOL_MAX; ++i) {
        if (sShaderPool[i].allocated && sShaderPool[i].hash == hash) return &sShaderPool[i];
    }
    return NULL;
}

static void sm64nx_gfx_shader_initialize(struct ShaderProgram* shader, const struct ColorCombiner* cc) {
    struct CCFeatures features;
    gfx_cc_get_features((struct ColorCombiner*)cc, &features);

    memset(shader, 0, sizeof(*shader));
    shader->allocated = true;
    shader->used_textures[0] = features.used_textures[0];
    shader->used_textures[1] = features.used_textures[1];
    shader->use_alpha = cc->cm.use_alpha;
    shader->use_fog = cc->cm.use_fog;
    shader->texture_edge = cc->cm.texture_edge;
    shader->use_dither = cc->cm.use_dither;
    shader->use_2cycle = cc->cm.use_2cycle;
    shader->light_map = cc->cm.light_map;
    shader->world_geometry = cc->cm.world_geometry;
    shader->num_inputs = (uint8_t)features.num_inputs;
    memcpy(shader->commands, cc->shader_commands, sizeof(shader->commands));
    shader->hash = cc->hash;
}

static bool sm64nx_gfx_load_shader(DkShader* shader, const void* data, uint32_t size) {
    if (data == NULL || size == 0) return false;

    const uint32_t aligned_size = sm64nx_gfx_align_u32(size, DK_SHADER_CODE_ALIGNMENT);
    if (sRenderer.code_mem_offset > SM64NX_GFX_CODE_MEM_SIZE - aligned_size) return false;

    memcpy((uint8_t*)dkMemBlockGetCpuAddr(sRenderer.code_mem) + sRenderer.code_mem_offset, data, size);

    DkShaderMaker maker;
    dkShaderMakerDefaults(&maker, sRenderer.code_mem, sRenderer.code_mem_offset);
    dkShaderInitialize(shader, &maker);
    sRenderer.code_mem_offset += aligned_size;
    return true;
}

static bool sm64nx_gfx_create_mem_block(DkMemBlock* block, uint32_t size, uint32_t flags) {
    DkMemBlockMaker maker;
    dkMemBlockMakerDefaults(&maker, sRenderer.device, sm64nx_gfx_align_u32(size, DK_MEMBLOCK_ALIGNMENT));
    maker.flags = flags;
    *block = dkMemBlockCreate(&maker);
    return *block != NULL;
}

static Sm64NxGfxTexture* sm64nx_gfx_texture_for_id(uint32_t texture_id) {
    if (texture_id == 0 || texture_id > SM64NX_GFX_TEXTURE_POOL_MAX) return NULL;
    return &sTexturePool[texture_id - 1U];
}

static Sm64NxGfxTexture* sm64nx_gfx_selected_texture(int tile) {
    if (tile < 0 || tile >= 2) return NULL;
    return sm64nx_gfx_texture_for_id(sRenderer.selected_texture_ids[tile]);
}

static Sm64NxGfxTexture* sm64nx_gfx_fallback_texture(void) {
    return sm64nx_gfx_texture_for_id(SM64NX_GFX_FALLBACK_TEXTURE_ID);
}

static bool sm64nx_gfx_ensure_texture_storage(void) {
    if (sRenderer.texture_mem != NULL) return true;
    return sm64nx_gfx_create_mem_block(&sRenderer.texture_mem,
                                       SM64NX_GFX_TEXTURE_MEM_SIZE,
                                       DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image);
}

static bool sm64nx_gfx_reserve_upload_memory(uint32_t required_size, uint32_t* upload_offset) {
    if (upload_offset == NULL || sRenderer.texture_upload_mem == NULL || required_size == 0 ||
        required_size > SM64NX_GFX_TEXTURE_UPLOAD_MEM_SIZE) {
        return false;
    }

    const uint32_t aligned_size = sm64nx_gfx_align_u32(required_size, DK_IMAGE_LINEAR_STRIDE_ALIGNMENT);
    if (aligned_size > sRenderer.texture_upload_mem_size) return false;

    for (int attempt = 0; attempt < 2; ++attempt) {
        const uint32_t offset = sm64nx_gfx_align_u32(sRenderer.texture_upload_mem_offset,
                                                      DK_IMAGE_LINEAR_STRIDE_ALIGNMENT);
        if (offset <= sRenderer.texture_upload_mem_size - aligned_size) {
            *upload_offset = offset;
            sRenderer.texture_upload_mem_offset = offset + aligned_size;
            return true;
        }

        if (attempt == 0 && sm64nx_gfx_submit_pending_and_reclaim()) continue;
        break;
    }

    return false;
}

static bool sm64nx_gfx_upload_rgba_texture(const uint8_t* rgba, int width, int height) {
    if (!sRenderer.initialized || rgba == NULL || width <= 0 || height <= 0) return false;

    Sm64NxGfxTexture* texture = sm64nx_gfx_selected_texture(sRenderer.current_texture_tile);
    if (texture == NULL) return false;

    const uint64_t raw_size_64 = (uint64_t)(uint32_t)width * (uint64_t)(uint32_t)height * 4U;
    if (raw_size_64 == 0 || raw_size_64 > UINT32_MAX) return false;
    const uint32_t raw_size = (uint32_t)raw_size_64;

    DkImageLayoutMaker layout_maker;
    dkImageLayoutMakerDefaults(&layout_maker, sRenderer.device);
    layout_maker.format = DkImageFormat_RGBA8_Unorm;
    layout_maker.dimensions[0] = (uint32_t)width;
    layout_maker.dimensions[1] = (uint32_t)height;

    DkImageLayout layout;
    dkImageLayoutInitialize(&layout, &layout_maker);
    const uint64_t layout_size_64 = dkImageLayoutGetSize(&layout);
    if (layout_size_64 == 0 || layout_size_64 > UINT32_MAX) return false;

    const uint32_t alignment = dkImageLayoutGetAlignment(&layout);
    const uint32_t texture_size = sm64nx_gfx_align_u32(layout_size_64, alignment);
    if (texture_size > SM64NX_GFX_TEXTURE_MEM_SIZE || !sm64nx_gfx_ensure_texture_storage()) return false;

    uint32_t texture_offset = texture->storage_offset;
    if (!texture->valid || texture->storage_size < texture_size ||
        texture->storage_alignment < alignment || (texture_offset & (alignment - 1U)) != 0) {
        texture_offset = sm64nx_gfx_align_u32(sRenderer.texture_mem_offset, alignment);
        if (texture_offset > SM64NX_GFX_TEXTURE_MEM_SIZE - texture_size) return false;
        texture->storage_offset = texture_offset;
        texture->storage_size = texture_size;
        texture->storage_alignment = alignment;
        sRenderer.texture_mem_offset = texture_offset + texture_size;
    }

    uint32_t upload_offset;
    if (!sm64nx_gfx_reserve_upload_memory(raw_size, &upload_offset)) return false;
    memcpy(sm64nx_gfx_transient_cpu_addr(sRenderer.texture_upload_mem,
                                         SM64NX_GFX_TEXTURE_UPLOAD_MEM_SIZE,
                                         upload_offset),
           rgba, raw_size);

    dkImageInitialize(&texture->image, &layout, sRenderer.texture_mem, texture_offset);
    DkImageView image_view;
    dkImageViewDefaults(&image_view, &texture->image);

    const DkCopyBuf source = {
        sm64nx_gfx_transient_gpu_addr(sRenderer.texture_upload_mem,
                                      SM64NX_GFX_TEXTURE_UPLOAD_MEM_SIZE,
                                      upload_offset),
        0,
        0,
    };
    const DkImageRect destination = { 0, 0, 0, (uint32_t)width, (uint32_t)height, 1 };
    dkCmdBufCopyBufferToImage(sRenderer.command_buffer, &source, &image_view, &destination, 0);
    texture->valid = true;
    sRenderer.texture_upload_pending = true;

    // The fallback texture is created before a frame exists. It must be visible
    // before the first descriptor can reference it; all in-frame uploads stay batched.
    if (!sRenderer.frame_active) return sm64nx_gfx_submit_pending_and_reclaim();
    return true;
}

static DkWrapMode sm64nx_gfx_wrap_mode(uint32_t mode) {
    if ((mode & SM64NX_GFX_TX_CLAMP) != 0) return DkWrapMode_ClampToEdge;
    return (mode & SM64NX_GFX_TX_MIRROR) != 0 ? DkWrapMode_MirroredRepeat : DkWrapMode_Repeat;
}

static bool sm64nx_gfx_reserve_draw_resources(uint32_t vertex_size, Sm64NxGfxDrawAllocation* allocation) {
    for (int attempt = 0; attempt < 2; ++attempt) {
        const uint32_t uniform_offset = sm64nx_gfx_align_u32(sRenderer.vertex_mem_offset,
                                                             DK_UNIFORM_BUF_ALIGNMENT);
        const uint32_t uniform_size = sm64nx_gfx_align_u32(sizeof(Sm64NxGfxCombinerUniform),
                                                           DK_UNIFORM_BUF_ALIGNMENT);
        const uint32_t vertex_offset = sm64nx_gfx_align_u32((uint64_t)uniform_offset + uniform_size, 16U);
        const uint64_t vertex_end = (uint64_t)vertex_offset + vertex_size;
        const uint32_t descriptor_offset = sm64nx_gfx_align_u32(sRenderer.descriptor_mem_offset,
                                                                 DK_IMAGE_DESCRIPTOR_ALIGNMENT);
        const uint64_t descriptor_end = (uint64_t)descriptor_offset + sizeof(Sm64NxGfxDescriptorSet);

        if (vertex_end <= SM64NX_GFX_VERTEX_MEM_SIZE &&
            descriptor_end <= SM64NX_GFX_DESCRIPTOR_MEM_SIZE) {
            allocation->uniform_offset = uniform_offset;
            allocation->uniform_size = uniform_size;
            allocation->vertex_offset = vertex_offset;
            allocation->descriptor_offset = descriptor_offset;
            sRenderer.vertex_mem_offset = sm64nx_gfx_align_u32(vertex_end, 16U);
            sRenderer.descriptor_mem_offset = sm64nx_gfx_align_u32(descriptor_end,
                                                                   DK_IMAGE_DESCRIPTOR_ALIGNMENT);
            return true;
        }

        if (attempt == 0 && sm64nx_gfx_submit_pending_and_reclaim()) continue;
        break;
    }
    return false;
}

static void sm64nx_gfx_bind_render_target(void) {
    if (sRenderer.render_target_bound) return;
    DkImageView color_view;
    DkImageView depth_view;
    dkImageViewDefaults(&color_view, &sRenderer.framebuffers[sRenderer.acquired_slot]);
    dkImageViewDefaults(&depth_view, &sRenderer.depth_buffer);
    dkCmdBufBindRenderTarget(sRenderer.command_buffer, &color_view, &depth_view);
    sRenderer.render_target_bound = true;
}

static bool sm64nx_gfx_write_descriptor_set(const Sm64NxGfxDrawAllocation* allocation,
                                             const struct ShaderProgram* shader) {
    Sm64NxGfxDescriptorSet set = { 0 };

    for (int tile = 0; tile < 2; ++tile) {
        Sm64NxGfxTexture* texture = sm64nx_gfx_selected_texture(tile);
        if (texture == NULL || !texture->valid || !sTextureBackendEnabled) {
            if (shader->used_textures[tile] && sTextureBackendEnabled && !sRenderer.missing_texture_logged) {
                sm64nx_append_log_line("graphics: missing texture replaced with fallback");
                sRenderer.missing_texture_logged = true;
            }
            texture = sm64nx_gfx_fallback_texture();
        }
        if (texture == NULL || !texture->valid) return false;

        DkImageView image_view;
        dkImageViewDefaults(&image_view, &texture->image);
        dkImageDescriptorInitialize(&set.images[tile], &image_view, false, false);

        DkSampler sampler;
        dkSamplerDefaults(&sampler);
        sampler.minFilter = sRenderer.sampler_linear[tile] ? DkFilter_Linear : DkFilter_Nearest;
        sampler.magFilter = sRenderer.sampler_linear[tile] ? DkFilter_Linear : DkFilter_Nearest;
        sampler.wrapMode[0] = sm64nx_gfx_wrap_mode(sRenderer.sampler_cms[tile]);
        sampler.wrapMode[1] = sm64nx_gfx_wrap_mode(sRenderer.sampler_cmt[tile]);
        sampler.wrapMode[2] = DkWrapMode_ClampToEdge;
        dkSamplerDescriptorInitialize(&set.samplers[tile], &sampler);
    }

    const DkGpuAddr descriptor_address =
        sm64nx_gfx_transient_gpu_addr(sRenderer.descriptor_mem,
                                      SM64NX_GFX_DESCRIPTOR_MEM_SIZE,
                                      allocation->descriptor_offset);
    memcpy(sm64nx_gfx_transient_cpu_addr(sRenderer.descriptor_mem,
                                         SM64NX_GFX_DESCRIPTOR_MEM_SIZE,
                                         allocation->descriptor_offset),
           &set, sizeof(set));

    // Descriptor memory is mapped uncached and protected by the transient
    // fence ring. One cache invalidation per command slice is sufficient; each
    // draw receives a distinct descriptor address within that slice.
    if (!sRenderer.descriptor_cache_invalidated) {
        dkCmdBufBarrier(sRenderer.command_buffer, DkBarrier_None, DkInvalidateFlags_Descriptors);
        sRenderer.descriptor_cache_invalidated = true;
    }
    dkCmdBufBindImageDescriptorSet(sRenderer.command_buffer, descriptor_address, 2);
    dkCmdBufBindSamplerDescriptorSet(sRenderer.command_buffer,
                                     descriptor_address + offsetof(Sm64NxGfxDescriptorSet, samplers),
                                     2);
    const DkResHandle handles[2] = { dkMakeTextureHandle(0, 0), dkMakeTextureHandle(1, 1) };
    dkCmdBufBindTextures(sRenderer.command_buffer, DkStage_Fragment, 0, handles, 2);

    return true;
}

static void sm64nx_gfx_write_uniform(const Sm64NxGfxDrawAllocation* allocation,
                                     const struct ShaderProgram* shader) {
    uint8_t* uniform_memory = sm64nx_gfx_transient_cpu_addr(sRenderer.vertex_mem,
                                                             SM64NX_GFX_VERTEX_MEM_SIZE,
                                                             allocation->uniform_offset);
    memset(uniform_memory, 0, allocation->uniform_size);
    Sm64NxGfxCombinerUniform* uniform = (Sm64NxGfxCombinerUniform*)uniform_memory;

    for (int i = 0; i < SHADER_CMD_LENGTH; ++i) uniform->commands[i / 4][i % 4] = shader->commands[i];
    uniform->options[0] = shader->use_alpha;
    uniform->options[1] = shader->use_fog;
    uniform->options[2] = shader->texture_edge;
    uniform->options[3] = shader->use_2cycle;
    uniform->texture_options[0] = shader->used_textures[0];
    uniform->texture_options[1] = shader->used_textures[1];
    uniform->texture_options[2] = shader->light_map;
    uniform->texture_options[3] = shader->use_dither;
    uniform->effect_options[0] = shader->world_geometry;
    uniform->effect_options[1] = shader->num_inputs;
    uniform->light_map_color[0] = gVertexColor[0] / 255.0f;
    uniform->light_map_color[1] = gVertexColor[1] / 255.0f;
    uniform->light_map_color[2] = gVertexColor[2] / 255.0f;
    uniform->light_map_color[3] = 1.0f;
    for (int i = 0; i < SM64NX_GFX_SHADER_FLAG_COUNT; ++i) {
        uniform->shader_flags[i] = gShaderFlags[i];
        uniform->shader_values[i] = gShaderFlagValues[i];
    }
    uniform->frame[0] = (float)sRenderer.presented_frames;
}

static bool sm64nx_gfx_write_vertices(float source[], size_t source_length, size_t triangle_count,
                                      const struct ShaderProgram* shader,
                                      const Sm64NxGfxDrawAllocation* allocation) {
    const size_t vertex_count = triangle_count * 3U;
    const size_t input_floats = shader->use_alpha ? 4U : 3U;
    size_t cursor = 4U;
    size_t texture_offsets[2] = { SIZE_MAX, SIZE_MAX };
    for (int tile = 0; tile < 2; ++tile) {
        if (shader->used_textures[tile]) {
            texture_offsets[tile] = cursor;
            cursor += 2U;
        }
    }
    const size_t fog_offset = shader->use_fog ? cursor : SIZE_MAX;
    if (shader->use_fog) cursor += 4U;
    const size_t light_map_offset = shader->light_map ? cursor : SIZE_MAX;
    if (shader->light_map) cursor += 2U;
    const size_t input_offset = cursor;
    cursor += (size_t)shader->num_inputs * input_floats;
    const size_t stride = cursor;

    if (vertex_count == 0 || stride == 0 || vertex_count > SIZE_MAX / stride ||
        source_length < vertex_count * stride) {
        return false;
    }

    Sm64NxGfxCombinerVertex* vertices =
        (Sm64NxGfxCombinerVertex*)sm64nx_gfx_transient_cpu_addr(sRenderer.vertex_mem,
                                                                 SM64NX_GFX_VERTEX_MEM_SIZE,
                                                                 allocation->vertex_offset);
    memset(vertices, 0, vertex_count * sizeof(*vertices));

    for (size_t i = 0; i < vertex_count; ++i) {
        const float* vertex = &source[i * stride];
        memcpy(vertices[i].position, vertex, 4U * sizeof(float));
        for (int tile = 0; tile < 2; ++tile) {
            if (texture_offsets[tile] != SIZE_MAX) {
                memcpy(vertices[i].texcoord[tile], &vertex[texture_offsets[tile]], 2U * sizeof(float));
            }
        }
        if (fog_offset != SIZE_MAX) memcpy(vertices[i].fog, &vertex[fog_offset], 4U * sizeof(float));
        if (light_map_offset != SIZE_MAX) {
            memcpy(vertices[i].light_map, &vertex[light_map_offset], 2U * sizeof(float));
        }
        for (uint8_t input = 0; input < 8U; ++input) vertices[i].inputs[input][3] = 1.0f;
        for (uint8_t input = 0; input < shader->num_inputs && input < 8U; ++input) {
            memcpy(vertices[i].inputs[input],
                   &vertex[input_offset + (size_t)input * input_floats],
                   input_floats * sizeof(float));
        }
    }
    return true;
}

static void gfx_switch_renderer_unload_shader(struct ShaderProgram* old_program) {
    if (sRenderer.active_shader == old_program) sRenderer.active_shader = &sFallbackShader;
}

static void gfx_switch_renderer_load_shader(struct ShaderProgram* program) {
    sRenderer.active_shader = program != NULL ? program : &sFallbackShader;
}

static struct ShaderProgram* gfx_switch_renderer_create_and_load_new_shader(struct ColorCombiner* cc) {
    if (cc == NULL) {
        sRenderer.active_shader = &sFallbackShader;
        return &sFallbackShader;
    }

    struct ShaderProgram* shader = sm64nx_gfx_shader_pool_find(cc->hash);
    if (shader == NULL) {
        for (size_t i = 0; i < SM64NX_GFX_SHADER_POOL_MAX; ++i) {
            if (!sShaderPool[i].allocated) {
                shader = &sShaderPool[i];
                sm64nx_gfx_shader_initialize(shader, cc);
                break;
            }
        }
    }
    if (shader == NULL) shader = &sFallbackShader;
    sRenderer.active_shader = shader;
    return shader;
}

static struct ShaderProgram* gfx_switch_renderer_lookup_shader(struct ColorCombiner* cc) {
    return cc != NULL ? sm64nx_gfx_shader_pool_find(cc->hash) : &sFallbackShader;
}

static void gfx_switch_renderer_shader_get_info(struct ShaderProgram* program, uint8_t* num_inputs,
                                                bool used_textures[2]) {
    const struct ShaderProgram* shader = program != NULL ? program : &sFallbackShader;
    *num_inputs = shader->num_inputs;
    used_textures[0] = shader->used_textures[0];
    used_textures[1] = shader->used_textures[1];
}

static uint32_t gfx_switch_renderer_new_texture(void) {
    if (sRenderer.next_texture_id <= SM64NX_GFX_FALLBACK_TEXTURE_ID) {
        sRenderer.next_texture_id = SM64NX_GFX_FALLBACK_TEXTURE_ID + 1U;
    }
    if (sRenderer.next_texture_id > SM64NX_GFX_TEXTURE_POOL_MAX) return 0;
    return sRenderer.next_texture_id++;
}

static void gfx_switch_renderer_select_texture(int tile, uint32_t texture_id) {
    if (tile < 0 || tile >= 2) return;
    sRenderer.current_texture_tile = tile;
    sRenderer.selected_texture_ids[tile] = texture_id;
    Sm64NxGfxTexture* texture = sm64nx_gfx_texture_for_id(texture_id);
    sRenderer.rgba_texture_ready = texture != NULL && texture->valid;
}

static void gfx_switch_renderer_upload_texture(const uint8_t* rgba, int width, int height) {
    if (rgba == NULL || width <= 0 || height <= 0 || sRenderer.current_texture_tile < 0) return;

    sRenderer.texture_uploads++;
    sRenderer.texture_upload_width = width;
    sRenderer.texture_upload_height = height;
    if (!sTextureBackendEnabled) {
        sRenderer.texture_backend_skipped = true;
        sRenderer.rgba_texture_ready = true;
        return;
    }

    if (!sm64nx_gfx_upload_rgba_texture(rgba, width, height)) {
        sm64nx_gfx_mark_error("graphics: texture upload failed");
        return;
    }
    sRenderer.rgba_texture_ready = true;
}

static void gfx_switch_renderer_set_sampler_parameters(int sampler, bool linear_filter,
                                                       uint32_t cms, uint32_t cmt) {
    if (sampler < 0 || sampler >= 2) return;
    sRenderer.sampler_updates++;
    sRenderer.sampler_linear[sampler] = linear_filter;
    sRenderer.sampler_cms[sampler] = cms;
    sRenderer.sampler_cmt[sampler] = cmt;
    if (!sTextureBackendEnabled) sRenderer.texture_backend_skipped = true;
}

static void gfx_switch_renderer_set_depth_test(bool enabled) {
    sRenderer.depth_test = enabled;
}

static void gfx_switch_renderer_set_depth_mask(bool enabled) {
    sRenderer.depth_mask = enabled;
}

static void gfx_switch_renderer_set_zmode_decal(bool enabled) {
    sRenderer.zmode_decal = enabled;
}

static void gfx_switch_renderer_set_viewport(int x, int y, int width, int height) {
    sRenderer.viewport[0] = x;
    sRenderer.viewport[1] = y;
    sRenderer.viewport[2] = width;
    sRenderer.viewport[3] = height;
    sRenderer.viewport_set = width > 0 && height > 0;
}

static void gfx_switch_renderer_set_scissor(int x, int y, int width, int height) {
    sRenderer.scissor[0] = x;
    sRenderer.scissor[1] = y;
    sRenderer.scissor[2] = width;
    sRenderer.scissor[3] = height;
    sRenderer.scissor_set = width > 0 && height > 0;
}

static void gfx_switch_renderer_set_use_alpha(bool enabled) {
    sRenderer.alpha_blend = enabled;
}

static DkScissor sm64nx_gfx_current_scissor(void) {
    int x = sRenderer.scissor_set ? sRenderer.scissor[0] : 0;
    int y = sRenderer.scissor_set ? sRenderer.scissor[1] : 0;
    int width = sRenderer.scissor_set ? sRenderer.scissor[2] : (int)SM64NX_GFX_FB_WIDTH;
    int height = sRenderer.scissor_set ? sRenderer.scissor[3] : (int)SM64NX_GFX_FB_HEIGHT;
    if (x < 0) { width += x; x = 0; }
    if (y < 0) { height += y; y = 0; }
    if (x + width > (int)SM64NX_GFX_FB_WIDTH) width = (int)SM64NX_GFX_FB_WIDTH - x;
    if (y + height > (int)SM64NX_GFX_FB_HEIGHT) height = (int)SM64NX_GFX_FB_HEIGHT - y;
    if (width < 0) width = 0;
    if (height < 0) height = 0;
    return (DkScissor){ (uint32_t)x, (uint32_t)y, (uint32_t)width, (uint32_t)height };
}

static void sm64nx_gfx_bind_draw_state(void) {
    const int viewport_values[4] = {
        sRenderer.viewport_set ? sRenderer.viewport[0] : 0,
        sRenderer.viewport_set ? sRenderer.viewport[1] : 0,
        sRenderer.viewport_set ? sRenderer.viewport[2] : (int)SM64NX_GFX_FB_WIDTH,
        sRenderer.viewport_set ? sRenderer.viewport[3] : (int)SM64NX_GFX_FB_HEIGHT,
    };
    const DkViewport viewport = {
        (float)viewport_values[0], (float)viewport_values[1],
        (float)viewport_values[2], (float)viewport_values[3], 0.0f, 1.0f,
    };
    const DkScissor scissor = sm64nx_gfx_current_scissor();
    const int scissor_values[4] = {
        (int)scissor.x, (int)scissor.y, (int)scissor.width, (int)scissor.height,
    };
    const bool bind_static = !sRenderer.pipeline_bound;

    sm64nx_gfx_bind_render_target();

    if (bind_static) {
        const DkShader* shaders[] = { &sRenderer.combiner_vertex_shader, &sRenderer.combiner_fragment_shader };
        DkColorWriteState color_write;
        DkBlendState blend;
        dkColorWriteStateDefaults(&color_write);
        dkBlendStateDefaults(&blend);
        dkCmdBufBindShaders(sRenderer.command_buffer, DkStageFlag_GraphicsMask, shaders, 2);
        dkCmdBufBindColorWriteState(sRenderer.command_buffer, &color_write);
        dkCmdBufBindBlendState(sRenderer.command_buffer, 0, &blend);
        dkCmdBufBindVtxAttribState(sRenderer.command_buffer, sCombinerVertexAttributes,
                                   sizeof(sCombinerVertexAttributes) / sizeof(sCombinerVertexAttributes[0]));
        dkCmdBufBindVtxBufferState(sRenderer.command_buffer, &sCombinerVertexBufferState, 1);
    }

    if (bind_static || memcmp(sRenderer.bound_viewport, viewport_values, sizeof(viewport_values)) != 0) {
        dkCmdBufSetViewports(sRenderer.command_buffer, 0, &viewport, 1);
        memcpy(sRenderer.bound_viewport, viewport_values, sizeof(viewport_values));
    }
    if (bind_static || memcmp(sRenderer.bound_scissor, scissor_values, sizeof(scissor_values)) != 0) {
        dkCmdBufSetScissors(sRenderer.command_buffer, 0, &scissor, 1);
        memcpy(sRenderer.bound_scissor, scissor_values, sizeof(scissor_values));
    }
    if (bind_static || sRenderer.bound_zmode_decal != sRenderer.zmode_decal) {
        DkRasterizerState rasterizer;
        dkRasterizerStateDefaults(&rasterizer);
        rasterizer.cullMode = DkFace_None;
        rasterizer.depthBiasEnableMask = sRenderer.zmode_decal ? DkFace_FrontAndBack : DkFace_None;
        dkCmdBufBindRasterizerState(sRenderer.command_buffer, &rasterizer);
        dkCmdBufSetDepthBias(sRenderer.command_buffer,
                             sRenderer.zmode_decal ? -2.0f : 0.0f,
                             0.0f,
                             sRenderer.zmode_decal ? -2.0f : 0.0f);
        sRenderer.bound_zmode_decal = sRenderer.zmode_decal;
    }
    if (bind_static || sRenderer.bound_alpha_blend != sRenderer.alpha_blend) {
        DkColorState color;
        dkColorStateDefaults(&color);
        dkColorStateSetBlendEnable(&color, 0, sRenderer.alpha_blend);
        dkCmdBufBindColorState(sRenderer.command_buffer, &color);
        sRenderer.bound_alpha_blend = sRenderer.alpha_blend;
    }
    if (bind_static || sRenderer.bound_depth_test != sRenderer.depth_test ||
        sRenderer.bound_depth_mask != sRenderer.depth_mask) {
        DkDepthStencilState depth;
        dkDepthStencilStateDefaults(&depth);
        depth.depthTestEnable = sRenderer.depth_test;
        depth.depthWriteEnable = sRenderer.depth_mask;
        depth.depthCompareOp = DkCompareOp_Lequal;
        dkCmdBufBindDepthStencilState(sRenderer.command_buffer, &depth);
        sRenderer.bound_depth_test = sRenderer.depth_test;
        sRenderer.bound_depth_mask = sRenderer.depth_mask;
    }

    sRenderer.pipeline_bound = true;
}

static void gfx_switch_renderer_draw_triangles(float source[], size_t source_length,
                                               size_t triangle_count) {
    if (!sRenderer.initialized || !sRenderer.frame_active || source == NULL || triangle_count == 0) return;

    const struct ShaderProgram* shader =
        sRenderer.active_shader != NULL ? sRenderer.active_shader : &sFallbackShader;
    if (shader->num_inputs > 8U || triangle_count > UINT32_MAX / 3U) {
        sm64nx_gfx_mark_error("graphics: unsupported combiner vertex layout");
        return;
    }

    const size_t vertex_count = triangle_count * 3U;
    const uint64_t vertex_size_64 = vertex_count * sizeof(Sm64NxGfxCombinerVertex);
    if (vertex_size_64 > UINT32_MAX || vertex_size_64 > SM64NX_GFX_VERTEX_MEM_SIZE) {
        sm64nx_gfx_mark_error("graphics: vertex batch exceeds transient memory");
        return;
    }

    Sm64NxGfxDrawAllocation allocation;
    if (!sm64nx_gfx_reserve_draw_resources((uint32_t)vertex_size_64, &allocation) ||
        !sm64nx_gfx_write_vertices(source, source_length, triangle_count, shader, &allocation)) {
        sm64nx_gfx_mark_error("graphics: invalid or oversized vertex batch");
        return;
    }
    sm64nx_gfx_write_uniform(&allocation, shader);

    sm64nx_gfx_flush_texture_uploads();
    sm64nx_gfx_bind_draw_state();
    if (!sm64nx_gfx_write_descriptor_set(&allocation, shader)) {
        sm64nx_gfx_mark_error("graphics: texture descriptor setup failed");
        return;
    }

    dkCmdBufBindUniformBuffer(sRenderer.command_buffer,
                              DkStage_Fragment,
                              0,
                              sm64nx_gfx_transient_gpu_addr(sRenderer.vertex_mem,
                                                            SM64NX_GFX_VERTEX_MEM_SIZE,
                                                            allocation.uniform_offset),
                              allocation.uniform_size);
    dkCmdBufBindVtxBuffer(sRenderer.command_buffer,
                          0,
                          sm64nx_gfx_transient_gpu_addr(sRenderer.vertex_mem,
                                                        SM64NX_GFX_VERTEX_MEM_SIZE,
                                                        allocation.vertex_offset),
                          (uint32_t)vertex_size_64);
    dkCmdBufDraw(sRenderer.command_buffer, DkPrimitive_Triangles, (uint32_t)vertex_count, 1, 0, 0);

    const bool textured = shader->used_textures[0] || shader->used_textures[1];
    sRenderer.draw_triangle_calls++;
    sRenderer.drawn_triangles += (int)triangle_count;
    sRenderer.dynamic_vbo_ready = true;
    if (textured) {
        sRenderer.textured_triangles += (int)triangle_count;
        if (sTextureBackendEnabled) sRenderer.rgba_texture_triangle_drawn = true;
        else {
            sRenderer.skipped_textured_triangles += (int)triangle_count;
            sRenderer.texture_backend_skipped = true;
        }
    }
}

static bool gfx_switch_renderer_z_is_from_0_to_1(void) {
    return true;
}

static void sm64nx_gfx_init_deko(void) {
    sm64nx_append_log_line("graphics: deko init begin");
    sm64nx_gfx_destroy(false);
    sm64nx_gfx_shader_pool_reset();

    DkDeviceMaker device_maker;
    dkDeviceMakerDefaults(&device_maker);
    sRenderer.device = dkDeviceCreate(&device_maker);
    if (sRenderer.device == NULL) {
        sm64nx_gfx_mark_error("graphics: device creation failed");
        return;
    }

    DkImageLayoutMaker framebuffer_maker;
    dkImageLayoutMakerDefaults(&framebuffer_maker, sRenderer.device);
    framebuffer_maker.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent |
                              DkImageFlags_HwCompression;
    framebuffer_maker.format = DkImageFormat_RGBA8_Unorm;
    framebuffer_maker.dimensions[0] = SM64NX_GFX_FB_WIDTH;
    framebuffer_maker.dimensions[1] = SM64NX_GFX_FB_HEIGHT;
    DkImageLayout framebuffer_layout;
    dkImageLayoutInitialize(&framebuffer_layout, &framebuffer_maker);
    const uint32_t framebuffer_alignment = dkImageLayoutGetAlignment(&framebuffer_layout);
    const uint32_t framebuffer_size = sm64nx_gfx_align_u32(dkImageLayoutGetSize(&framebuffer_layout),
                                                            framebuffer_alignment);
    if (!sm64nx_gfx_create_mem_block(&sRenderer.framebuffer_mem,
                                      SM64NX_GFX_FB_COUNT * framebuffer_size,
                                      DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image)) {
        sm64nx_gfx_mark_error("graphics: framebuffer memory creation failed");
        return;
    }

    const DkImage* swapchain_images[SM64NX_GFX_FB_COUNT];
    for (uint32_t i = 0; i < SM64NX_GFX_FB_COUNT; ++i) {
        dkImageInitialize(&sRenderer.framebuffers[i], &framebuffer_layout,
                          sRenderer.framebuffer_mem, i * framebuffer_size);
        swapchain_images[i] = &sRenderer.framebuffers[i];
    }

    DkImageLayoutMaker depth_maker;
    dkImageLayoutMakerDefaults(&depth_maker, sRenderer.device);
    depth_maker.flags = DkImageFlags_UsageRender | DkImageFlags_HwCompression;
    depth_maker.format = DkImageFormat_Z24S8;
    depth_maker.dimensions[0] = SM64NX_GFX_FB_WIDTH;
    depth_maker.dimensions[1] = SM64NX_GFX_FB_HEIGHT;
    DkImageLayout depth_layout;
    dkImageLayoutInitialize(&depth_layout, &depth_maker);
    const uint32_t depth_size = sm64nx_gfx_align_u32(dkImageLayoutGetSize(&depth_layout),
                                                      dkImageLayoutGetAlignment(&depth_layout));
    if (!sm64nx_gfx_create_mem_block(&sRenderer.depth_mem, depth_size,
                                      DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image)) {
        sm64nx_gfx_mark_error("graphics: depth memory creation failed");
        return;
    }
    dkImageInitialize(&sRenderer.depth_buffer, &depth_layout, sRenderer.depth_mem, 0);

    DkSwapchainMaker swapchain_maker;
    dkSwapchainMakerDefaults(&swapchain_maker, sRenderer.device, nwindowGetDefault(),
                             swapchain_images, SM64NX_GFX_FB_COUNT);
    sRenderer.swapchain = dkSwapchainCreate(&swapchain_maker);
    if (sRenderer.swapchain == NULL) {
        sm64nx_gfx_mark_error("graphics: swapchain creation failed");
        return;
    }

    if (!sm64nx_gfx_create_mem_block(&sRenderer.code_mem, SM64NX_GFX_CODE_MEM_SIZE,
                                      DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached |
                                      DkMemBlockFlags_Code) ||
        !sm64nx_gfx_load_shader(&sRenderer.triangle_vertex_shader, triangle_vsh_dksh,
                                triangle_vsh_dksh_size) ||
        !sm64nx_gfx_load_shader(&sRenderer.color_vertex_shader, vbo_color_vsh_dksh,
                                vbo_color_vsh_dksh_size) ||
        !sm64nx_gfx_load_shader(&sRenderer.combiner_vertex_shader, vbo_texture_vsh_dksh,
                                vbo_texture_vsh_dksh_size) ||
        !sm64nx_gfx_load_shader(&sRenderer.color_fragment_shader, color_fsh_dksh,
                                color_fsh_dksh_size) ||
        !sm64nx_gfx_load_shader(&sRenderer.combiner_fragment_shader, texture_fsh_dksh,
                                texture_fsh_dksh_size)) {
        sm64nx_gfx_mark_error("graphics: shader loading failed");
        return;
    }

    if (!sm64nx_gfx_create_mem_block(&sRenderer.vertex_mem,
                                      SM64NX_GFX_VERTEX_MEM_SIZE * SM64NX_GFX_TRANSIENT_SLICE_COUNT,
                                      DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached) ||
        !sm64nx_gfx_create_mem_block(&sRenderer.descriptor_mem,
                                      SM64NX_GFX_DESCRIPTOR_MEM_SIZE * SM64NX_GFX_TRANSIENT_SLICE_COUNT,
                                      DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached) ||
        !sm64nx_gfx_create_mem_block(&sRenderer.texture_upload_mem,
                                      SM64NX_GFX_TEXTURE_UPLOAD_MEM_SIZE * SM64NX_GFX_TRANSIENT_SLICE_COUNT,
                                      DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached) ||
        !sm64nx_gfx_create_mem_block(&sRenderer.command_mem,
                                      SM64NX_GFX_COMMAND_MEM_SIZE * SM64NX_GFX_TRANSIENT_SLICE_COUNT,
                                      DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached)) {
        sm64nx_gfx_mark_error("graphics: transient memory creation failed");
        return;
    }
    sRenderer.texture_upload_mem_size = SM64NX_GFX_TEXTURE_UPLOAD_MEM_SIZE;

    DkCmdBufMaker command_maker;
    dkCmdBufMakerDefaults(&command_maker, sRenderer.device);
    for (uint32_t i = 0; i < SM64NX_GFX_TRANSIENT_SLICE_COUNT; ++i) {
        sRenderer.command_buffers[i] = dkCmdBufCreate(&command_maker);
        if (sRenderer.command_buffers[i] == NULL) {
            sm64nx_gfx_mark_error("graphics: command buffer creation failed");
            return;
        }
    }
    sRenderer.transient_slice = 0;
    sRenderer.command_buffer = sRenderer.command_buffers[0];
    sRenderer.next_transient_slice = 0;
    sm64nx_gfx_reset_transient_memory();

    DkQueueMaker queue_maker;
    dkQueueMakerDefaults(&queue_maker, sRenderer.device);
    queue_maker.flags = DkQueueFlags_Graphics;
    sRenderer.queue = dkQueueCreate(&queue_maker);
    if (sRenderer.queue == NULL) {
        sm64nx_gfx_mark_error("graphics: queue creation failed");
        return;
    }

    sRenderer.initialized = true;
    sRenderer.active_shader = &sFallbackShader;
    sRenderer.current_texture_tile = 0;
    sRenderer.selected_texture_ids[0] = SM64NX_GFX_FALLBACK_TEXTURE_ID;
    const uint8_t white_pixel[4] = { 255, 255, 255, 255 };
    if (!sm64nx_gfx_upload_rgba_texture(white_pixel, 1, 1)) {
        sm64nx_gfx_mark_error("graphics: fallback texture creation failed");
        return;
    }
    sRenderer.current_texture_tile = -1;
    sRenderer.selected_texture_ids[0] = 0;
    sRenderer.rgba_texture_ready = false;
    sm64nx_append_log_line("graphics: deko init complete");
}

static void gfx_switch_renderer_init(void) {
    sm64nx_gfx_shader_pool_reset();
    if (sRendererEnabled) sm64nx_gfx_init_deko();
}

static void gfx_switch_renderer_on_resize(void) {
}

static void gfx_switch_renderer_start_frame(void) {
    if (!sRenderer.initialized || sRenderer.frame_active) return;
    if (sRenderer.presented_frames == 0) sm64nx_append_log_line("graphics: first frame begin");

    const uint64_t frame_start_ms = sm64nx_ticks_ms();
    sRenderer.acquired_slot = dkQueueAcquireImage(sRenderer.queue, sRenderer.swapchain);
    sRenderer.frame_acquire_wait_ms = sm64nx_ticks_ms() - frame_start_ms;
    if (sRenderer.acquired_slot < 0 || sRenderer.acquired_slot >= (int)SM64NX_GFX_FB_COUNT) {
        sm64nx_gfx_mark_error("graphics: framebuffer acquisition failed");
        return;
    }
    if (!sm64nx_gfx_select_transient_slice()) {
        sm64nx_gfx_mark_error("graphics: transient frame slice unavailable");
        return;
    }
    if (sRenderer.presented_frames == 0) sm64nx_append_log_line("graphics: first frame acquired");

    sm64nx_gfx_bind_render_target();
    const DkViewport viewport = { 0.0f, 0.0f, (float)SM64NX_GFX_FB_WIDTH,
                                  (float)SM64NX_GFX_FB_HEIGHT, 0.0f, 1.0f };
    const DkScissor scissor = { 0, 0, SM64NX_GFX_FB_WIDTH, SM64NX_GFX_FB_HEIGHT };
    dkCmdBufSetViewports(sRenderer.command_buffer, 0, &viewport, 1);
    dkCmdBufSetScissors(sRenderer.command_buffer, 0, &scissor, 1);
    dkCmdBufClearColorFloat(sRenderer.command_buffer, 0, DkColorMask_RGBA, 0.0f, 0.0f, 0.0f, 1.0f);
    dkCmdBufClearDepthStencil(sRenderer.command_buffer, true, 1.0f, 0xFF, 0);

    sRenderer.frame_active = true;
    sRenderer.frame_setup_ready = true;
    sRenderer.frame_draw_calls_start = (uint32_t)sRenderer.draw_triangle_calls;
    sRenderer.frame_texture_uploads_start = (uint32_t)sRenderer.texture_uploads;
    sRenderer.frame_segments = 0;
    sRenderer.frame_start_ms = frame_start_ms;
    if (sRenderer.presented_frames == 0) sm64nx_append_log_line("graphics: first frame recording");
}

static void gfx_switch_renderer_end_frame(void) {
}

static void sm64nx_gfx_log_frame_stats(void) {
    const uint64_t now = sm64nx_ticks_ms();
    if (sRenderer.stats_window_start_ms == 0) sRenderer.stats_window_start_ms = now;

    sRenderer.stats_window_frames++;
    sRenderer.stats_window_draw_calls +=
        (uint32_t)sRenderer.draw_triangle_calls - sRenderer.frame_draw_calls_start;
    sRenderer.stats_window_texture_uploads +=
        (uint32_t)sRenderer.texture_uploads - sRenderer.frame_texture_uploads_start;
    sRenderer.stats_window_segments += sRenderer.frame_segments;
    sRenderer.stats_window_cpu_ms += now - sRenderer.frame_start_ms;
    sRenderer.stats_window_acquire_wait_ms += sRenderer.frame_acquire_wait_ms;

    const uint64_t elapsed_ms = now - sRenderer.stats_window_start_ms;
    if (elapsed_ms < 2000 || sRenderer.stats_window_frames == 0) return;

    char line[256];
    const uint64_t frames = sRenderer.stats_window_frames;
    const uint64_t fps = (frames * 1000U + elapsed_ms / 2U) / elapsed_ms;
    snprintf(line, sizeof(line),
             "graphics: %llu fps, %llu draws/frame, %llu uploads/frame, %llu frame splits, "
             "%llums cpu/frame, %llums acquire/frame",
             (unsigned long long)fps,
             (unsigned long long)(sRenderer.stats_window_draw_calls / frames),
             (unsigned long long)(sRenderer.stats_window_texture_uploads / frames),
             (unsigned long long)sRenderer.stats_window_segments,
             (unsigned long long)(sRenderer.stats_window_cpu_ms / frames),
             (unsigned long long)(sRenderer.stats_window_acquire_wait_ms / frames));
    sm64nx_append_log_line(line);

    sRenderer.stats_window_start_ms = now;
    sRenderer.stats_window_frames = 0;
    sRenderer.stats_window_draw_calls = 0;
    sRenderer.stats_window_texture_uploads = 0;
    sRenderer.stats_window_segments = 0;
    sRenderer.stats_window_cpu_ms = 0;
    sRenderer.stats_window_acquire_wait_ms = 0;
}

static void gfx_switch_renderer_finish_render(void) {
    if (!sRenderer.initialized || !sRenderer.frame_active) return;
    if (sRenderer.presented_frames == 0) sm64nx_append_log_line("graphics: first frame presenting");

    sm64nx_gfx_flush_texture_uploads();
    dkCmdBufSignalFence(sRenderer.command_buffer,
                        &sRenderer.transient_fences[sRenderer.transient_slice], false);
    const DkCmdList frame = dkCmdBufFinishList(sRenderer.command_buffer);
    if (frame == 0) {
        sm64nx_gfx_mark_error("graphics: frame command memory exhausted");
        return;
    }
    dkQueueSubmitCommands(sRenderer.queue, frame);
    if (dkQueueIsInErrorState(sRenderer.queue)) {
        sm64nx_gfx_mark_error("graphics: frame submission failed");
        return;
    }
    if (sRenderer.presented_frames == 0) sm64nx_append_log_line("graphics: first frame submitted");

    dkQueuePresentImage(sRenderer.queue, sRenderer.swapchain, sRenderer.acquired_slot);
    if (dkQueueIsInErrorState(sRenderer.queue)) {
        sm64nx_gfx_mark_error("graphics: frame presentation failed");
        return;
    }

    sRenderer.presented_frames++;
    sm64nx_gfx_log_frame_stats();
    sRenderer.frame_active = false;
    if (sRenderer.presented_frames == 1) sm64nx_append_log_line("graphics: first frame presented");
}

static const char* gfx_switch_renderer_get_name(void) {
    return sRendererEnabled ? "SwitchDeko3D" : "SwitchNull";
}

static void gfx_switch_renderer_shutdown(void) {
    sm64nx_gfx_destroy(false);
}

static void gfx_switch_wm_init(const char* title) {
    (void)title;
}

static void gfx_switch_wm_set_keyboard_callbacks(kb_callback_t on_key_down, kb_callback_t on_key_up,
                                                 void (*on_all_keys_up)(void),
                                                 void (*on_text_input)(char*),
                                                 void (*on_text_editing)(char*, int)) {
    (void)on_key_down;
    (void)on_key_up;
    (void)on_all_keys_up;
    (void)on_text_input;
    (void)on_text_editing;
}

static void gfx_switch_wm_set_scroll_callback(void (*on_scroll)(float, float)) {
    (void)on_scroll;
}

static void gfx_switch_wm_main_loop(void (*run_one_game_iter)(void)) {
    if (!appletMainLoop()) game_exit();
    run_one_game_iter();
}

static void gfx_switch_wm_get_dimensions(uint32_t* width, uint32_t* height) {
    *width = SM64NX_GFX_FB_WIDTH;
    *height = SM64NX_GFX_FB_HEIGHT;
}

static void gfx_switch_wm_handle_events(void) {
}

static bool gfx_switch_wm_start_frame(void) {
    return true;
}

static void gfx_switch_wm_swap_buffers_begin(void) {
}

static void gfx_switch_wm_swap_buffers_end(void) {
    if (!sRendererEnabled) consoleUpdate(NULL);
}

static double gfx_switch_wm_get_time(void) {
    return (double)sm64nx_ticks_ms() / 1000.0;
}

static void gfx_switch_wm_shutdown(void) {
}

static void gfx_switch_wm_start_text_input(void) {
}

static void gfx_switch_wm_stop_text_input(void) {
}

static char* gfx_switch_wm_get_clipboard_text(void) {
    static char empty[] = "";
    return empty;
}

static void gfx_switch_wm_set_clipboard_text(const char* text) {
    (void)text;
}

static void gfx_switch_wm_set_cursor_visible(bool visible) {
    (void)visible;
}

static void gfx_switch_wm_delay(unsigned int ms) {
    svcSleepThread((int64_t)ms * 1000000LL);
}

static int gfx_switch_wm_get_max_msaa(void) {
    return 0;
}

static void gfx_switch_wm_set_window_title(const char* title) {
    (void)title;
}

static void gfx_switch_wm_reset_window_title(void) {
}

static bool gfx_switch_wm_has_focus(void) {
    return true;
}

void sm64nx_gfx_renderer_set_deko_probe_enabled(bool enabled) {
    sRendererEnabled = enabled;
}

void sm64nx_gfx_renderer_set_texture_backend_enabled(bool enabled) {
    sTextureBackendEnabled = enabled;
}

void sm64nx_gfx_renderer_hold_probe_frame(void) {
    svcSleepThread(SM64NX_GFX_PROBE_HOLD_NS);
}

Sm64NxGfxPcFrameProbeStatus sm64nx_gfx_renderer_snapshot_pc_frame_probe(void) {
    Sm64NxGfxPcFrameProbeStatus status = { 0 };
    status.init_ok = sRenderer.initialized && !sRenderer.had_error;
    status.run_ok = sRenderer.draw_triangle_calls >= 1 && sRenderer.drawn_triangles >= 1 &&
                    !sRenderer.had_error;
    status.finish_ok = sRenderer.presented_frames >= 1 && !sRenderer.frame_active &&
                       !sRenderer.had_error;
    status.shutdown_ok = !sRenderer.initialized && sRenderer.device == NULL;
    status.queue_error = sRenderer.had_error;
    status.texture_backend_skipped = sRenderer.texture_backend_skipped;
    status.presented_frames = sRenderer.presented_frames;
    status.draw_triangle_calls = sRenderer.draw_triangle_calls;
    status.drawn_triangles = sRenderer.drawn_triangles;
    status.textured_triangles = sRenderer.textured_triangles;
    status.skipped_textured_triangles = sRenderer.skipped_textured_triangles;
    status.texture_uploads = sRenderer.texture_uploads;
    status.sampler_updates = sRenderer.sampler_updates;
    return status;
}

static void sm64nx_gfx_probe_append_rect(float* vertices, size_t* index,
                                         float x0, float y0, float x1, float y1,
                                         float red, float green, float blue) {
    const float rect[6][7] = {
        { x0, y1, 0.0f, 1.0f, red, green, blue },
        { x1, y1, 0.0f, 1.0f, red, green, blue },
        { x1, y0, 0.0f, 1.0f, red, green, blue },
        { x0, y1, 0.0f, 1.0f, red, green, blue },
        { x1, y0, 0.0f, 1.0f, red, green, blue },
        { x0, y0, 0.0f, 1.0f, red, green, blue },
    };
    memcpy(&vertices[*index], rect, sizeof(rect));
    *index += sizeof(rect) / sizeof(float);
}

Sm64NxGfxRendererLifecycleProbeStatus sm64nx_gfx_renderer_lifecycle_probe(void) {
    Sm64NxGfxRendererLifecycleProbeStatus status = { 0 };
    const bool previous_texture_backend = sTextureBackendEnabled;
    sRendererEnabled = true;
    sTextureBackendEnabled = true;
    gfx_switch_renderer_init();
    status.init_ok = sRenderer.initialized && !sRenderer.had_error;

    if (status.init_ok) {
        gfx_switch_renderer_start_frame();
        status.acquired_slot = sRenderer.acquired_slot;
        status.start_frame_ok = sRenderer.frame_active && !sRenderer.had_error;

        const uint32_t texture_id = gfx_switch_renderer_new_texture();
        const uint8_t texture_pixels[4 * 4 * 4] = {
            255, 0, 0, 255,   255, 0, 0, 255,   0, 255, 0, 255,   0, 255, 0, 255,
            255, 0, 0, 255,   255, 0, 0, 255,   0, 255, 0, 255,   0, 255, 0, 255,
            0, 0, 255, 255,   0, 0, 255, 255,   255, 255, 0, 255, 255, 255, 0, 255,
            0, 0, 255, 255,   0, 0, 255, 255,   255, 255, 0, 255, 255, 255, 0, 255,
        };
        gfx_switch_renderer_select_texture(0, texture_id);
        gfx_switch_renderer_upload_texture(texture_pixels, 4, 4);
        gfx_switch_renderer_set_sampler_parameters(0, false, SM64NX_GFX_TX_CLAMP, SM64NX_GFX_TX_CLAMP);
        gfx_switch_renderer_set_depth_test(true);
        gfx_switch_renderer_set_depth_mask(true);
        gfx_switch_renderer_set_zmode_decal(false);
        gfx_switch_renderer_set_use_alpha(true);
        gfx_switch_renderer_set_viewport(0, 0, SM64NX_GFX_FB_WIDTH, SM64NX_GFX_FB_HEIGHT);
        gfx_switch_renderer_set_scissor(0, 0, SM64NX_GFX_FB_WIDTH, SM64NX_GFX_FB_HEIGHT);

        sRenderer.active_shader = &sFallbackShader;
        const float simple_triangle[] = {
             0.00f,  0.55f, 0.0f, 1.0f, 1.0f, 0.2f, 0.2f,
            -0.55f, -0.55f, 0.0f, 1.0f, 0.2f, 1.0f, 0.2f,
             0.55f, -0.55f, 0.0f, 1.0f, 0.2f, 0.3f, 1.0f,
        };
        gfx_switch_renderer_draw_triangles((float*)simple_triangle,
                                           sizeof(simple_triangle) / sizeof(simple_triangle[0]), 1);

        struct ShaderProgram texture_probe = sFallbackShader;
        texture_probe.used_textures[0] = true;
        texture_probe.use_alpha = true;
        texture_probe.commands[0] = SHADER_TEXEL0;
        texture_probe.commands[1] = SHADER_0;
        texture_probe.commands[2] = SHADER_INPUT_1;
        texture_probe.commands[3] = SHADER_0;
        texture_probe.commands[4] = SHADER_TEXEL0A;
        texture_probe.commands[5] = SHADER_0;
        texture_probe.commands[6] = SHADER_INPUT_1;
        texture_probe.commands[7] = SHADER_0;
        sRenderer.active_shader = &texture_probe;
        const float textured_triangle[] = {
            -0.95f,  0.75f, 0.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f,
            -0.15f, -0.75f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
            -0.95f, -0.65f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f,
        };
        gfx_switch_renderer_draw_triangles((float*)textured_triangle,
                                           sizeof(textured_triangle) / sizeof(textured_triangle[0]), 1);

        sRenderer.active_shader = &sFallbackShader;
        float rectangles[4 * 6 * 7];
        size_t rectangle_index = 0;
        sm64nx_gfx_probe_append_rect(rectangles, &rectangle_index, 0.05f, -0.55f, 0.95f, 0.55f,
                                     0.08f, 0.09f, 0.11f);
        sm64nx_gfx_probe_append_rect(rectangles, &rectangle_index, 0.05f, 0.30f, 0.95f, 0.55f,
                                     0.05f, 0.34f, 0.74f);
        sm64nx_gfx_probe_append_rect(rectangles, &rectangle_index, 0.18f, -0.20f, 0.82f, -0.05f,
                                     0.22f, 0.24f, 0.27f);
        sm64nx_gfx_probe_append_rect(rectangles, &rectangle_index, 0.18f, -0.20f, 0.60f, -0.05f,
                                     0.10f, 0.72f, 0.35f);
        gfx_switch_renderer_draw_triangles(rectangles, rectangle_index, 8);
        sRenderer.djui_no_rom_frame_drawn = !sRenderer.had_error;
        sRenderer.djui_frame_triangles = 8;

        gfx_switch_renderer_end_frame();
        gfx_switch_renderer_finish_render();
        status.presented_frames = sRenderer.presented_frames;
        status.finish_render_ok = sRenderer.presented_frames == 1 && !sRenderer.frame_active &&
                                  !sRenderer.had_error;
        status.solid_triangle_ok = sRenderer.frame_setup_ready && status.finish_render_ok;
        status.dynamic_vbo_ok = sRenderer.dynamic_vbo_ready && status.finish_render_ok;
        status.state_surface_ok = sRenderer.viewport_set && sRenderer.scissor_set &&
                                  sRenderer.depth_test && sRenderer.depth_mask &&
                                  sRenderer.alpha_blend && sRenderer.texture_uploads == 1 &&
                                  sRenderer.sampler_updates == 1;
        status.rgba_texture_ok = sRenderer.rgba_texture_ready &&
                                 sRenderer.rgba_texture_triangle_drawn && status.finish_render_ok;
        status.djui_no_rom_frame_ok = sRenderer.djui_no_rom_frame_drawn &&
                                      sRenderer.djui_frame_triangles == 8 && status.finish_render_ok;
        status.draw_triangle_calls = sRenderer.draw_triangle_calls;
        status.drawn_triangles = sRenderer.drawn_triangles;
        status.textured_triangles = sRenderer.textured_triangles;
        status.djui_frame_triangles = sRenderer.djui_frame_triangles;
        status.texture_uploads = sRenderer.texture_uploads;
        status.sampler_updates = sRenderer.sampler_updates;
        svcSleepThread(SM64NX_GFX_PROBE_HOLD_NS);
    }

    status.queue_error = sRenderer.had_error;
    gfx_switch_renderer_shutdown();
    status.shutdown_ok = !sRenderer.initialized && sRenderer.device == NULL;
    sRendererEnabled = false;
    sTextureBackendEnabled = previous_texture_backend;
    return status;
}

struct GfxWindowManagerAPI gfx_switch_wm_api = {
    gfx_switch_wm_init,
    gfx_switch_wm_set_keyboard_callbacks,
    gfx_switch_wm_set_scroll_callback,
    gfx_switch_wm_main_loop,
    gfx_switch_wm_get_dimensions,
    gfx_switch_wm_handle_events,
    gfx_switch_wm_start_frame,
    gfx_switch_wm_swap_buffers_begin,
    gfx_switch_wm_swap_buffers_end,
    gfx_switch_wm_get_time,
    gfx_switch_wm_shutdown,
    gfx_switch_wm_start_text_input,
    gfx_switch_wm_stop_text_input,
    gfx_switch_wm_get_clipboard_text,
    gfx_switch_wm_set_clipboard_text,
    gfx_switch_wm_set_cursor_visible,
    gfx_switch_wm_delay,
    gfx_switch_wm_get_max_msaa,
    gfx_switch_wm_set_window_title,
    gfx_switch_wm_reset_window_title,
    gfx_switch_wm_has_focus,
};

struct GfxRenderingAPI gfx_switch_renderer_api = {
    gfx_switch_renderer_z_is_from_0_to_1,
    gfx_switch_renderer_unload_shader,
    gfx_switch_renderer_load_shader,
    gfx_switch_renderer_create_and_load_new_shader,
    gfx_switch_renderer_lookup_shader,
    gfx_switch_renderer_shader_get_info,
    gfx_switch_renderer_new_texture,
    gfx_switch_renderer_select_texture,
    gfx_switch_renderer_upload_texture,
    gfx_switch_renderer_set_sampler_parameters,
    gfx_switch_renderer_set_depth_test,
    gfx_switch_renderer_set_depth_mask,
    gfx_switch_renderer_set_zmode_decal,
    gfx_switch_renderer_set_viewport,
    gfx_switch_renderer_set_scissor,
    gfx_switch_renderer_set_use_alpha,
    gfx_switch_renderer_draw_triangles,
    gfx_switch_renderer_init,
    gfx_switch_renderer_on_resize,
    gfx_switch_renderer_start_frame,
    gfx_switch_renderer_end_frame,
    gfx_switch_renderer_finish_render,
    gfx_switch_renderer_get_name,
    gfx_switch_renderer_shutdown,
};
