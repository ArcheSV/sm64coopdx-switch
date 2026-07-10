#include "sm64nx_gfx.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <switch.h>

#include "sm64nx_platform.h"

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
    while (appletMainLoop()) {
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
    consoleUpdate(NULL);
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
    (void)new_prg;
}

static struct ShaderProgram* gfx_switch_renderer_create_and_load_new_shader(struct ColorCombiner* cc) {
    (void)cc;
    return NULL;
}

static struct ShaderProgram* gfx_switch_renderer_lookup_shader(struct ColorCombiner* cc) {
    (void)cc;
    return NULL;
}

static void gfx_switch_renderer_shader_get_info(struct ShaderProgram* prg, uint8_t* num_inputs, bool used_textures[2]) {
    (void)prg;
    *num_inputs = 0;
    used_textures[0] = false;
    used_textures[1] = false;
}

static uint32_t gfx_switch_renderer_new_texture(void) {
    static uint32_t next_texture_id = 1;
    return next_texture_id++;
}

static void gfx_switch_renderer_select_texture(int tile, uint32_t texture_id) {
    (void)tile;
    (void)texture_id;
}

static void gfx_switch_renderer_upload_texture(const uint8_t* rgba32_buf, int width, int height) {
    (void)rgba32_buf;
    (void)width;
    (void)height;
}

static void gfx_switch_renderer_set_sampler_parameters(int sampler, bool linear_filter, uint32_t cms, uint32_t cmt) {
    (void)sampler;
    (void)linear_filter;
    (void)cms;
    (void)cmt;
}

static void gfx_switch_renderer_set_depth_test(bool depth_test) {
    (void)depth_test;
}

static void gfx_switch_renderer_set_depth_mask(bool z_upd) {
    (void)z_upd;
}

static void gfx_switch_renderer_set_zmode_decal(bool zmode_decal) {
    (void)zmode_decal;
}

static void gfx_switch_renderer_set_viewport(int x, int y, int width, int height) {
    (void)x;
    (void)y;
    (void)width;
    (void)height;
}

static void gfx_switch_renderer_set_scissor(int x, int y, int width, int height) {
    (void)x;
    (void)y;
    (void)width;
    (void)height;
}

static void gfx_switch_renderer_set_use_alpha(bool use_alpha) {
    (void)use_alpha;
}

static void gfx_switch_renderer_draw_triangles(float buf_vbo[], size_t buf_vbo_len, size_t buf_vbo_num_tris) {
    (void)buf_vbo;
    (void)buf_vbo_len;
    (void)buf_vbo_num_tris;
}

static void gfx_switch_renderer_init(void) {
}

static void gfx_switch_renderer_on_resize(void) {
}

static void gfx_switch_renderer_start_frame(void) {
}

static void gfx_switch_renderer_end_frame(void) {
}

static void gfx_switch_renderer_finish_render(void) {
}

static const char* gfx_switch_renderer_get_name(void) {
    return "SwitchNull";
}

static void gfx_switch_renderer_shutdown(void) {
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
