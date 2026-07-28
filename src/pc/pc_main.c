#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <unistd.h>
#include <SDL2/SDL.h>

#include "sm64.h"

#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_LUA)
#define SM64NX_PC_MAIN_ENABLE_LUA 1
#endif

#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_NETWORK)
#define SM64NX_PC_MAIN_ENABLE_NETWORK 1
#endif

#if defined(SM64NX_PC_MAIN_ENABLE_LUA)
#include "pc/lua/smlua.h"
#include "pc/lua/utils/smlua_text_utils.h"
#include "pc/lua/utils/smlua_audio_utils.h"
#include "lua/smlua.h"
#endif

#include "game/memory.h"
#include "audio/data.h"
#include "audio/external.h"

#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK)
#include "network/network.h"
#endif

#include "rom_assets.h"
#include "rom_checker.h"
#include "pc_main.h"
#include "loading.h"
#include "cliopts.h"
#include "configfile.h"
#if !defined(__SWITCH__)
#include "thread.h"
#endif
#include "controller/controller_api.h"
#if !defined(__SWITCH__)
#include "controller/controller_keyboard.h"
#include "controller/controller_mouse.h"
#endif
#include "fs/fs.h"

#include "game/display.h" // for gGlobalTimer
#include "game/game_init.h"
#include "game/main.h"
#include "game/rumble_init.h"

#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK)
#include "pc/network/version.h"
#include "pc/network/socket/socket.h"
#include "pc/network/network_player.h"
#include "pc/update_checker.h"
#endif
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
#include "pc/djui/djui.h"
#include "pc/djui/djui_unicode.h"
#include "pc/djui/djui_panel.h"
#include "pc/djui/djui_panel_modlist.h"
#include "pc/djui/djui_ctx_display.h"
#include "pc/djui/djui_fps_display.h"
#include "pc/djui/djui_lua_profiler.h"
#elif defined(SM64NX_ENABLE_DJUI_HUD)
#include "pc/djui/djui_unicode.h"
#endif
#include "pc/debuglog.h"
#include "pc/utils/misc.h"
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_MODS)
#include "pc/mods/mods.h"
#endif

#include "debug_context.h"
#include "menu/intro_geo.h"

#include "gfx_dimensions.h"
#include "game/segment2.h"

#include "engine/math_util.h"

#ifdef DISCORD_SDK
#include "pc/discord/discord.h"
#endif

#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK)
#include "pc/mumble/mumble.h"
#endif

#if defined(_WIN32)
#include <windows.h>
#endif

#if defined(__SWITCH__)
#include "sm64nx_audio.h"
#include "sm64nx_offline.h"
#include "sm64nx_platform.h"
#include "gfx/gfx_opengl.h"
#include "gfx/gfx_sdl.h"
#endif

extern Vp gViewportFullscreen;

OSMesg D_80339BEC;
OSMesgQueue gSIEventMesgQueue;

s8 gResetTimer;
s8 D_8032C648;
s8 gDebugLevelSelect;
s8 gShowProfiler;
s8 gShowDebugText;

s32 gRumblePakPfs;
u32 gNumVblanks = 0;

u8 gRenderingInterpolated = 0;
f32 gRenderingDelta = 0;
f32 gFramePercentage = 0.f;

#define FRAMERATE 30
static const f64 sFrameTime = (1.0 / ((double)FRAMERATE));
static f64 sFpsTimeLast = 0;
static f64 sFrameTimeStart = 0;
static u32 sDrawnFrames = 0;

bool gGameInited = false;
bool gGfxInited = false;

f32 gMasterVolume;

u8 gLuaVolumeMaster = 127;
u8 gLuaVolumeLevel = 127;
u8 gLuaVolumeSfx = 127;
u8 gLuaVolumeEnv = 127;

struct AudioAPI* gAudioApi = &audio_null;
struct GfxWindowManagerAPI* gWindowApi = &gfx_dummy_wm_api;
struct GfxRenderingAPI* gRenderApi = &gfx_dummy_renderer_api;

extern void gfx_run(Gfx *commands);
extern void thread5_game_loop(void *arg);
extern void create_next_audio_buffer(s16 *samples, u32 num_samples);
void game_loop_one_iteration(void);

#if defined(__SWITCH__)
static int sSm64NxFirstFrameTraceStage = 0;
static int sSm64NxLoggedFramerateMode = -1;
static u32 sSm64NxLoggedFrameLimit = 0;
static int sSm64NxLoggedVsync = -1;

static void sm64nx_trace_first_frame_stage(int stage, const char* log_line) {
    if (sSm64NxFirstFrameTraceStage < 0 || stage <= sSm64NxFirstFrameTraceStage) {
        return;
    }
    sSm64NxFirstFrameTraceStage = stage;
    sm64nx_append_log_line(log_line);
}

static void sm64nx_log_frame_pacing(u32 target_rate, u32 display_rate) {
    if (sSm64NxLoggedFramerateMode == (int)configFramerateMode &&
        sSm64NxLoggedFrameLimit == configFrameLimit &&
        sSm64NxLoggedVsync == (int)configWindow.vsync) {
        return;
    }

    char line[160];
    snprintf(line, sizeof(line),
             "graphics: pacing mode=%u configured=%u target=%u display=%u vsync=%u",
             (unsigned int)configFramerateMode, configFrameLimit, target_rate,
             display_rate, (unsigned int)configWindow.vsync);
    sm64nx_append_log_line(line);
    sSm64NxLoggedFramerateMode = (int)configFramerateMode;
    sSm64NxLoggedFrameLimit = configFrameLimit;
    sSm64NxLoggedVsync = (int)configWindow.vsync;
}
#endif

void dispatch_audio_sptask(UNUSED struct SPTask *spTask) {}
void set_vblank_handler(UNUSED s32 index, UNUSED struct VblankHandler *handler, UNUSED OSMesgQueue *queue, UNUSED OSMesg *msg) {}

void send_display_list(struct SPTask *spTask) {
    if (!gGameInited) { return; }
    gfx_run((Gfx *)spTask->task.t.data_ptr);
}

#ifdef VERSION_EU
#define SAMPLES_HIGH 560 // gAudioBufferParameters.maxAiBufferLength
#define SAMPLES_LOW 528 // gAudioBufferParameters.minAiBufferLength
#else
#define SAMPLES_HIGH 544
#define SAMPLES_LOW 528
#endif

extern void patch_mtx_before(void);
extern void patch_screen_transition_before(void);
extern void patch_title_screen_before(void);
extern void patch_dialog_before(void);
extern void patch_hud_before(void);
extern void patch_paintings_before(void);
extern void patch_bubble_particles_before(void);
extern void patch_snow_particles_before(void);
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
extern void patch_djui_before(void);
#endif
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI) || defined(SM64NX_ENABLE_DJUI_HUD)
extern void patch_djui_hud_before(void);
#endif
extern void patch_scroll_targets_before(void);

extern void patch_mtx_interpolated(f32 delta);
extern void patch_screen_transition_interpolated(f32 delta);
extern void patch_title_screen_interpolated(f32 delta);
extern void patch_dialog_interpolated(f32 delta);
extern void patch_hud_interpolated(f32 delta);
extern void patch_paintings_interpolated(f32 delta);
extern void patch_bubble_particles_interpolated(f32 delta);
extern void patch_snow_particles_interpolated(f32 delta);
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
extern void patch_djui_interpolated(f32 delta);
#endif
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI) || defined(SM64NX_ENABLE_DJUI_HUD)
extern void patch_djui_hud(f32 delta);
#endif
extern void patch_scroll_targets_interpolated(f32 delta);

static void patch_interpolations_before(void) {
    patch_mtx_before();
    patch_screen_transition_before();
    patch_title_screen_before();
    patch_dialog_before();
    patch_hud_before();
    patch_paintings_before();
    patch_bubble_particles_before();
    patch_snow_particles_before();
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
    patch_djui_before();
#endif
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI) || defined(SM64NX_ENABLE_DJUI_HUD)
    patch_djui_hud_before();
#endif
    patch_scroll_targets_before();
}

static inline void patch_interpolations(f32 delta) {
    patch_mtx_interpolated(delta);
    patch_screen_transition_interpolated(delta);
    patch_title_screen_interpolated(delta);
    patch_dialog_interpolated(delta);
    patch_hud_interpolated(delta);
    patch_paintings_interpolated(delta);
    patch_bubble_particles_interpolated(delta);
    patch_snow_particles_interpolated(delta);
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
    patch_djui_interpolated(delta);
#endif
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI) || defined(SM64NX_ENABLE_DJUI_HUD)
    patch_djui_hud(delta);
#endif
    patch_scroll_targets_interpolated(delta);
}

static void compute_fps(f64 curTime) {
    u32 fps = round((f64) sDrawnFrames / MAX(0.001, curTime - sFpsTimeLast));
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
    djui_fps_display_update(fps);
#else
    (void)fps;
#endif
    sFpsTimeLast = curTime;
    sDrawnFrames = 0;
}

static s32 get_num_frames_to_draw(f64 t, u32 frameLimit) {
    if (frameLimit % FRAMERATE == 0) {
        return frameLimit / FRAMERATE;
    }
    s64 numFramesCurr = (s64) (t * (f64) frameLimit);
    s64 numFramesNext = (s64) ((t + sFrameTime) * (f64) frameLimit);
    return (s32) MAX(1, numFramesNext - numFramesCurr);
}

static u32 get_display_refresh_rate(void) {
    static u32 refreshRate = 0;
#if defined(__SWITCH__)
    static f64 lastRefreshCheck = -1.0;
    const f64 now = clock_elapsed_f64();
    if (refreshRate == 0 || now - lastRefreshCheck >= 1.0) {
        SDL_DisplayMode mode;
        lastRefreshCheck = now;
        if (SDL_GetCurrentDisplayMode(0, &mode) == 0 && mode.refresh_rate >= 30 && mode.refresh_rate <= 240) {
            refreshRate = (u32)mode.refresh_rate;
        } else if (refreshRate == 0) {
            refreshRate = 60;
        }
    }
#else
    if (!refreshRate) {
        SDL_DisplayMode mode;
        if (SDL_GetCurrentDisplayMode(0, &mode) == 0) {
            if (mode.refresh_rate > 0) { refreshRate = (u32) mode.refresh_rate; }
        } else {
            refreshRate = 60;
        }
    }
#endif
    return refreshRate;
}

static u32 get_target_refresh_rate(void) {
    if (configFramerateMode == RRM_MANUAL) { return configFrameLimit; }
    if (configFramerateMode == RRM_UNLIMITED) { return 3000; } // Has no effect
    return get_display_refresh_rate();
}

static void select_graphics_backend(void) {
#if defined(__SWITCH__)
    gWindowApi = &gfx_sdl;
    gRenderApi = &gfx_opengl_api;
    gAudioApi = &audio_switch;
    sm64nx_append_log_line("graphics: SDL2/OpenGL ES backend selected");

    if (!gAudioApi->init()) {
        gAudioApi = &audio_null;
    }
    return;
#else
    if (gCLIOpts.headless) {
        return;
    }

#if defined(_WIN32)
    if (configGraphicsBackend == GAPI_GL && !gfx_sdl_check_opengl_compatibility()) {
        configGraphicsBackend = GAPI_D3D11;
    }
#endif
    int backend = configGraphicsBackend;
#if defined(_WIN32)
    if (gCLIOpts.backend != -1) { backend = gCLIOpts.backend; }
#endif

    switch (backend) {
        case GAPI_GL:
            gWindowApi = &gfx_sdl;
            gRenderApi = &gfx_opengl_api;
            gAudioApi  = &audio_sdl;
            break;
#if defined(_WIN32)
        case GAPI_D3D11:
            gWindowApi = &gfx_dxgi;
            gRenderApi = &gfx_direct3d11_api;
            gAudioApi  = &audio_sdl;
            break;
#endif
        default:
            gWindowApi = &gfx_sdl;
            gRenderApi = &gfx_opengl_api;
            gAudioApi  = &audio_sdl;
            break;
    }

    if (!gAudioApi->init()) {
        gAudioApi = &audio_null;
    }
#endif
}

void produce_interpolation_frames_and_delay(void) {
#if defined(__SWITCH__)
    sm64nx_trace_first_frame_stage(4, "first frame: render begin");
#endif
    u32 refreshRate = get_target_refresh_rate();

    gRenderingInterpolated = true;

    u32 displayRefreshRate = get_display_refresh_rate();
    bool shouldDelay = configFramerateMode != RRM_UNLIMITED;
    bool vsyncActive = configWindow.vsync;
#if defined(__SWITCH__)
    // The Switch display presents at a fixed refresh rate. Uncapped rendering
    // only fills the queue irregularly, so pace it at that physical limit too.
    shouldDelay = true;
    if (configFramerateMode == RRM_UNLIMITED || refreshRate > displayRefreshRate) {
        refreshRate = displayRefreshRate;
    }
    vsyncActive = false;
#endif
    if (vsyncActive && displayRefreshRate <= refreshRate) {
        shouldDelay = false;
        refreshRate = displayRefreshRate;
    }
#if defined(__SWITCH__)
    sm64nx_log_frame_pacing(refreshRate, displayRefreshRate);
#endif

    f64 targetTime = sFrameTimeStart + sFrameTime;
    s32 numFramesToDraw = get_num_frames_to_draw(sFrameTimeStart, refreshRate);

    f64 curTime = clock_elapsed_f64();
    f64 loopStartTime = curTime;
    f64 expectedTime = 0;
    u16 framesDrawn = 0;
    const f64 interpFrameTime = sFrameTime / (f64) numFramesToDraw;

    // interpolate and render
    // make sure to draw at least one frame to prevent the game from freezing completely
    // (including inputs and window events) if the game update duration is greater than 33ms
    do {
        curTime = clock_elapsed_f64();
        ++framesDrawn;

        // when we know how many frames to draw, use a precise delta
        f64 idealTime = shouldDelay ? (sFrameTimeStart + interpFrameTime * framesDrawn) : curTime;
        f32 delta = clamp((idealTime - sFrameTimeStart) / sFrameTime, 0.f, 1.f);
        gFramePercentage = clamp((curTime - sFrameTimeStart) / sFrameTime, 0.f, 1.f);
        gRenderingDelta = delta;

        gfx_start_frame();
#if defined(__SWITCH__)
        sm64nx_trace_first_frame_stage(5, "first frame: frame setup complete");
#endif
        if (!gSkipInterpolationTitleScreen) { patch_interpolations(delta); }
#if defined(__SWITCH__)
        sm64nx_trace_first_frame_stage(6, "first frame: display list begin");
#endif
        send_display_list(gGfxSPTask);
        gfx_end_frame_render();
        gfx_display_frame();

        // delay if our framerate is capped
        if (shouldDelay) {
            expectedTime += (targetTime - curTime) / (f64) numFramesToDraw;
            f64 now = clock_elapsed_f64();
            f64 elapsedTime = now - loopStartTime;
            f64 delay = (expectedTime - elapsedTime);
            if (delay > 0.0) {
                precise_delay_f64(delay);
            }
        }

        sDrawnFrames++;
        if (shouldDelay) { numFramesToDraw--; }
    } while ((curTime = clock_elapsed_f64()) < targetTime && numFramesToDraw > 0);

    // compute and update the frame rate every second
    if ((curTime = clock_elapsed_f64()) >= sFpsTimeLast + 1.0) {
        compute_fps(curTime);
    }

    // advance frame start time
    if (curTime > sFrameTimeStart + 2 * sFrameTime) {
        sFrameTimeStart = curTime;
    } else {
        sFrameTimeStart += sFrameTime;
    }

    gRenderingInterpolated = false;
}

// It's just better to have this off the stack, Because the size isn't small.
// It also may help static analysis and bug catching.
static s16 sAudioBuffer[SAMPLES_HIGH * 2 * 2] = { 0 };

inline static void buffer_audio(void) {
    bool shouldMute = (configMuteFocusLoss && !gWindowApi->has_focus()) || (gMasterVolume == 0);
    if (!shouldMute) {
        set_sequence_player_volume(SEQ_PLAYER_LEVEL, (f32)configMusicVolume / 127.0f * (f32)gLuaVolumeLevel / 127.0f);
        set_sequence_player_volume(SEQ_PLAYER_SFX,   (f32)configSfxVolume / 127.0f * (f32)gLuaVolumeSfx / 127.0f);
        set_sequence_player_volume(SEQ_PLAYER_ENV,   (f32)configEnvVolume / 127.0f * (f32)gLuaVolumeEnv / 127.0f);
    }

    int samplesLeft = gAudioApi->buffered();
    u32 numAudioSamples = samplesLeft < gAudioApi->get_desired_buffered() ? SAMPLES_HIGH : SAMPLES_LOW;
    for (s32 i = 0; i < 2; i++) {
        create_next_audio_buffer(sAudioBuffer + i * (numAudioSamples * 2), numAudioSamples);
    }

    if (!shouldMute) {
        for (u16 i=0; i < ARRAY_COUNT(sAudioBuffer); i++) {
            sAudioBuffer[i] *= gMasterVolume;
        }
        gAudioApi->play((u8 *)sAudioBuffer, 2 * numAudioSamples * 4);
    }
}

void *audio_thread(UNUSED void *arg) {
    // As long as we have an audio api and that we're threaded, Loop.
    while (gAudioApi) {
        f64 curTime = clock_elapsed_f64();

        // Buffer the audio.
        lock_mutex(&gAudioThread);
        buffer_audio();
        unlock_mutex(&gAudioThread);

        // Delay till the next frame for smooth audio at the correct speed.
        // delay
        f64 targetDelta = 1.0 / (f64)FRAMERATE;
        f64 now = clock_elapsed_f64();
        f64 actualDelta = now - curTime;
        if (actualDelta < targetDelta) {
            f64 delay = ((targetDelta - actualDelta) * 1000.0);
            gWindowApi->delay((u32)delay);
        }
    }

    // Exit the thread if our loop breaks.
    exit_thread();

    return NULL;
}

void produce_one_frame(void) {
#if defined(__SWITCH__)
    sm64nx_trace_first_frame_stage(1, "first frame: game update begin");
#if !defined(SM64NX_ENABLE_NETWORK)
    sm64nx_offline_update();
#endif
#endif
#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK)
    CTX_EXTENT(CTX_NETWORK, network_update);
#endif

    CTX_EXTENT(CTX_INTERP, patch_interpolations_before);

    CTX_EXTENT(CTX_GAME_LOOP, game_loop_one_iteration);
#if defined(__SWITCH__)
    sm64nx_trace_first_frame_stage(2, "first frame: game update complete");
#endif

#if defined(SM64NX_PC_MAIN_ENABLE_LUA)
    CTX_EXTENT(CTX_SMLUA, smlua_update);
#endif

    // If we aren't threaded
    if (gAudioThread.state == INVALID) {
        CTX_EXTENT(CTX_AUDIO, buffer_audio);
    }
#if defined(__SWITCH__)
    sm64nx_trace_first_frame_stage(3, "first frame: audio complete");
#endif

    CTX_EXTENT(CTX_RENDER, produce_interpolation_frames_and_delay);
#if defined(__SWITCH__)
    if (sSm64NxFirstFrameTraceStage >= 0) {
        sm64nx_append_log_line("first frame: produce complete");
        sSm64NxFirstFrameTraceStage = -1;
    }
#endif
}

// used for rendering 2D scenes fullscreen like the loading or crash screens
void produce_one_dummy_frame(void (*callback)(), u8 clearColorR, u8 clearColorG, u8 clearColorB) {
    // measure frame start time
    f64 frameStart = clock_elapsed_f64();
    f64 targetFrameTime = 1.0 / 60.0; // update at 60fps

    // start frame
    gfx_start_frame();
    config_gfx_pool();
    init_render_image();
    create_dl_ortho_matrix();
    djui_gfx_displaylist_begin();

    // fix scaling issues
    gSPViewport(gDisplayListHead++, VIRTUAL_TO_PHYSICAL(&gViewportFullscreen));
    gDPSetScissor(gDisplayListHead++, G_SC_NON_INTERLACE, 0, BORDER_HEIGHT, SCREEN_WIDTH, SCREEN_HEIGHT - BORDER_HEIGHT);

    // clear screen
    create_dl_translation_matrix(MENU_MTX_PUSH, GFX_DIMENSIONS_FROM_LEFT_EDGE(0), 240.f, 0.f);
    create_dl_scale_matrix(MENU_MTX_NOPUSH, (GFX_DIMENSIONS_ASPECT_RATIO * SCREEN_HEIGHT) / 130.f, 3.f, 1.f);
    gDPSetEnvColor(gDisplayListHead++, clearColorR, clearColorG, clearColorB, 0xFF);
    gSPDisplayList(gDisplayListHead++, dl_draw_text_bg_box);
    gSPPopMatrix(gDisplayListHead++, G_MTX_MODELVIEW);

    // call the callback
    callback();

    // render frame
    djui_gfx_displaylist_end();
    end_master_display_list();
    alloc_display_list(0);
    gfx_run((Gfx*) gGfxSPTask->task.t.data_ptr); // send_display_list
    display_and_vsync();

    // delay to go easy on the cpu
    f64 frameEnd = clock_elapsed_f64();
    f64 elapsed = frameEnd - frameStart;
    f64 remaining = targetFrameTime - elapsed;
    if (remaining > 0) {
        gWindowApi->delay((u32)(remaining * 1000.0));
    }

    gfx_end_frame();
}

void audio_shutdown(void) {
    if (gAudioApi) {
        if (gAudioApi->shutdown) gAudioApi->shutdown();
        gAudioApi = NULL;
    }
}

void game_deinit(void) {
    if (gGameInited) { configfile_save(configfile_name()); }
    controller_shutdown();
    audio_shutdown();
#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK)
    network_shutdown(true, true, false, false);
#endif
#if defined(SM64NX_PC_MAIN_ENABLE_LUA)
    smlua_text_utils_shutdown();
    smlua_shutdown();
#endif
 #if !defined(__SWITCH__) || defined(SM64NX_ENABLE_MODS)
    mods_shutdown();
 #endif
 #if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
    djui_shutdown();
 #endif
    gfx_shutdown();
    gGameInited = false;
}

void game_exit(void) {
    LOG_INFO("exiting cleanly");
    game_deinit();
    exit(0);
}

void* main_game_init(UNUSED void* dummy) {
#if defined(__SWITCH__)
    sm64nx_append_log_line("game init: begin");
#endif
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
    // load language
    if (!djui_language_init(configLanguage)) { snprintf(configLanguage, MAX_CONFIG_STRING, "%s", ""); }
#endif

    LOADING_SCREEN_MUTEX(loading_screen_set_segment_text("Loading"));
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DYNOS)
    dynos_gfx_init();
    enable_queued_dynos_packs();
#if defined(__SWITCH__)
    char dynos_status[96];
    snprintf(dynos_status, sizeof(dynos_status), "dynos: discovered %d packs", dynos_pack_get_count());
    sm64nx_append_log_line(dynos_status);
#endif
#endif
#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK)
    sync_objects_init_system();
#endif

#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK) && !defined(__SWITCH__)
    if (gCLIOpts.network != NT_SERVER && !gCLIOpts.skipUpdateCheck) {
        check_for_updates();
    }
#endif

    LOADING_SCREEN_MUTEX(loading_screen_set_segment_text("Loading ROM Assets"));
    rom_assets_load();
#if defined(__SWITCH__)
    sm64nx_append_log_line("game init: ROM assets loaded");
#if !defined(SM64NX_ENABLE_NETWORK)
    sm64nx_offline_network_init();
    sm64nx_append_log_line("lua: offline player ready");
#else
    sm64nx_append_log_line("network: direct socket backend enabled");
#endif
#endif
#if defined(__SWITCH__) && defined(SM64NX_ENABLE_DJUI_HUD) && !defined(SM64NX_ENABLE_DJUI)
    djui_unicode_init();
    sm64nx_append_log_line("lua: HUD Unicode ready");
#endif
#if defined(SM64NX_PC_MAIN_ENABLE_LUA)
    smlua_text_utils_init();
#endif

#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_MODS)
    mods_init();
    enable_queued_mods();
#endif
#if defined(__SWITCH__) && defined(SM64NX_PC_MAIN_ENABLE_LUA)
    char lua_status[128];
    snprintf(lua_status, sizeof(lua_status), "lua: discovered %u mods", (unsigned int) gLocalMods.entryCount);
    sm64nx_append_log_line(lua_status);
    snprintf(lua_status, sizeof(lua_status), "lua: deferring %u selected mods until game start", (unsigned int) mods_get_enabled_count());
    sm64nx_append_log_line(lua_status);
    smlua_init();
    sm64nx_append_log_line(gLuaState != NULL ? "lua: runtime initialized" : "lua: runtime initialization failed");
#endif
    LOADING_SCREEN_MUTEX(
        gCurrLoadingSegment.percentage = 0;
        loading_screen_set_segment_text("Starting Game");
    );

    audio_init();
    sound_init();
#if defined(__SWITCH__)
    sm64nx_append_log_line("game init: audio ready");
#endif
#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK)
    network_player_init();
#if !defined(__SWITCH__)
    mumble_init();
#endif
#endif

    gGameInited = true;
#if defined(__SWITCH__)
    sm64nx_append_log_line("game init: complete");
#endif
    return NULL;
}

#if defined(__SWITCH__)
int sm64nx_game_main(int argc, char *argv[]) {
#else
int main(int argc, char *argv[]) {
#endif
#if defined(__SWITCH__)
    sm64nx_append_log_line("game: start");
#endif
    // handle terminal arguments
    if (!parse_cli_opts(argc, argv)) { return 0; }

#ifdef _WIN32
    // handle Windows console
    if (gCLIOpts.console || gCLIOpts.headless) {
        SetConsoleOutputCP(CP_UTF8);
    } else {
        FreeConsole();
        freopen("NUL", "w", stdout);
    }
#endif

#ifdef _WIN32
    if (gCLIOpts.savePath[0]) {
        char portable_path[SYS_MAX_PATH] = {};
        sys_windows_short_path_from_mbs(portable_path, SYS_MAX_PATH, gCLIOpts.savePath);
        fs_init(portable_path);
    } else {
        fs_init(sys_user_path());
    }
#else
    fs_init(gCLIOpts.savePath[0] ? gCLIOpts.savePath : sys_user_path());
#endif

#if defined(__SWITCH__)
    sm64nx_append_log_line("game: filesystem ready");
#endif

    configfile_load();

    legacy_folder_handler();

    select_graphics_backend();

    // create the window almost straight away
    if (!gGfxInited) {
        gfx_init(gWindowApi, gRenderApi, TITLE);
#if !defined(__SWITCH__)
        gWindowApi->set_keyboard_callbacks(keyboard_on_key_down, keyboard_on_key_up, keyboard_on_all_keys_up,
            keyboard_on_text_input, keyboard_on_text_editing);
        gWindowApi->set_scroll_callback(mouse_on_scroll);
#endif
    }

#if defined(__SWITCH__)
    sm64nx_append_log_line("game: graphics ready");
#endif

    // render the rom setup screen
    if (!main_rom_handler()) {
#if defined(__SWITCH__)
        printf("ERROR: no valid US ROM at %s\n", fs_get_write_path("baserom.us.z64"));
        return 1;
#else
        if (!gCLIOpts.hideLoadingScreen) {
            render_rom_setup_screen(); // holds the game load until a valid rom is provided
        } else {
            printf("ERROR: could not find valid vanilla us sm64 rom in game's user folder\n");
            return 0;
        }
#endif
    }

#if defined(__SWITCH__)
    sm64nx_append_log_line("game: ROM accepted");
#endif

    // start the thread for setting up the game
    bool threadSuccess = false;
#if !defined(__SWITCH__)
    if (!gCLIOpts.hideLoadingScreen && !gCLIOpts.headless) {
        if (init_thread_handle(&gLoadingThread, main_game_init, NULL, NULL, 0) == 0) {
            render_loading_screen(); // render the loading screen while the game is setup
            threadSuccess = true;
            destroy_mutex(&gLoadingThread);
        }
    }
#endif
    if (!threadSuccess) {
        main_game_init(NULL); // failsafe incase threading doesn't work
    }

    // initialize sm64 data and controllers
#if defined(__SWITCH__)
    sm64nx_append_log_line("game: loop initialization begin");
#endif
    thread5_game_loop(NULL);

#if defined(__SWITCH__)
    sm64nx_append_log_line("game: loop initialized");
#endif

    // Initialize the audio thread if possible.
    // init_thread_handle(&gAudioThread, audio_thread, NULL, NULL, 0);

#if defined(__SWITCH__)
    // No loading screen is created on Switch. Initialize the CPU-side display-list pool
    // without submitting the incomplete frame produced by rendering_init().
    config_gfx_pool();
    sm64nx_append_log_line("game: display-list pool ready");
#else
    loading_screen_reset();
#endif

    // Initialize the desktop DJUI layer only when that subsystem is enabled.
#if !defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI)
    djui_init();
    djui_unicode_init();
    djui_init_late();
    djui_console_message_dequeue();
#endif

#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK) && !defined(__SWITCH__)
    show_update_popup();

    if (can_update_game()) {
        djui_open_update_panel();
    }
#endif

    // initialize network
#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK)
    if (gCLIOpts.network == NT_CLIENT) {
        network_set_system(NS_SOCKET);
        snprintf(gGetHostName, MAX_CONFIG_STRING, "%s", gCLIOpts.joinIp);
        snprintf(configJoinIp, MAX_CONFIG_STRING, "%s", gCLIOpts.joinIp);
        configJoinPort = gCLIOpts.networkPort;
        network_init(NT_CLIENT, false);
    } else if (gCLIOpts.network == NT_SERVER || gCLIOpts.coopnet) {
        if (gCLIOpts.network == NT_SERVER) {
            configNetworkSystem = NS_SOCKET;
            configHostPort = gCLIOpts.networkPort;
        } else {
            configNetworkSystem = NS_COOPNET;
            snprintf(configPassword, MAX_CONFIG_STRING, "%s", gCLIOpts.coopnetPassword);
        }

        // horrible, hacky fix for mods that access marioObj straight away
        // best fix: host with the standard main menu method
        static struct Object sHackyObject = { 0 };
        gMarioStates[0].marioObj = &sHackyObject;

        extern void djui_panel_do_host(bool reconnecting, bool playSound);
        djui_panel_do_host(NULL, false);
    } else {
        network_init(NT_NONE, false);
    }
#endif

    // main loop
    while (true) {
        debug_context_reset();
        CTX_BEGIN(CTX_TOTAL);
        gWindowApi->main_loop(produce_one_frame);
#ifdef DISCORD_SDK
        discord_update();
#endif
#if defined(SM64NX_PC_MAIN_ENABLE_NETWORK) && !defined(__SWITCH__)
        mumble_update();
#endif
#ifdef DEBUG
        fflush(stdout);
        fflush(stderr);
#endif
        CTX_END(CTX_TOTAL);

#if defined(DEVELOPMENT) && (!defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI))
        djui_ctx_display_update();
#endif
#if defined(SM64NX_PC_MAIN_ENABLE_LUA) && (!defined(__SWITCH__) || defined(SM64NX_ENABLE_DJUI))
        djui_lua_profiler_update();
#endif
    }

    return 0;
}
