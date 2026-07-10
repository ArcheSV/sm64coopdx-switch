#include "sm64nx_gfx.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <deko3d.h>
#include <switch.h>

#include "color_fsh_dksh.h"
#include "sm64nx_platform.h"
#include "texture_fsh_dksh.h"
#include "triangle_vsh_dksh.h"
#include "vbo_color_vsh_dksh.h"
#include "vbo_texture_vsh_dksh.h"

#define SM64NX_GFX_DEKO_FB_NUM 2
#define SM64NX_GFX_DEKO_FB_WIDTH 1280
#define SM64NX_GFX_DEKO_FB_HEIGHT 720
#define SM64NX_GFX_DEKO_CODEMEM_SIZE (128 * 1024)
#define SM64NX_GFX_DEKO_CMDMEM_SIZE (64 * 1024)
#define SM64NX_GFX_DEKO_VERTEXMEM_SIZE (16 * 1024)
#define SM64NX_GFX_DEKO_TEXTURE_VBO_OFFSET 4096
#define SM64NX_GFX_DEKO_DJUI_VBO_OFFSET 8192
#define SM64NX_GFX_DEKO_TRIANGLE_HOLD_NS 500000000LL
#define SM64NX_GFX_SIMPLE_VBO_STRIDE_FLOATS 7
#define SM64NX_GFX_SHADER_POOL_MAX 64
#define SM64NX_GFX_TEXTURE_PROBE_WIDTH 8
#define SM64NX_GFX_TEXTURE_PROBE_HEIGHT 8
#define SM64NX_GFX_G_TX_MIRROR 0x1
#define SM64NX_GFX_G_TX_CLAMP 0x2

enum {
    SM64NX_GFX_SHADER_INPUT_1 = 1,
    SM64NX_GFX_SHADER_INPUT_8 = 8,
    SM64NX_GFX_SHADER_TEXEL0 = 9,
    SM64NX_GFX_SHADER_TEXEL0A = 10,
    SM64NX_GFX_SHADER_TEXEL1 = 11,
    SM64NX_GFX_SHADER_TEXEL1A = 12,
};

struct CombineMode {
    union {
        struct {
            uint32_t rgb1;
            uint32_t alpha1;
            uint32_t rgb2;
            uint32_t alpha2;
        };
        uint8_t all_values[16];
    };
    union {
        struct {
            uint8_t use_alpha      : 1;
            uint8_t use_fog        : 1;
            uint8_t texture_edge   : 1;
            uint8_t use_dither     : 1;
            uint8_t use_2cycle     : 1;
            uint8_t light_map      : 1;
            uint8_t world_geometry : 1;
        };
        uint32_t flags;
    };
    uint64_t hash;
} __attribute__((packed));

struct ShaderProgram {
    bool allocated;
    bool used_textures[2];
    uint8_t num_inputs;
    uint64_t hash;
};

struct ColorCombiner {
    struct CombineMode cm;
    struct ShaderProgram* prg;
    union {
        uint8_t shader_input_mapping[16];
        uint64_t shader_input_mapping_as_u64[8];
    };
    union {
        uint8_t shader_commands[16];
        uint64_t shader_commands_as_u64[8];
    };
    uint64_t hash;
};

typedef struct Sm64NxGfxDekoRendererState {
    bool initialized;
    bool frame_active;
    bool had_error;
    bool solid_triangle_ready;
    bool dynamic_vbo_ready;
    bool rgba_texture_ready;
    bool rgba_texture_triangle_drawn;
    bool djui_no_rom_frame_drawn;
    bool viewport_set;
    bool scissor_set;
    bool depth_test;
    bool depth_mask;
    bool zmode_decal;
    bool alpha_blend;
    bool texture_backend_skipped;
    int acquired_slot;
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
    uint32_t next_texture_id;
    uint32_t selected_texture_ids[2];
    uint32_t sampler_cms[2];
    uint32_t sampler_cmt[2];
    bool sampler_linear[2];
    int viewport[4];
    int scissor[4];
    struct ShaderProgram* active_shader;
    DkDevice device;
    DkMemBlock framebuffer_mem;
    DkImage framebuffers[SM64NX_GFX_DEKO_FB_NUM];
    DkSwapchain swapchain;
    DkMemBlock code_mem;
    uint32_t code_mem_offset;
    DkShader vertex_shader;
    DkShader vbo_vertex_shader;
    DkShader texture_vertex_shader;
    DkShader fragment_shader;
    DkShader texture_fragment_shader;
    DkMemBlock vertex_mem;
    DkMemBlock texture_mem;
    DkImage texture_image;
    DkMemBlock texture_upload_mem;
    DkMemBlock descriptor_mem;
    uint32_t texture_mem_size;
    uint32_t texture_upload_mem_size;
    uint32_t descriptor_mem_size;
    DkMemBlock command_mem;
    DkCmdBuf command_buffer;
    DkCmdList bind_framebuffer_cmds[SM64NX_GFX_DEKO_FB_NUM];
    DkCmdList render_cmd;
    DkQueue queue;
} Sm64NxGfxDekoRendererState;

typedef struct Sm64NxGfxSimpleVboVertex {
    float position[4];
    float color[3];
} Sm64NxGfxSimpleVboVertex;

typedef struct Sm64NxGfxTexturedVboVertex {
    float position[4];
    float texcoord[2];
} Sm64NxGfxTexturedVboVertex;

static bool sDekoRendererEnabled = false;
static bool sTextureBackendEnabled = true;
static Sm64NxGfxDekoRendererState sDekoRenderer;
static struct ShaderProgram sShaderPool[SM64NX_GFX_SHADER_POOL_MAX];
static struct ShaderProgram sFallbackColorShader = {
    .allocated = true,
    .used_textures = { false, false },
    .num_inputs = 1,
    .hash = 0,
};

static uint32_t sm64nx_gfx_align_u32(uint64_t value, uint32_t alignment) {
    const uint64_t aligned = (value + alignment - 1) & ~(uint64_t)(alignment - 1);
    return (uint32_t)aligned;
}

static void sm64nx_gfx_deko_destroy(bool preserve_error) {
    const bool had_error = sDekoRenderer.had_error;

    if (sDekoRenderer.queue != NULL) {
        dkQueueWaitIdle(sDekoRenderer.queue);
        dkQueueDestroy(sDekoRenderer.queue);
    }
    if (sDekoRenderer.command_buffer != NULL) {
        dkCmdBufDestroy(sDekoRenderer.command_buffer);
    }
    if (sDekoRenderer.command_mem != NULL) {
        dkMemBlockDestroy(sDekoRenderer.command_mem);
    }
    if (sDekoRenderer.vertex_mem != NULL) {
        dkMemBlockDestroy(sDekoRenderer.vertex_mem);
    }
    if (sDekoRenderer.descriptor_mem != NULL) {
        dkMemBlockDestroy(sDekoRenderer.descriptor_mem);
    }
    if (sDekoRenderer.texture_upload_mem != NULL) {
        dkMemBlockDestroy(sDekoRenderer.texture_upload_mem);
    }
    if (sDekoRenderer.texture_mem != NULL) {
        dkMemBlockDestroy(sDekoRenderer.texture_mem);
    }
    if (sDekoRenderer.code_mem != NULL) {
        dkMemBlockDestroy(sDekoRenderer.code_mem);
    }
    if (sDekoRenderer.swapchain != NULL) {
        dkSwapchainDestroy(sDekoRenderer.swapchain);
    }
    if (sDekoRenderer.framebuffer_mem != NULL) {
        dkMemBlockDestroy(sDekoRenderer.framebuffer_mem);
    }
    if (sDekoRenderer.device != NULL) {
        dkDeviceDestroy(sDekoRenderer.device);
    }

    memset(&sDekoRenderer, 0, sizeof(sDekoRenderer));
    sDekoRenderer.acquired_slot = -1;
    sDekoRenderer.current_texture_tile = -1;
    sDekoRenderer.next_texture_id = 1;
    if (preserve_error) {
        sDekoRenderer.had_error = had_error;
    }
}

static void sm64nx_gfx_deko_mark_error(void) {
    sDekoRenderer.had_error = true;
    sm64nx_gfx_deko_destroy(true);
}

static void sm64nx_gfx_shader_pool_reset(void) {
    memset(sShaderPool, 0, sizeof(sShaderPool));
    sFallbackColorShader.allocated = true;
    sFallbackColorShader.used_textures[0] = false;
    sFallbackColorShader.used_textures[1] = false;
    sFallbackColorShader.num_inputs = 1;
    sFallbackColorShader.hash = 0;
}

static struct ShaderProgram* sm64nx_gfx_shader_pool_find(uint64_t hash) {
    for (size_t i = 0; i < SM64NX_GFX_SHADER_POOL_MAX; i++) {
        if (sShaderPool[i].allocated && sShaderPool[i].hash == hash) {
            return &sShaderPool[i];
        }
    }
    return NULL;
}

static void sm64nx_gfx_shader_extract_features(const struct ColorCombiner* cc, struct ShaderProgram* shader) {
    shader->num_inputs = 0;
    shader->used_textures[0] = false;
    shader->used_textures[1] = false;

    const int command_length = cc->cm.use_2cycle ? 16 : 8;
    for (int i = 0; i < command_length; i++) {
        const uint8_t command = cc->shader_commands[i];
        if (command >= SM64NX_GFX_SHADER_INPUT_1 && command <= SM64NX_GFX_SHADER_INPUT_8 &&
            command > shader->num_inputs) {
            shader->num_inputs = command;
        }
        shader->used_textures[0] = shader->used_textures[0] ||
            command == SM64NX_GFX_SHADER_TEXEL0 || command == SM64NX_GFX_SHADER_TEXEL0A;
        shader->used_textures[1] = shader->used_textures[1] ||
            command == SM64NX_GFX_SHADER_TEXEL1 || command == SM64NX_GFX_SHADER_TEXEL1A;
    }
}

static bool sm64nx_gfx_deko_load_shader(DkShader* shader, const void* shader_data, uint32_t shader_size) {
    if (shader_data == NULL || shader_size == 0) {
        return false;
    }

    const uint32_t code_offset = sDekoRenderer.code_mem_offset;
    const uint32_t aligned_size = sm64nx_gfx_align_u32(shader_size, DK_SHADER_CODE_ALIGNMENT);
    if (code_offset + aligned_size > SM64NX_GFX_DEKO_CODEMEM_SIZE) {
        return false;
    }

    memcpy((uint8_t*)dkMemBlockGetCpuAddr(sDekoRenderer.code_mem) + code_offset, shader_data, shader_size);
    sDekoRenderer.code_mem_offset += aligned_size;

    DkShaderMaker shader_maker;
    dkShaderMakerDefaults(&shader_maker, sDekoRenderer.code_mem, code_offset);
    dkShaderInitialize(shader, &shader_maker);
    return true;
}

static bool sm64nx_gfx_deko_ensure_mem_block(DkMemBlock* block, uint32_t* current_size,
                                             uint32_t required_size, uint32_t flags) {
    const uint32_t aligned_size = sm64nx_gfx_align_u32(required_size, DK_MEMBLOCK_ALIGNMENT);
    if (*block != NULL && *current_size >= aligned_size) {
        return true;
    }

    if (sDekoRenderer.queue != NULL) {
        dkQueueWaitIdle(sDekoRenderer.queue);
    }
    if (*block != NULL) {
        dkMemBlockDestroy(*block);
        *block = NULL;
        *current_size = 0;
    }

    DkMemBlockMaker mem_block_maker;
    dkMemBlockMakerDefaults(&mem_block_maker, sDekoRenderer.device, aligned_size);
    mem_block_maker.flags = flags;
    *block = dkMemBlockCreate(&mem_block_maker);
    if (*block == NULL) {
        return false;
    }

    *current_size = aligned_size;
    return true;
}

static DkWrapMode sm64nx_gfx_deko_wrap_mode_from_cm(uint32_t cm) {
    if ((cm & SM64NX_GFX_G_TX_CLAMP) != 0) {
        return DkWrapMode_ClampToEdge;
    }
    return (cm & SM64NX_GFX_G_TX_MIRROR) != 0 ? DkWrapMode_MirroredRepeat : DkWrapMode_Repeat;
}

static void sm64nx_gfx_deko_init(void) {
    memset(&sDekoRenderer, 0, sizeof(sDekoRenderer));
    sDekoRenderer.acquired_slot = -1;

    DkDeviceMaker device_maker;
    dkDeviceMakerDefaults(&device_maker);
    sDekoRenderer.device = dkDeviceCreate(&device_maker);
    if (sDekoRenderer.device == NULL) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    DkImageLayoutMaker image_layout_maker;
    dkImageLayoutMakerDefaults(&image_layout_maker, sDekoRenderer.device);
    image_layout_maker.flags = DkImageFlags_UsageRender | DkImageFlags_UsagePresent | DkImageFlags_HwCompression;
    image_layout_maker.format = DkImageFormat_RGBA8_Unorm;
    image_layout_maker.dimensions[0] = SM64NX_GFX_DEKO_FB_WIDTH;
    image_layout_maker.dimensions[1] = SM64NX_GFX_DEKO_FB_HEIGHT;

    DkImageLayout framebuffer_layout;
    dkImageLayoutInitialize(&framebuffer_layout, &image_layout_maker);

    const uint32_t framebuffer_align = dkImageLayoutGetAlignment(&framebuffer_layout);
    const uint32_t framebuffer_size = sm64nx_gfx_align_u32(dkImageLayoutGetSize(&framebuffer_layout),
                                                           framebuffer_align);

    DkMemBlockMaker mem_block_maker;
    dkMemBlockMakerDefaults(&mem_block_maker, sDekoRenderer.device, SM64NX_GFX_DEKO_FB_NUM * framebuffer_size);
    mem_block_maker.flags = DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image;
    sDekoRenderer.framebuffer_mem = dkMemBlockCreate(&mem_block_maker);
    if (sDekoRenderer.framebuffer_mem == NULL) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    DkImage const* swapchain_images[SM64NX_GFX_DEKO_FB_NUM];
    for (unsigned int i = 0; i < SM64NX_GFX_DEKO_FB_NUM; i++) {
        swapchain_images[i] = &sDekoRenderer.framebuffers[i];
        dkImageInitialize(&sDekoRenderer.framebuffers[i], &framebuffer_layout, sDekoRenderer.framebuffer_mem,
                          i * framebuffer_size);
    }

    DkSwapchainMaker swapchain_maker;
    dkSwapchainMakerDefaults(&swapchain_maker, sDekoRenderer.device, nwindowGetDefault(),
                             swapchain_images, SM64NX_GFX_DEKO_FB_NUM);
    sDekoRenderer.swapchain = dkSwapchainCreate(&swapchain_maker);
    if (sDekoRenderer.swapchain == NULL) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    dkMemBlockMakerDefaults(&mem_block_maker, sDekoRenderer.device, SM64NX_GFX_DEKO_CODEMEM_SIZE);
    mem_block_maker.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached | DkMemBlockFlags_Code;
    sDekoRenderer.code_mem = dkMemBlockCreate(&mem_block_maker);
    if (sDekoRenderer.code_mem == NULL) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    if (!sm64nx_gfx_deko_load_shader(&sDekoRenderer.vertex_shader, triangle_vsh_dksh, triangle_vsh_dksh_size) ||
        !sm64nx_gfx_deko_load_shader(&sDekoRenderer.vbo_vertex_shader, vbo_color_vsh_dksh, vbo_color_vsh_dksh_size) ||
        !sm64nx_gfx_deko_load_shader(&sDekoRenderer.texture_vertex_shader,
                                     vbo_texture_vsh_dksh,
                                     vbo_texture_vsh_dksh_size) ||
        !sm64nx_gfx_deko_load_shader(&sDekoRenderer.fragment_shader, color_fsh_dksh, color_fsh_dksh_size) ||
        !sm64nx_gfx_deko_load_shader(&sDekoRenderer.texture_fragment_shader,
                                     texture_fsh_dksh,
                                     texture_fsh_dksh_size)) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    dkMemBlockMakerDefaults(&mem_block_maker, sDekoRenderer.device, SM64NX_GFX_DEKO_VERTEXMEM_SIZE);
    mem_block_maker.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    sDekoRenderer.vertex_mem = dkMemBlockCreate(&mem_block_maker);
    if (sDekoRenderer.vertex_mem == NULL) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    dkMemBlockMakerDefaults(&mem_block_maker, sDekoRenderer.device, SM64NX_GFX_DEKO_CMDMEM_SIZE);
    mem_block_maker.flags = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
    sDekoRenderer.command_mem = dkMemBlockCreate(&mem_block_maker);
    if (sDekoRenderer.command_mem == NULL) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    DkCmdBufMaker command_buffer_maker;
    dkCmdBufMakerDefaults(&command_buffer_maker, sDekoRenderer.device);
    sDekoRenderer.command_buffer = dkCmdBufCreate(&command_buffer_maker);
    if (sDekoRenderer.command_buffer == NULL) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    dkCmdBufAddMemory(sDekoRenderer.command_buffer, sDekoRenderer.command_mem, 0, SM64NX_GFX_DEKO_CMDMEM_SIZE);

    for (unsigned int i = 0; i < SM64NX_GFX_DEKO_FB_NUM; i++) {
        DkImageView image_view;
        dkImageViewDefaults(&image_view, &sDekoRenderer.framebuffers[i]);
        dkCmdBufBindRenderTarget(sDekoRenderer.command_buffer, &image_view, NULL);
        sDekoRenderer.bind_framebuffer_cmds[i] = dkCmdBufFinishList(sDekoRenderer.command_buffer);
        if (sDekoRenderer.bind_framebuffer_cmds[i] == 0) {
            sm64nx_gfx_deko_mark_error();
            return;
        }
    }

    const DkViewport viewport = { 0.0f, 0.0f, (float)SM64NX_GFX_DEKO_FB_WIDTH,
                                  (float)SM64NX_GFX_DEKO_FB_HEIGHT, 0.0f, 1.0f };
    const DkScissor scissor = { 0, 0, SM64NX_GFX_DEKO_FB_WIDTH, SM64NX_GFX_DEKO_FB_HEIGHT };
    DkShader const* shaders[] = { &sDekoRenderer.vertex_shader, &sDekoRenderer.fragment_shader };
    DkRasterizerState rasterizer_state;
    DkColorState color_state;
    DkColorWriteState color_write_state;
    dkRasterizerStateDefaults(&rasterizer_state);
    dkColorStateDefaults(&color_state);
    dkColorWriteStateDefaults(&color_write_state);

    dkCmdBufSetViewports(sDekoRenderer.command_buffer, 0, &viewport, 1);
    dkCmdBufSetScissors(sDekoRenderer.command_buffer, 0, &scissor, 1);
    dkCmdBufClearColorFloat(sDekoRenderer.command_buffer, 0, DkColorMask_RGBA, 0.12f, 0.02f, 0.22f, 1.0f);
    dkCmdBufBindShaders(sDekoRenderer.command_buffer, DkStageFlag_GraphicsMask, shaders,
                        sizeof(shaders) / sizeof(shaders[0]));
    dkCmdBufBindRasterizerState(sDekoRenderer.command_buffer, &rasterizer_state);
    dkCmdBufBindColorState(sDekoRenderer.command_buffer, &color_state);
    dkCmdBufBindColorWriteState(sDekoRenderer.command_buffer, &color_write_state);
    dkCmdBufDraw(sDekoRenderer.command_buffer, DkPrimitive_Triangles, 3, 1, 0, 0);
    sDekoRenderer.render_cmd = dkCmdBufFinishList(sDekoRenderer.command_buffer);
    if (sDekoRenderer.render_cmd == 0) {
        sm64nx_gfx_deko_mark_error();
        return;
    }
    sDekoRenderer.solid_triangle_ready = true;

    DkQueueMaker queue_maker;
    dkQueueMakerDefaults(&queue_maker, sDekoRenderer.device);
    queue_maker.flags = DkQueueFlags_Graphics;
    sDekoRenderer.queue = dkQueueCreate(&queue_maker);
    if (sDekoRenderer.queue == NULL) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    sDekoRenderer.initialized = true;
}

static void gfx_switch_wm_init(const char* window_title) {
    (void)window_title;
}

static void gfx_switch_wm_set_keyboard_callbacks(kb_callback_t on_key_down, kb_callback_t on_key_up,
                                                  void (*on_all_keys_up)(void), void (*on_text_input)(char*),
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
    if (appletMainLoop()) {
        run_one_game_iter();
    }
}

static void gfx_switch_wm_get_dimensions(uint32_t* width, uint32_t* height) {
    *width = 1280;
    *height = 720;
}

static void gfx_switch_wm_handle_events(void) {
}

static bool gfx_switch_wm_start_frame(void) {
    return appletMainLoop();
}

static void gfx_switch_wm_swap_buffers_begin(void) {
}

static void gfx_switch_wm_swap_buffers_end(void) {
    if (!sDekoRendererEnabled) {
        consoleUpdate(NULL);
    }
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
    static char empty_clipboard[] = "";
    return empty_clipboard;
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

static bool gfx_switch_renderer_z_is_from_0_to_1(void) {
    return false;
}

static void gfx_switch_renderer_unload_shader(struct ShaderProgram* old_prg) {
    (void)old_prg;
}

static void gfx_switch_renderer_load_shader(struct ShaderProgram* new_prg) {
    sDekoRenderer.active_shader = new_prg;
}

static struct ShaderProgram* gfx_switch_renderer_create_and_load_new_shader(struct ColorCombiner* cc) {
    if (cc == NULL) {
        sDekoRenderer.active_shader = &sFallbackColorShader;
        return &sFallbackColorShader;
    }

    struct ShaderProgram* existing = sm64nx_gfx_shader_pool_find(cc->hash);
    if (existing != NULL) {
        sDekoRenderer.active_shader = existing;
        return existing;
    }

    for (size_t i = 0; i < SM64NX_GFX_SHADER_POOL_MAX; i++) {
        if (!sShaderPool[i].allocated) {
            sShaderPool[i].allocated = true;
            sShaderPool[i].hash = cc->hash;
            sm64nx_gfx_shader_extract_features(cc, &sShaderPool[i]);
            sDekoRenderer.active_shader = &sShaderPool[i];
            return &sShaderPool[i];
        }
    }

    sDekoRenderer.active_shader = &sFallbackColorShader;
    return &sFallbackColorShader;
}

static struct ShaderProgram* gfx_switch_renderer_lookup_shader(struct ColorCombiner* cc) {
    return cc != NULL ? sm64nx_gfx_shader_pool_find(cc->hash) : &sFallbackColorShader;
}

static void gfx_switch_renderer_shader_get_info(struct ShaderProgram* prg, uint8_t* num_inputs, bool used_textures[2]) {
    const struct ShaderProgram* shader = prg != NULL ? prg : &sFallbackColorShader;
    *num_inputs = shader->num_inputs;
    used_textures[0] = shader->used_textures[0];
    used_textures[1] = shader->used_textures[1];
}

static uint32_t gfx_switch_renderer_new_texture(void) {
    if (sDekoRenderer.next_texture_id == 0) {
        sDekoRenderer.next_texture_id = 1;
    }
    return sDekoRenderer.next_texture_id++;
}

static void gfx_switch_renderer_select_texture(int tile, uint32_t texture_id) {
    if (tile < 0 || tile >= 2) {
        return;
    }
    sDekoRenderer.current_texture_tile = tile;
    sDekoRenderer.selected_texture_ids[tile] = texture_id;
}

static bool sm64nx_gfx_deko_update_texture_descriptors(int sampler_index) {
    if (!sDekoRenderer.initialized || sDekoRenderer.texture_mem == NULL ||
        sampler_index < 0 || sampler_index >= 2) {
        return false;
    }

    const uint32_t image_descriptor_offset = 0;
    const uint32_t sampler_descriptor_offset =
        sm64nx_gfx_align_u32(sizeof(DkImageDescriptor), DK_SAMPLER_DESCRIPTOR_ALIGNMENT);
    const uint32_t descriptor_size = sampler_descriptor_offset + sizeof(DkSamplerDescriptor);
    if (!sm64nx_gfx_deko_ensure_mem_block(&sDekoRenderer.descriptor_mem,
                                          &sDekoRenderer.descriptor_mem_size,
                                          descriptor_size,
                                          DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached)) {
        return false;
    }

    DkImageView image_view;
    dkImageViewDefaults(&image_view, &sDekoRenderer.texture_image);

    DkImageDescriptor image_descriptor;
    dkImageDescriptorInitialize(&image_descriptor, &image_view, false, false);

    DkSampler sampler;
    dkSamplerDefaults(&sampler);
    sampler.minFilter = sDekoRenderer.sampler_linear[sampler_index] ? DkFilter_Linear : DkFilter_Nearest;
    sampler.magFilter = sDekoRenderer.sampler_linear[sampler_index] ? DkFilter_Linear : DkFilter_Nearest;
    sampler.wrapMode[0] = sm64nx_gfx_deko_wrap_mode_from_cm(sDekoRenderer.sampler_cms[sampler_index]);
    sampler.wrapMode[1] = sm64nx_gfx_deko_wrap_mode_from_cm(sDekoRenderer.sampler_cmt[sampler_index]);
    sampler.wrapMode[2] = DkWrapMode_ClampToEdge;

    DkSamplerDescriptor sampler_descriptor;
    dkSamplerDescriptorInitialize(&sampler_descriptor, &sampler);

    const DkGpuAddr descriptor_addr = dkMemBlockGetGpuAddr(sDekoRenderer.descriptor_mem);
    dkCmdBufPushData(sDekoRenderer.command_buffer,
                     descriptor_addr + image_descriptor_offset,
                     &image_descriptor,
                     sizeof(image_descriptor));
    dkCmdBufPushData(sDekoRenderer.command_buffer,
                     descriptor_addr + sampler_descriptor_offset,
                     &sampler_descriptor,
                     sizeof(sampler_descriptor));
    dkCmdBufBindImageDescriptorSet(sDekoRenderer.command_buffer,
                                   descriptor_addr + image_descriptor_offset,
                                   1);
    dkCmdBufBindSamplerDescriptorSet(sDekoRenderer.command_buffer,
                                     descriptor_addr + sampler_descriptor_offset,
                                     1);
    dkCmdBufBarrier(sDekoRenderer.command_buffer,
                    DkBarrier_Full,
                    DkInvalidateFlags_Image | DkInvalidateFlags_Descriptors);

    DkCmdList descriptor_cmd = dkCmdBufFinishList(sDekoRenderer.command_buffer);
    if (descriptor_cmd == 0) {
        return false;
    }

    dkQueueSubmitCommands(sDekoRenderer.queue, descriptor_cmd);
    dkQueueWaitIdle(sDekoRenderer.queue);
    return !dkQueueIsInErrorState(sDekoRenderer.queue);
}

static bool sm64nx_gfx_deko_upload_rgba_texture(const uint8_t* rgba32_buf, int width, int height) {
    if (!sDekoRenderer.initialized || rgba32_buf == NULL || width <= 0 || height <= 0) {
        return false;
    }

    const uint64_t raw_size = (uint64_t)width * (uint64_t)height * 4U;
    if (raw_size == 0 || raw_size > UINT32_MAX) {
        return false;
    }

    DkImageLayoutMaker layout_maker;
    dkImageLayoutMakerDefaults(&layout_maker, sDekoRenderer.device);
    layout_maker.format = DkImageFormat_RGBA8_Unorm;
    layout_maker.dimensions[0] = (uint32_t)width;
    layout_maker.dimensions[1] = (uint32_t)height;

    DkImageLayout texture_layout;
    dkImageLayoutInitialize(&texture_layout, &layout_maker);

    const uint64_t layout_size = dkImageLayoutGetSize(&texture_layout);
    if (layout_size == 0 || layout_size > UINT32_MAX) {
        return false;
    }

    const uint32_t texture_size = sm64nx_gfx_align_u32(layout_size, dkImageLayoutGetAlignment(&texture_layout));
    if (!sm64nx_gfx_deko_ensure_mem_block(&sDekoRenderer.texture_mem,
                                          &sDekoRenderer.texture_mem_size,
                                          texture_size,
                                          DkMemBlockFlags_GpuCached | DkMemBlockFlags_Image)) {
        return false;
    }

    const uint32_t upload_size = sm64nx_gfx_align_u32(raw_size, DK_IMAGE_LINEAR_STRIDE_ALIGNMENT);
    if (!sm64nx_gfx_deko_ensure_mem_block(&sDekoRenderer.texture_upload_mem,
                                          &sDekoRenderer.texture_upload_mem_size,
                                          upload_size,
                                          DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached)) {
        return false;
    }

    memcpy(dkMemBlockGetCpuAddr(sDekoRenderer.texture_upload_mem), rgba32_buf, (size_t)raw_size);
    dkImageInitialize(&sDekoRenderer.texture_image, &texture_layout, sDekoRenderer.texture_mem, 0);

    DkImageView image_view;
    dkImageViewDefaults(&image_view, &sDekoRenderer.texture_image);

    const DkCopyBuf copy_src = {
        dkMemBlockGetGpuAddr(sDekoRenderer.texture_upload_mem),
        0,
        0,
    };
    const DkImageRect copy_rect = {
        0,
        0,
        0,
        (uint32_t)width,
        (uint32_t)height,
        1,
    };
    dkCmdBufCopyBufferToImage(sDekoRenderer.command_buffer, &copy_src, &image_view, &copy_rect, 0);

    DkCmdList upload_cmd = dkCmdBufFinishList(sDekoRenderer.command_buffer);
    if (upload_cmd == 0) {
        return false;
    }

    dkQueueSubmitCommands(sDekoRenderer.queue, upload_cmd);
    dkQueueWaitIdle(sDekoRenderer.queue);
    if (dkQueueIsInErrorState(sDekoRenderer.queue)) {
        return false;
    }

    sDekoRenderer.rgba_texture_ready = sm64nx_gfx_deko_update_texture_descriptors(sDekoRenderer.current_texture_tile);
    return sDekoRenderer.rgba_texture_ready;
}

static void gfx_switch_renderer_upload_texture(const uint8_t* rgba32_buf, int width, int height) {
    if (rgba32_buf == NULL || width <= 0 || height <= 0 || sDekoRenderer.current_texture_tile < 0) {
        return;
    }

    if (!sTextureBackendEnabled) {
        sDekoRenderer.texture_uploads++;
        sDekoRenderer.texture_upload_width = width;
        sDekoRenderer.texture_upload_height = height;
        sDekoRenderer.rgba_texture_ready = true;
        sDekoRenderer.texture_backend_skipped = true;
        return;
    }

    if (sDekoRenderer.initialized && !sm64nx_gfx_deko_upload_rgba_texture(rgba32_buf, width, height)) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    sDekoRenderer.texture_uploads++;
    sDekoRenderer.texture_upload_width = width;
    sDekoRenderer.texture_upload_height = height;
}

static void gfx_switch_renderer_set_sampler_parameters(int sampler, bool linear_filter, uint32_t cms, uint32_t cmt) {
    if (sampler < 0 || sampler >= 2) {
        return;
    }
    sDekoRenderer.sampler_updates++;
    sDekoRenderer.sampler_linear[sampler] = linear_filter;
    sDekoRenderer.sampler_cms[sampler] = cms;
    sDekoRenderer.sampler_cmt[sampler] = cmt;
    if (!sTextureBackendEnabled) {
        sDekoRenderer.texture_backend_skipped = true;
        return;
    }
    if (sDekoRenderer.initialized && sDekoRenderer.rgba_texture_ready &&
        !sm64nx_gfx_deko_update_texture_descriptors(sampler)) {
        sm64nx_gfx_deko_mark_error();
    }
}

static void gfx_switch_renderer_set_depth_test(bool depth_test) {
    sDekoRenderer.depth_test = depth_test;
}

static void gfx_switch_renderer_set_depth_mask(bool z_upd) {
    sDekoRenderer.depth_mask = z_upd;
}

static void gfx_switch_renderer_set_zmode_decal(bool zmode_decal) {
    sDekoRenderer.zmode_decal = zmode_decal;
}

static void gfx_switch_renderer_set_viewport(int x, int y, int width, int height) {
    sDekoRenderer.viewport[0] = x;
    sDekoRenderer.viewport[1] = y;
    sDekoRenderer.viewport[2] = width;
    sDekoRenderer.viewport[3] = height;
    sDekoRenderer.viewport_set = width > 0 && height > 0;
}

static void gfx_switch_renderer_set_scissor(int x, int y, int width, int height) {
    sDekoRenderer.scissor[0] = x;
    sDekoRenderer.scissor[1] = y;
    sDekoRenderer.scissor[2] = width;
    sDekoRenderer.scissor[3] = height;
    sDekoRenderer.scissor_set = width > 0 && height > 0;
}

static void gfx_switch_renderer_set_use_alpha(bool use_alpha) {
    sDekoRenderer.alpha_blend = use_alpha;
}

static void gfx_switch_renderer_draw_triangles(float buf_vbo[], size_t buf_vbo_len, size_t buf_vbo_num_tris) {
    if (!sDekoRenderer.initialized || !sDekoRenderer.frame_active || buf_vbo == NULL || buf_vbo_num_tris == 0) {
        return;
    }

    const size_t vertex_count = buf_vbo_num_tris * 3;
    const struct ShaderProgram* shader =
        sDekoRenderer.active_shader != NULL ? sDekoRenderer.active_shader : &sFallbackColorShader;
    const bool textured = shader->used_textures[0];
    const uint8_t shader_inputs = shader->num_inputs;
    const size_t input_floats = sDekoRenderer.alpha_blend ? 4 : 3;
    const size_t stride_floats = sDekoRenderer.active_shader == NULL
        ? SM64NX_GFX_SIMPLE_VBO_STRIDE_FLOATS
        : 4 + (shader->used_textures[0] ? 2 : 0) + (shader->used_textures[1] ? 2 : 0) +
          (size_t)shader_inputs * input_floats;
    const size_t required_floats = vertex_count * stride_floats;
    const size_t required_bytes = vertex_count * (textured ? sizeof(Sm64NxGfxTexturedVboVertex)
                                                           : sizeof(Sm64NxGfxSimpleVboVertex));
    if (buf_vbo_len < required_floats || required_bytes > SM64NX_GFX_DEKO_VERTEXMEM_SIZE ||
        (textured && !sDekoRenderer.rgba_texture_ready)) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    if (textured && !sTextureBackendEnabled) {
        sDekoRenderer.draw_triangle_calls++;
        sDekoRenderer.drawn_triangles += (int)buf_vbo_num_tris;
        sDekoRenderer.textured_triangles += (int)buf_vbo_num_tris;
        sDekoRenderer.skipped_textured_triangles += (int)buf_vbo_num_tris;
        sDekoRenderer.dynamic_vbo_ready = true;
        sDekoRenderer.texture_backend_skipped = true;
        return;
    }

    if (textured) {
        Sm64NxGfxTexturedVboVertex* vertices =
            (Sm64NxGfxTexturedVboVertex*)dkMemBlockGetCpuAddr(sDekoRenderer.vertex_mem);
        for (size_t i = 0; i < vertex_count; i++) {
            const float* src = &buf_vbo[i * stride_floats];
            vertices[i].position[0] = src[0];
            vertices[i].position[1] = src[1];
            vertices[i].position[2] = src[2];
            vertices[i].position[3] = src[3];
            vertices[i].texcoord[0] = src[4];
            vertices[i].texcoord[1] = src[5];
        }
    } else {
        Sm64NxGfxSimpleVboVertex* vertices = (Sm64NxGfxSimpleVboVertex*)dkMemBlockGetCpuAddr(sDekoRenderer.vertex_mem);
        for (size_t i = 0; i < vertex_count; i++) {
            const float* src = &buf_vbo[i * stride_floats];
            vertices[i].position[0] = src[0];
            vertices[i].position[1] = src[1];
            vertices[i].position[2] = src[2];
            vertices[i].position[3] = src[3];
            vertices[i].color[0] = src[4];
            vertices[i].color[1] = src[5];
            vertices[i].color[2] = src[6];
        }
    }

    DkShader const* shaders[] = {
        textured ? &sDekoRenderer.texture_vertex_shader : &sDekoRenderer.vbo_vertex_shader,
        textured ? &sDekoRenderer.texture_fragment_shader : &sDekoRenderer.fragment_shader,
    };
    DkRasterizerState rasterizer_state;
    DkColorState color_state;
    DkColorWriteState color_write_state;
    DkBlendState blend_state;
    DkVtxAttribState color_attrib_state[] = {
        { 0, 0, offsetof(Sm64NxGfxSimpleVboVertex, position),
          DkVtxAttribSize_4x32, DkVtxAttribType_Float, 0 },
        { 0, 0, offsetof(Sm64NxGfxSimpleVboVertex, color),
          DkVtxAttribSize_3x32, DkVtxAttribType_Float, 0 },
    };
    DkVtxAttribState texture_attrib_state[] = {
        { 0, 0, offsetof(Sm64NxGfxTexturedVboVertex, position),
          DkVtxAttribSize_4x32, DkVtxAttribType_Float, 0 },
        { 0, 0, offsetof(Sm64NxGfxTexturedVboVertex, texcoord),
          DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0 },
    };
    DkVtxBufferState buffer_state[] = {
        { textured ? sizeof(Sm64NxGfxTexturedVboVertex) : sizeof(Sm64NxGfxSimpleVboVertex), 0 },
    };
    dkRasterizerStateDefaults(&rasterizer_state);
    dkColorStateDefaults(&color_state);
    dkColorWriteStateDefaults(&color_write_state);
    dkBlendStateDefaults(&blend_state);
    dkColorStateSetBlendEnable(&color_state, 0, sDekoRenderer.alpha_blend);

    const DkViewport viewport = {
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[0] : 0),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[1] : 0),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[2] : SM64NX_GFX_DEKO_FB_WIDTH),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[3] : SM64NX_GFX_DEKO_FB_HEIGHT),
        0.0f,
        1.0f,
    };
    const DkScissor scissor = {
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[0] : 0,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[1] : 0,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[2] : SM64NX_GFX_DEKO_FB_WIDTH,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[3] : SM64NX_GFX_DEKO_FB_HEIGHT,
    };
    dkCmdBufSetViewports(sDekoRenderer.command_buffer, 0, &viewport, 1);
    dkCmdBufSetScissors(sDekoRenderer.command_buffer, 0, &scissor, 1);
    dkCmdBufBindShaders(sDekoRenderer.command_buffer, DkStageFlag_GraphicsMask, shaders,
                        sizeof(shaders) / sizeof(shaders[0]));
    dkCmdBufBindRasterizerState(sDekoRenderer.command_buffer, &rasterizer_state);
    dkCmdBufBindColorState(sDekoRenderer.command_buffer, &color_state);
    dkCmdBufBindColorWriteState(sDekoRenderer.command_buffer, &color_write_state);
    dkCmdBufBindBlendState(sDekoRenderer.command_buffer, 0, &blend_state);
    if (textured) {
        const DkResHandle texture_handle = dkMakeTextureHandle(0, 0);
        dkCmdBufBindTexture(sDekoRenderer.command_buffer, DkStage_Fragment, 0, texture_handle);
    }
    dkCmdBufBindVtxBuffer(sDekoRenderer.command_buffer, 0, dkMemBlockGetGpuAddr(sDekoRenderer.vertex_mem),
                          (uint32_t)required_bytes);
    dkCmdBufBindVtxAttribState(sDekoRenderer.command_buffer,
                               textured ? texture_attrib_state : color_attrib_state,
                               textured ? sizeof(texture_attrib_state) / sizeof(texture_attrib_state[0])
                                        : sizeof(color_attrib_state) / sizeof(color_attrib_state[0]));
    dkCmdBufBindVtxBufferState(sDekoRenderer.command_buffer, buffer_state,
                               sizeof(buffer_state) / sizeof(buffer_state[0]));
    dkCmdBufDraw(sDekoRenderer.command_buffer, DkPrimitive_Triangles, (uint32_t)vertex_count, 1, 0, 0);
    DkCmdList dynamic_cmd = dkCmdBufFinishList(sDekoRenderer.command_buffer);
    if (dynamic_cmd == 0) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    dkQueueSubmitCommands(sDekoRenderer.queue, dynamic_cmd);
    if (dkQueueIsInErrorState(sDekoRenderer.queue)) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    sDekoRenderer.draw_triangle_calls++;
    sDekoRenderer.drawn_triangles += (int)buf_vbo_num_tris;
    if (textured) {
        sDekoRenderer.textured_triangles += (int)buf_vbo_num_tris;
    }
    sDekoRenderer.dynamic_vbo_ready = true;
}

static void sm64nx_gfx_deko_draw_rgba_texture_triangle_probe(void) {
    if (!sDekoRenderer.initialized || !sDekoRenderer.frame_active || !sDekoRenderer.rgba_texture_ready) {
        return;
    }

    const size_t vertex_count = 3;
    const size_t required_bytes = vertex_count * sizeof(Sm64NxGfxTexturedVboVertex);
    if (SM64NX_GFX_DEKO_TEXTURE_VBO_OFFSET + required_bytes > SM64NX_GFX_DEKO_VERTEXMEM_SIZE) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    Sm64NxGfxTexturedVboVertex* vertices =
        (Sm64NxGfxTexturedVboVertex*)((uint8_t*)dkMemBlockGetCpuAddr(sDekoRenderer.vertex_mem) +
                                      SM64NX_GFX_DEKO_TEXTURE_VBO_OFFSET);
    const Sm64NxGfxTexturedVboVertex triangle[] = {
        { { -0.90f,  0.75f, 0.0f, 1.0f }, { 0.0f, 0.0f } },
        { { -0.15f, -0.75f, 0.0f, 1.0f }, { 1.0f, 1.0f } },
        { { -0.95f, -0.65f, 0.0f, 1.0f }, { 0.0f, 1.0f } },
    };
    memcpy(vertices, triangle, sizeof(triangle));

    DkShader const* shaders[] = { &sDekoRenderer.texture_vertex_shader,
                                  &sDekoRenderer.texture_fragment_shader };
    DkRasterizerState rasterizer_state;
    DkColorState color_state;
    DkColorWriteState color_write_state;
    DkBlendState blend_state;
    DkVtxAttribState attrib_state[] = {
        { 0, 0, offsetof(Sm64NxGfxTexturedVboVertex, position), DkVtxAttribSize_4x32, DkVtxAttribType_Float, 0 },
        { 0, 0, offsetof(Sm64NxGfxTexturedVboVertex, texcoord), DkVtxAttribSize_2x32, DkVtxAttribType_Float, 0 },
    };
    DkVtxBufferState buffer_state[] = {
        { sizeof(Sm64NxGfxTexturedVboVertex), 0 },
    };
    dkRasterizerStateDefaults(&rasterizer_state);
    dkColorStateDefaults(&color_state);
    dkColorWriteStateDefaults(&color_write_state);
    dkBlendStateDefaults(&blend_state);
    dkColorStateSetBlendEnable(&color_state, 0, sDekoRenderer.alpha_blend);

    const DkViewport viewport = {
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[0] : 0),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[1] : 0),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[2] : SM64NX_GFX_DEKO_FB_WIDTH),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[3] : SM64NX_GFX_DEKO_FB_HEIGHT),
        0.0f,
        1.0f,
    };
    const DkScissor scissor = {
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[0] : 0,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[1] : 0,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[2] : SM64NX_GFX_DEKO_FB_WIDTH,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[3] : SM64NX_GFX_DEKO_FB_HEIGHT,
    };
    const DkResHandle texture_handle = dkMakeTextureHandle(0, 0);

    dkCmdBufSetViewports(sDekoRenderer.command_buffer, 0, &viewport, 1);
    dkCmdBufSetScissors(sDekoRenderer.command_buffer, 0, &scissor, 1);
    dkCmdBufBindShaders(sDekoRenderer.command_buffer, DkStageFlag_GraphicsMask, shaders,
                        sizeof(shaders) / sizeof(shaders[0]));
    dkCmdBufBindRasterizerState(sDekoRenderer.command_buffer, &rasterizer_state);
    dkCmdBufBindColorState(sDekoRenderer.command_buffer, &color_state);
    dkCmdBufBindColorWriteState(sDekoRenderer.command_buffer, &color_write_state);
    dkCmdBufBindBlendState(sDekoRenderer.command_buffer, 0, &blend_state);
    dkCmdBufBindTexture(sDekoRenderer.command_buffer, DkStage_Fragment, 0, texture_handle);
    dkCmdBufBindVtxBuffer(sDekoRenderer.command_buffer,
                          0,
                          dkMemBlockGetGpuAddr(sDekoRenderer.vertex_mem) + SM64NX_GFX_DEKO_TEXTURE_VBO_OFFSET,
                          (uint32_t)required_bytes);
    dkCmdBufBindVtxAttribState(sDekoRenderer.command_buffer, attrib_state,
                               sizeof(attrib_state) / sizeof(attrib_state[0]));
    dkCmdBufBindVtxBufferState(sDekoRenderer.command_buffer, buffer_state,
                               sizeof(buffer_state) / sizeof(buffer_state[0]));
    dkCmdBufDraw(sDekoRenderer.command_buffer, DkPrimitive_Triangles, (uint32_t)vertex_count, 1, 0, 0);

    DkCmdList texture_cmd = dkCmdBufFinishList(sDekoRenderer.command_buffer);
    if (texture_cmd == 0) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    dkQueueSubmitCommands(sDekoRenderer.queue, texture_cmd);
    dkQueueWaitIdle(sDekoRenderer.queue);
    if (dkQueueIsInErrorState(sDekoRenderer.queue)) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    sDekoRenderer.rgba_texture_triangle_drawn = true;
    sDekoRenderer.textured_triangles += 1;
}

static void sm64nx_gfx_deko_write_rect_vertices(Sm64NxGfxSimpleVboVertex* vertices, size_t* index,
                                                float x0, float y0, float x1, float y1,
                                                float r, float g, float b) {
    const Sm64NxGfxSimpleVboVertex rect[] = {
        { { x0, y1, 0.0f, 1.0f }, { r, g, b } },
        { { x1, y1, 0.0f, 1.0f }, { r, g, b } },
        { { x1, y0, 0.0f, 1.0f }, { r, g, b } },
        { { x0, y1, 0.0f, 1.0f }, { r, g, b } },
        { { x1, y0, 0.0f, 1.0f }, { r, g, b } },
        { { x0, y0, 0.0f, 1.0f }, { r, g, b } },
    };
    memcpy(&vertices[*index], rect, sizeof(rect));
    *index += sizeof(rect) / sizeof(rect[0]);
}

static void sm64nx_gfx_deko_draw_djui_no_rom_frame_probe(void) {
    if (!sDekoRenderer.initialized || !sDekoRenderer.frame_active) {
        return;
    }

    const size_t rect_count = 4;
    const size_t vertex_count = rect_count * 6;
    const size_t required_bytes = vertex_count * sizeof(Sm64NxGfxSimpleVboVertex);
    if (SM64NX_GFX_DEKO_DJUI_VBO_OFFSET + required_bytes > SM64NX_GFX_DEKO_VERTEXMEM_SIZE) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    Sm64NxGfxSimpleVboVertex* vertices =
        (Sm64NxGfxSimpleVboVertex*)((uint8_t*)dkMemBlockGetCpuAddr(sDekoRenderer.vertex_mem) +
                                    SM64NX_GFX_DEKO_DJUI_VBO_OFFSET);
    size_t index = 0;
    sm64nx_gfx_deko_write_rect_vertices(vertices, &index, 0.05f, -0.55f, 0.95f, 0.55f, 0.08f, 0.09f, 0.11f);
    sm64nx_gfx_deko_write_rect_vertices(vertices, &index, 0.05f,  0.30f, 0.95f, 0.55f, 0.05f, 0.34f, 0.74f);
    sm64nx_gfx_deko_write_rect_vertices(vertices, &index, 0.18f, -0.20f, 0.82f, -0.05f, 0.22f, 0.24f, 0.27f);
    sm64nx_gfx_deko_write_rect_vertices(vertices, &index, 0.18f, -0.20f, 0.60f, -0.05f, 0.10f, 0.72f, 0.35f);

    DkShader const* shaders[] = { &sDekoRenderer.vbo_vertex_shader, &sDekoRenderer.fragment_shader };
    DkRasterizerState rasterizer_state;
    DkColorState color_state;
    DkColorWriteState color_write_state;
    DkVtxAttribState attrib_state[] = {
        { 0, 0, offsetof(Sm64NxGfxSimpleVboVertex, position), DkVtxAttribSize_4x32, DkVtxAttribType_Float, 0 },
        { 0, 0, offsetof(Sm64NxGfxSimpleVboVertex, color), DkVtxAttribSize_3x32, DkVtxAttribType_Float, 0 },
    };
    DkVtxBufferState buffer_state[] = {
        { sizeof(Sm64NxGfxSimpleVboVertex), 0 },
    };
    dkRasterizerStateDefaults(&rasterizer_state);
    dkColorStateDefaults(&color_state);
    dkColorWriteStateDefaults(&color_write_state);

    const DkViewport viewport = {
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[0] : 0),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[1] : 0),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[2] : SM64NX_GFX_DEKO_FB_WIDTH),
        (float)(sDekoRenderer.viewport_set ? sDekoRenderer.viewport[3] : SM64NX_GFX_DEKO_FB_HEIGHT),
        0.0f,
        1.0f,
    };
    const DkScissor scissor = {
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[0] : 0,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[1] : 0,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[2] : SM64NX_GFX_DEKO_FB_WIDTH,
        sDekoRenderer.scissor_set ? sDekoRenderer.scissor[3] : SM64NX_GFX_DEKO_FB_HEIGHT,
    };

    dkCmdBufSetViewports(sDekoRenderer.command_buffer, 0, &viewport, 1);
    dkCmdBufSetScissors(sDekoRenderer.command_buffer, 0, &scissor, 1);
    dkCmdBufBindShaders(sDekoRenderer.command_buffer, DkStageFlag_GraphicsMask, shaders,
                        sizeof(shaders) / sizeof(shaders[0]));
    dkCmdBufBindRasterizerState(sDekoRenderer.command_buffer, &rasterizer_state);
    dkCmdBufBindColorState(sDekoRenderer.command_buffer, &color_state);
    dkCmdBufBindColorWriteState(sDekoRenderer.command_buffer, &color_write_state);
    dkCmdBufBindVtxBuffer(sDekoRenderer.command_buffer,
                          0,
                          dkMemBlockGetGpuAddr(sDekoRenderer.vertex_mem) + SM64NX_GFX_DEKO_DJUI_VBO_OFFSET,
                          (uint32_t)required_bytes);
    dkCmdBufBindVtxAttribState(sDekoRenderer.command_buffer, attrib_state,
                               sizeof(attrib_state) / sizeof(attrib_state[0]));
    dkCmdBufBindVtxBufferState(sDekoRenderer.command_buffer, buffer_state,
                               sizeof(buffer_state) / sizeof(buffer_state[0]));
    dkCmdBufDraw(sDekoRenderer.command_buffer, DkPrimitive_Triangles, (uint32_t)vertex_count, 1, 0, 0);

    DkCmdList djui_cmd = dkCmdBufFinishList(sDekoRenderer.command_buffer);
    if (djui_cmd == 0) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    dkQueueSubmitCommands(sDekoRenderer.queue, djui_cmd);
    dkQueueWaitIdle(sDekoRenderer.queue);
    if (dkQueueIsInErrorState(sDekoRenderer.queue)) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    sDekoRenderer.djui_no_rom_frame_drawn = true;
    sDekoRenderer.djui_frame_triangles += (int)(vertex_count / 3);
}

static void gfx_switch_renderer_init(void) {
    sm64nx_gfx_shader_pool_reset();
    if (sDekoRendererEnabled) {
        sm64nx_gfx_deko_init();
    }
}

static void gfx_switch_renderer_on_resize(void) {
}

static void gfx_switch_renderer_start_frame(void) {
    if (!sDekoRenderer.initialized) {
        return;
    }

    sDekoRenderer.acquired_slot = dkQueueAcquireImage(sDekoRenderer.queue, sDekoRenderer.swapchain);
    if (sDekoRenderer.acquired_slot < 0 || sDekoRenderer.acquired_slot >= SM64NX_GFX_DEKO_FB_NUM) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    dkQueueSubmitCommands(sDekoRenderer.queue, sDekoRenderer.bind_framebuffer_cmds[sDekoRenderer.acquired_slot]);
    dkQueueSubmitCommands(sDekoRenderer.queue, sDekoRenderer.render_cmd);
    if (dkQueueIsInErrorState(sDekoRenderer.queue)) {
        sm64nx_gfx_deko_mark_error();
        return;
    }
    sDekoRenderer.frame_active = true;
}

static void gfx_switch_renderer_end_frame(void) {
}

static void gfx_switch_renderer_finish_render(void) {
    if (!sDekoRenderer.initialized || !sDekoRenderer.frame_active) {
        return;
    }

    dkQueuePresentImage(sDekoRenderer.queue, sDekoRenderer.swapchain, sDekoRenderer.acquired_slot);
    dkQueueWaitIdle(sDekoRenderer.queue);
    if (dkQueueIsInErrorState(sDekoRenderer.queue)) {
        sm64nx_gfx_deko_mark_error();
        return;
    }

    sDekoRenderer.presented_frames++;
    sDekoRenderer.frame_active = false;
}

static const char* gfx_switch_renderer_get_name(void) {
    return sDekoRendererEnabled ? "SwitchDekoLifecycle" : "SwitchNull";
}

static void gfx_switch_renderer_shutdown(void) {
    sm64nx_gfx_deko_destroy(false);
}

void sm64nx_gfx_renderer_set_deko_probe_enabled(bool enabled) {
    sDekoRendererEnabled = enabled;
}

void sm64nx_gfx_renderer_set_texture_backend_enabled(bool enabled) {
    sTextureBackendEnabled = enabled;
}

void sm64nx_gfx_renderer_hold_probe_frame(void) {
    svcSleepThread(SM64NX_GFX_DEKO_TRIANGLE_HOLD_NS);
}

Sm64NxGfxPcFrameProbeStatus sm64nx_gfx_renderer_snapshot_pc_frame_probe(void) {
    Sm64NxGfxPcFrameProbeStatus status = { 0 };
    status.init_ok = sDekoRenderer.initialized && !sDekoRenderer.had_error;
    status.texture_backend_skipped = sDekoRenderer.texture_backend_skipped;
    status.presented_frames = sDekoRenderer.presented_frames;
    status.draw_triangle_calls = sDekoRenderer.draw_triangle_calls;
    status.drawn_triangles = sDekoRenderer.drawn_triangles;
    status.textured_triangles = sDekoRenderer.textured_triangles;
    status.skipped_textured_triangles = sDekoRenderer.skipped_textured_triangles;
    status.texture_uploads = sDekoRenderer.texture_uploads;
    status.sampler_updates = sDekoRenderer.sampler_updates;
    status.queue_error = sDekoRenderer.had_error;
    status.finish_ok = status.presented_frames == 1 && !sDekoRenderer.frame_active && !sDekoRenderer.had_error;
    status.run_ok = status.draw_triangle_calls >= 1 && status.drawn_triangles >= 2 &&
                    !sDekoRenderer.had_error;
    status.shutdown_ok = !sDekoRenderer.initialized && sDekoRenderer.device == NULL;
    return status;
}

Sm64NxGfxRendererLifecycleProbeStatus sm64nx_gfx_renderer_lifecycle_probe(void) {
    Sm64NxGfxRendererLifecycleProbeStatus status = { 0 };

    sDekoRendererEnabled = true;
    gfx_switch_renderer_api.init();
    status.init_ok = sDekoRenderer.initialized && !sDekoRenderer.had_error;

    if (status.init_ok) {
        gfx_switch_renderer_api.start_frame();
        status.acquired_slot = sDekoRenderer.acquired_slot;
        status.start_frame_ok = sDekoRenderer.frame_active && !sDekoRenderer.had_error;

        const uint32_t texture_id = gfx_switch_renderer_api.new_texture();
        uint8_t texture_pixels[SM64NX_GFX_TEXTURE_PROBE_WIDTH * SM64NX_GFX_TEXTURE_PROBE_HEIGHT * 4];
        for (int y = 0; y < SM64NX_GFX_TEXTURE_PROBE_HEIGHT; y++) {
            for (int x = 0; x < SM64NX_GFX_TEXTURE_PROBE_WIDTH; x++) {
                uint8_t* pixel = &texture_pixels[(y * SM64NX_GFX_TEXTURE_PROBE_WIDTH + x) * 4];
                const bool left = x < SM64NX_GFX_TEXTURE_PROBE_WIDTH / 2;
                const bool top = y < SM64NX_GFX_TEXTURE_PROBE_HEIGHT / 2;
                pixel[0] = top ? (left ? 255 : 0) : (left ? 0 : 255);
                pixel[1] = top ? (left ? 0 : 255) : (left ? 0 : 255);
                pixel[2] = top ? 0 : (left ? 255 : 255);
                pixel[3] = 255;
            }
        }
        gfx_switch_renderer_api.select_texture(0, texture_id);
        gfx_switch_renderer_api.upload_texture(texture_pixels,
                                               SM64NX_GFX_TEXTURE_PROBE_WIDTH,
                                               SM64NX_GFX_TEXTURE_PROBE_HEIGHT);
        gfx_switch_renderer_api.set_sampler_parameters(0, false, SM64NX_GFX_G_TX_CLAMP, SM64NX_GFX_G_TX_CLAMP);
        gfx_switch_renderer_api.set_depth_test(true);
        gfx_switch_renderer_api.set_depth_mask(true);
        gfx_switch_renderer_api.set_zmode_decal(false);
        gfx_switch_renderer_api.set_use_alpha(true);
        gfx_switch_renderer_api.set_viewport(0, 0, SM64NX_GFX_DEKO_FB_WIDTH, SM64NX_GFX_DEKO_FB_HEIGHT);
        gfx_switch_renderer_api.set_scissor(0, 0, SM64NX_GFX_DEKO_FB_WIDTH, SM64NX_GFX_DEKO_FB_HEIGHT);

        float simple_vbo[] = {
             0.00f,  0.55f, 0.0f, 1.0f, 1.0f, 0.2f, 0.2f,
            -0.55f, -0.55f, 0.0f, 1.0f, 0.2f, 1.0f, 0.2f,
             0.55f, -0.55f, 0.0f, 1.0f, 0.2f, 0.3f, 1.0f,
        };
        gfx_switch_renderer_api.draw_triangles(simple_vbo,
                                               sizeof(simple_vbo) / sizeof(simple_vbo[0]),
                                               1);
        sm64nx_gfx_deko_draw_rgba_texture_triangle_probe();
        sm64nx_gfx_deko_draw_djui_no_rom_frame_probe();

        gfx_switch_renderer_api.end_frame();
        gfx_switch_renderer_api.finish_render();
        status.presented_frames = sDekoRenderer.presented_frames;
        status.finish_render_ok = status.presented_frames == 1 && !sDekoRenderer.frame_active &&
                                  !sDekoRenderer.had_error;
        status.solid_triangle_ok = sDekoRenderer.solid_triangle_ready && status.finish_render_ok;
        status.dynamic_vbo_ok = sDekoRenderer.dynamic_vbo_ready && status.finish_render_ok;
        status.state_surface_ok = sDekoRenderer.viewport_set && sDekoRenderer.scissor_set &&
                                  sDekoRenderer.depth_test && sDekoRenderer.depth_mask &&
                                  sDekoRenderer.alpha_blend && sDekoRenderer.texture_uploads == 1 &&
                                  sDekoRenderer.texture_upload_width == SM64NX_GFX_TEXTURE_PROBE_WIDTH &&
                                  sDekoRenderer.texture_upload_height == SM64NX_GFX_TEXTURE_PROBE_HEIGHT &&
                                  sDekoRenderer.sampler_updates == 1 &&
                                  sDekoRenderer.selected_texture_ids[0] == texture_id;
        status.rgba_texture_ok = sDekoRenderer.rgba_texture_ready && sDekoRenderer.rgba_texture_triangle_drawn &&
                                 sDekoRenderer.textured_triangles == 1 && status.finish_render_ok;
        status.djui_no_rom_frame_ok = sDekoRenderer.djui_no_rom_frame_drawn &&
                                      sDekoRenderer.djui_frame_triangles == 8 &&
                                      status.finish_render_ok;
        status.draw_triangle_calls = sDekoRenderer.draw_triangle_calls;
        status.drawn_triangles = sDekoRenderer.drawn_triangles;
        status.textured_triangles = sDekoRenderer.textured_triangles;
        status.djui_frame_triangles = sDekoRenderer.djui_frame_triangles;
        status.texture_uploads = sDekoRenderer.texture_uploads;
        status.sampler_updates = sDekoRenderer.sampler_updates;
        svcSleepThread(SM64NX_GFX_DEKO_TRIANGLE_HOLD_NS);
    }

    status.queue_error = sDekoRenderer.had_error;
    gfx_switch_renderer_api.shutdown();
    status.shutdown_ok = !sDekoRenderer.initialized && sDekoRenderer.device == NULL;
    sDekoRendererEnabled = false;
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
