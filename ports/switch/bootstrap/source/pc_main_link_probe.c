#include "pc_main_link_probe.h"

#include <string.h>

#define main sm64nx_disabled_pc_main
#include "pc/pc_main.c"
#undef main

static unsigned int sMainLoopProbeCount = 0;

static void sm64nx_main_loop_probe_iter(void) {
    sMainLoopProbeCount++;
}

bool sm64nx_pc_main_link_probe(void) {
    return !gGameInited && !gGfxInited;
}

Sm64NxPcStartupProbeStatus sm64nx_pc_main_pre_rom_probe(void) {
    Sm64NxPcStartupProbeStatus status = { 0 };
    char program_name[] = "sm64coopdx-switch";
    char* argv[] = { program_name, NULL };

    status.link_ok = sm64nx_pc_main_link_probe();
    status.cli_parse_ok = parse_cli_opts(1, argv);
    status.fs_init_ok = fs_init(sys_user_path());
    configfile_load();
    status.config_load_ok = fs_sys_file_exists(fs_get_write_path(configfile_name()));
    legacy_folder_handler();
    status.legacy_folder_ok = true;

    select_graphics_backend();
    status.window_api_ok = gWindowApi == &gfx_switch_wm_api;
    status.render_api_ok = gRenderApi == &gfx_switch_renderer_api;
    status.audio_api_ok = gAudioApi == &audio_switch;
    status.audio_init_ok = status.audio_api_ok;
    status.backend_select_ok = status.window_api_ok && status.render_api_ok && status.audio_init_ok;
    if (status.backend_select_ok) {
        gfx_init(gWindowApi, gRenderApi, "SM64CoopDX Switch Bootstrap");
        status.gfx_init_ok = gGfxInited;
    }
    const bool rom_ready = main_rom_handler();
    status.rom_handler_ran_ok = true;
    status.rom_handler_no_rom_ok = !rom_ready && !gRomIsValid;
    if (status.rom_handler_no_rom_ok) {
        const char* rom_setup_text = "No rom detected, drag & drop Super Mario 64 (U) [!].z64 on to this screen";
        loading_screen_set_segment_text(rom_setup_text);
        status.rom_setup_text_ok = strcmp(gCurrLoadingSegment.str, rom_setup_text) == 0;
    }
    if (status.gfx_init_ok) {
        sMainLoopProbeCount = 0;
        gWindowApi->main_loop(sm64nx_main_loop_probe_iter);
        status.main_loop_once_ok = sMainLoopProbeCount == 1;

        gfx_start_frame();
        u32 width = 0;
        u32 height = 0;
        gfx_get_dimensions(&width, &height);
        gfx_display_frame();
        status.gfx_dimensions_ok = width > 0 && height > 0;
        status.gfx_frame_ok = status.gfx_dimensions_ok;
    }

    return status;
}
