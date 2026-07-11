#ifdef __MINGW32__
#define FOR_WINDOWS 1
#else
#define FOR_WINDOWS 0
#endif

#include <SDL2/SDL.h>

#if defined(_WIN32)
#include <windows.h>
#endif

#if FOR_WINDOWS
#define GLEW_STATIC
#include <GL/glew.h>

#define GL_GLEXT_PROTOTYPES 1
#include <SDL2/SDL_opengl.h>
#else
#define GL_GLEXT_PROTOTYPES 1

#ifdef OSX_BUILD
#include <SDL2/SDL_opengl.h>
#else
#include <SDL2/SDL_opengles2.h>
#endif

#endif // End of OS-Specific GL defines

#include <stdio.h>
#include <unistd.h>

#if defined(__SWITCH__)
#include "sm64nx_platform.h"
#endif

#include "gfx_window_manager_api.h"
#include "gfx_screen_config.h"
#include "gfx_opengl.h"
#include "../pc_main.h"
#include "../configfile.h"
#include "../cliopts.h"

#include "pc/controller/controller_keyboard.h"
#include "pc/controller/controller_sdl.h"
#include "pc/controller/controller_bind_mapping.h"
#include "pc/utils/misc.h"
#include "pc/mods/mod_import.h"
#include "pc/rom_checker.h"

#ifndef GL_MAX_SAMPLES
#define GL_MAX_SAMPLES 0x8D57
#endif

// TODO: figure out if this shit even works
#ifdef VERSION_EU
# define FRAMERATE 25
#else
# define FRAMERATE 30
#endif

static SDL_Window *wnd;
static SDL_GLContext ctx = NULL;

static kb_callback_t kb_key_down = NULL;
static kb_callback_t kb_key_up = NULL;
static void (*kb_all_keys_up)(void) = NULL;
static void (*kb_text_input)(char*) = NULL;
static void (*kb_text_editing)(char*, int) = NULL;

static void (*m_scroll)(float, float) = NULL;

#if defined(__SWITCH__)
static bool sVsyncActive = false;
static bool sRefreshPresentationTiming = true;
#endif

#define IS_FULLSCREEN() ((SDL_GetWindowFlags(wnd) & SDL_WINDOW_FULLSCREEN_DESKTOP) != 0)

static inline void gfx_sdl_set_vsync(const bool enabled) {
#if defined(__SWITCH__)
    (void)enabled;
    // Mesa's swap blocking has uneven cadence on Switch. Presentation is paced
    // explicitly by pc_main, including when the user selects VSync.
    const int result = SDL_GL_SetSwapInterval(0);
#else
    const int result = SDL_GL_SetSwapInterval(enabled ? 1 : 0);
#endif
#if defined(__SWITCH__)
    sVsyncActive = false;
    if (result != 0) {
        char line[256];
        snprintf(line, sizeof(line), "graphics: SDL_GL_SetSwapInterval(0) failed: %s", SDL_GetError());
        sm64nx_append_log_line(line);
    }
#else
    (void)result;
#endif
}

#if defined(__SWITCH__)
bool gfx_sdl_vsync_active(void) {
    return sVsyncActive;
}
#endif

static void gfx_sdl_set_fullscreen(void) {
    if (configWindow.reset)
        configWindow.fullscreen = false;
    if (configWindow.fullscreen == IS_FULLSCREEN())
        return;
    if (configWindow.fullscreen) {
        SDL_SetWindowFullscreen(wnd, SDL_WINDOW_FULLSCREEN_DESKTOP);
    } else {
        SDL_SetWindowFullscreen(wnd, 0);
        SDL_ShowCursor(1);
        configWindow.exiting_fullscreen = true;
    }
}

static void gfx_sdl_reset_dimension_and_pos(void) {
    if (configWindow.exiting_fullscreen) {
        configWindow.exiting_fullscreen = false;
        SDL_ShowCursor(0);
    }

    if (configWindow.reset) {
        configWindow.x = WAPI_WIN_CENTERPOS;
        configWindow.y = WAPI_WIN_CENTERPOS;
        configWindow.w = DESIRED_SCREEN_WIDTH;
        configWindow.h = DESIRED_SCREEN_HEIGHT;
        configWindow.reset = false;
    } else if (!configWindow.settings_changed) {
        return;
    }

    int xpos = (configWindow.x == WAPI_WIN_CENTERPOS) ? SDL_WINDOWPOS_CENTERED : configWindow.x;
    int ypos = (configWindow.y == WAPI_WIN_CENTERPOS) ? SDL_WINDOWPOS_CENTERED : configWindow.y;

    SDL_SetWindowSize(wnd, configWindow.w, configWindow.h);
    SDL_SetWindowPosition(wnd, xpos, ypos);
#if defined(__SWITCH__)
    int drawableW = 0;
    int drawableH = 0;
    char line[160];
    SDL_GL_GetDrawableSize(wnd, &drawableW, &drawableH);
    snprintf(line, sizeof(line), "graphics: resized window %dx%d, drawable %dx%d",
             configWindow.w, configWindow.h, drawableW, drawableH);
    sm64nx_append_log_line(line);
#endif
    // in case vsync changed
    gfx_sdl_set_vsync(configWindow.vsync);
}

static void gfx_sdl_init(const char *window_title) {
#if defined(_WIN32)
    SetProcessDPIAware();
#endif

    SDL_SetHint(SDL_HINT_VIDEO_X11_NET_WM_BYPASS_COMPOSITOR, "0");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        sys_fatal("SDL video initialization failed: %s", SDL_GetError());
    }
#if defined(__SWITCH__)
    // Disabling it increases and stabilizes performance,
    // I will leave it like this until I find another solution for the performance issues.
    configWindow.msaa = 0;
#endif
#if !defined(__SWITCH__)
    SDL_StartTextInput();
#endif

    if (configWindow.msaa > 0) {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, configWindow.msaa);
    } else {
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
    }

    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

#ifdef USE_GLES
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);  // These attributes allow for hardware acceleration on RPis.
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#endif

    int xpos = (configWindow.x == WAPI_WIN_CENTERPOS) ? SDL_WINDOWPOS_CENTERED : configWindow.x;
    int ypos = (configWindow.y == WAPI_WIN_CENTERPOS) ? SDL_WINDOWPOS_CENTERED : configWindow.y;

#if defined(__SWITCH__)
    if (configSwitchPerformanceMode) {
        configWindow.w = 960;
        configWindow.h = 540;
    } else {
        configWindow.w = 1280;
        configWindow.h = 720;
    }
    configWindow.fullscreen = false;
    configWindow.reset = false;
    xpos = 0;
    ypos = 0;
    sm64nx_append_log_line("graphics: creating Switch SDL/GLES window");
#endif

    wnd = SDL_CreateWindow(
        window_title,
        xpos, ypos, configWindow.w, configWindow.h,
        SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN
#if !defined(__SWITCH__)
        | SDL_WINDOW_RESIZABLE
#endif
    );
#if defined(__SWITCH__)
    if (wnd == NULL) {
        char line[256];
        snprintf(line, sizeof(line), "graphics: preferred GLES surface failed (%dx%d, MSAA %u): %s; retrying safe mode",
                 configWindow.w, configWindow.h, configWindow.msaa, SDL_GetError());
        sm64nx_append_log_line(line);

        configWindow.msaa = 0;
        configWindow.w = 1280;
        configWindow.h = 720;
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 0);
        SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 0);
        SDL_ClearError();
        wnd = SDL_CreateWindow(window_title, 0, 0, configWindow.w, configWindow.h,
                               SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
    }
#endif
    if (wnd == NULL) {
        sys_fatal("SDL window creation failed: %s", SDL_GetError());
    }
    ctx = SDL_GL_CreateContext(wnd);
    if (ctx == NULL) {
        sys_fatal("SDL OpenGL ES context creation failed: %s", SDL_GetError());
    }

#if defined(__SWITCH__)
    int drawableW = 0;
    int drawableH = 0;
    char line[160];
    SDL_GL_GetDrawableSize(wnd, &drawableW, &drawableH);
    snprintf(line, sizeof(line), "graphics: Switch SDL/GLES context ready, drawable %dx%d", drawableW, drawableH);
    sm64nx_append_log_line(line);
#endif

    gfx_sdl_set_vsync(configWindow.vsync);

    gfx_sdl_set_fullscreen();
    if (configWindow.fullscreen) {
        SDL_ShowCursor(SDL_DISABLE);
    }

#if !defined(__SWITCH__)
    controller_bind_init();
#endif
}

bool gfx_sdl_check_opengl_compatibility(void) {
    if (!(SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO)) {
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
            return false;
        }
    }

    // hidden window
    SDL_Window* window = SDL_CreateWindow(
        "",
        SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, 1, 1,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN
    );

    if (!window) {
        return false;
    }

    SDL_GLContext ctx = SDL_GL_CreateContext(window);

    if (!ctx) {
        SDL_DestroyWindow(window);
        return false;
    }

    SDL_GL_MakeCurrent(window, ctx);
    bool validVersion = gfx_opengl_check_compatibility();

    SDL_GL_DeleteContext(ctx);
    SDL_DestroyWindow(window);

    return validVersion;
}

static void gfx_sdl_main_loop(void (*run_one_game_iter)(void)) {
    run_one_game_iter();
}

static void gfx_sdl_get_dimensions(uint32_t *width, uint32_t *height) {
    int w, h;
    SDL_GetWindowSize(wnd, &w, &h);
    if (width) *width = w;
    if (height) *height = h;
}

static void gfx_sdl_onkeydown(int scancode) {
    const Uint8 *state = SDL_GetKeyboardState(NULL);

    if ((state[SDL_SCANCODE_LALT] || state[SDL_SCANCODE_RALT]) && state[SDL_SCANCODE_RETURN]) {
        configWindow.fullscreen = !configWindow.fullscreen;
        configWindow.settings_changed = true;
        return;
    }

    if (kb_key_down)
#if defined(__SWITCH__)
        kb_key_down(scancode);
#else
        kb_key_down(translate_sdl_scancode(scancode));
#endif
}

static void gfx_sdl_onkeyup(int scancode) {
    if (kb_key_up)
#if defined(__SWITCH__)
        kb_key_up(scancode);
#else
        kb_key_up(translate_sdl_scancode(scancode));
#endif
}

static void gfx_sdl_onscroll(float x, float y) {
    if (m_scroll)
        m_scroll(x, y);
}

static void gfx_sdl_ondropfile(char* path) {
#ifdef _WIN32
    char portable_path[SYS_MAX_PATH];
    if (sys_windows_short_path_from_mbs(portable_path, SYS_MAX_PATH, path)) {
        if (!gRomIsValid) {
            rom_on_drop_file(portable_path);
        } else if (gGameInited) {
            mod_import_file(portable_path);
        }
    }
#else
    if (!gRomIsValid) {
        rom_on_drop_file(path);
    } else if (gGameInited) {
        mod_import_file(path);
    }
#endif
}

static void gfx_sdl_handle_events(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_TEXTINPUT:
                if (kb_text_input != NULL) {
                    kb_text_input(event.text.text);
                }
                break;
            case SDL_TEXTEDITING: //IME composition
                if (kb_text_editing != NULL) {
                    kb_text_editing(event.edit.text,event.edit.start);
                }
                break;
            case SDL_KEYDOWN:
                gfx_sdl_onkeydown(event.key.keysym.scancode);
                break;
            case SDL_KEYUP:
                gfx_sdl_onkeyup(event.key.keysym.scancode);
                break;
            case SDL_MOUSEWHEEL:
                gfx_sdl_onscroll(event.wheel.preciseX, event.wheel.preciseY);
                break;
            case SDL_WINDOWEVENT:
                if (!IS_FULLSCREEN()) {
                    switch (event.window.event) {
                        case SDL_WINDOWEVENT_MOVED:
                            if (!configWindow.exiting_fullscreen) {
                                if (event.window.data1 >= 0) configWindow.x = event.window.data1;
                                if (event.window.data2 >= 0) configWindow.y = event.window.data2;
                            }
                            break;
                        case SDL_WINDOWEVENT_SIZE_CHANGED:
                            configWindow.w = event.window.data1;
                            configWindow.h = event.window.data2;
                            break;
                    }
                }
                break;
            case SDL_DROPFILE:
                gfx_sdl_ondropfile(event.drop.file);
                break;
            case SDL_QUIT:
                game_exit();
                break;
#if defined(__SWITCH__)
            case SDL_APP_DIDENTERFOREGROUND:
                sRefreshPresentationTiming = true;
                break;
#endif
        }
    }

    if (configWindow.settings_changed) {
        gfx_sdl_set_fullscreen();
        gfx_sdl_reset_dimension_and_pos();
        configWindow.settings_changed = false;
    }
}

static void gfx_sdl_set_keyboard_callbacks(kb_callback_t on_key_down, kb_callback_t on_key_up,
void (*on_all_keys_up)(void), void (*on_text_input)(char*), void (*on_text_editing)(char*, int))
{
    kb_key_down = on_key_down;
    kb_key_up = on_key_up;
    kb_all_keys_up = on_all_keys_up;
    kb_text_input = on_text_input;
    kb_text_editing = on_text_editing;
}

static void gfx_sdl_set_scroll_callback(void (*on_scroll)(float, float)) {
    m_scroll = on_scroll;
}

static bool gfx_sdl_start_frame(void) {
    return true;
}

static void gfx_sdl_swap_buffers_begin(void) {
    SDL_GL_SwapWindow(wnd);
#if defined(__SWITCH__)
    // The Switch video driver may only finalize presentation state after the
    // first swap or after returning from a system applet. Reapply the interval
    // once at that boundary instead of requiring a resolution-mode toggle.
    if (sRefreshPresentationTiming) {
        gfx_sdl_set_vsync(configWindow.vsync);
        sRefreshPresentationTiming = false;
    }
#endif
}

static void gfx_sdl_swap_buffers_end(void) {
#if defined(__SWITCH__)
    // Do not report a frame before Mesa has actually completed its GPU work.
    // This also prevents an overloaded scene from building an uneven queue.
    glFinish();
#endif
}

static double gfx_sdl_get_time(void) {
    return 0.0;
}

static void gfx_sdl_delay(u32 ms) {
    SDL_Delay(ms);
}

static int gfx_sdl_get_max_msaa(void) {
#if defined(__SWITCH__)
    return 0;
#else
    int maxSamples = 0;
    glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
    if (maxSamples > 16) { maxSamples = 16; }
    return maxSamples;
#endif
}

static void gfx_sdl_set_window_title(const char* title) {
    SDL_SetWindowTitle(wnd, title);
}

static void gfx_sdl_reset_window_title(void) {
    SDL_SetWindowTitle(wnd, TITLE);
}

static void gfx_sdl_shutdown(void) {
    if (SDL_WasInit(0)) {
        if (ctx) { SDL_GL_DeleteContext(ctx); ctx = NULL; }
        if (wnd) { SDL_DestroyWindow(wnd); wnd = NULL; }
        SDL_Quit();
    }
}

static bool gfx_sdl_has_focus(void) {
    return (SDL_GetWindowFlags(wnd) & SDL_WINDOW_INPUT_FOCUS);
}

static void gfx_sdl_start_text_input(void) {
#if !defined(__SWITCH__)
    SDL_StartTextInput();
#endif
}

static void gfx_sdl_stop_text_input(void) {
#if !defined(__SWITCH__)
    SDL_StopTextInput();
#endif
}

static char* gfx_sdl_get_clipboard_text(void) {
    static char clipboard_buf[WAPI_CLIPBOARD_BUFSIZ];

    char* text = SDL_GetClipboardText();
    strncpy(clipboard_buf, text, WAPI_CLIPBOARD_BUFSIZ - 1);
    SDL_free(text);

    clipboard_buf[WAPI_CLIPBOARD_BUFSIZ - 1] = '\0';
    return clipboard_buf;
}

static void gfx_sdl_set_clipboard_text(const char* text) { SDL_SetClipboardText(text); }
static void gfx_sdl_set_cursor_visible(bool visible) { SDL_ShowCursor(visible ? SDL_ENABLE : SDL_DISABLE); }

struct GfxWindowManagerAPI gfx_sdl = {
    gfx_sdl_init,
    gfx_sdl_set_keyboard_callbacks,
    gfx_sdl_set_scroll_callback,
    gfx_sdl_main_loop,
    gfx_sdl_get_dimensions,
    gfx_sdl_handle_events,
    gfx_sdl_start_frame,
    gfx_sdl_swap_buffers_begin,
    gfx_sdl_swap_buffers_end,
    gfx_sdl_get_time,
    gfx_sdl_shutdown,
    gfx_sdl_start_text_input,
    gfx_sdl_stop_text_input,
    gfx_sdl_get_clipboard_text,
    gfx_sdl_set_clipboard_text,
    gfx_sdl_set_cursor_visible,
    gfx_sdl_delay,
    gfx_sdl_get_max_msaa,
    gfx_sdl_set_window_title,
    gfx_sdl_reset_window_title,
    gfx_sdl_has_focus
};
