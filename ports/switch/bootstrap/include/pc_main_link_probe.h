#pragma once

#include <stdbool.h>

typedef struct Sm64NxPcStartupProbeStatus {
    bool link_ok;
    bool cli_parse_ok;
    bool fs_init_ok;
    bool config_load_ok;
    bool legacy_folder_ok;
    bool backend_select_ok;
    bool window_api_ok;
    bool render_api_ok;
    bool audio_api_ok;
    bool audio_init_ok;
    bool gfx_init_ok;
    bool rom_handler_ran_ok;
    bool rom_handler_no_rom_ok;
    bool rom_setup_text_ok;
    bool main_loop_once_ok;
    bool gfx_frame_ok;
    bool gfx_dimensions_ok;
} Sm64NxPcStartupProbeStatus;

bool sm64nx_pc_main_link_probe(void);
Sm64NxPcStartupProbeStatus sm64nx_pc_main_pre_rom_probe(void);
