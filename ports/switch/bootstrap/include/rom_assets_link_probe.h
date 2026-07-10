#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Sm64NxRomAssetsProbeStatus {
    bool link_ok;
    bool rom_path_checked;
    bool rom_file_present;
    bool queue_ok;
    bool load_ok;
    bool loaded_nonzero;
    bool expected_sample_ok;
    uint32_t sample_sum;
    char rom_path[256];
} Sm64NxRomAssetsProbeStatus;

Sm64NxRomAssetsProbeStatus sm64nx_rom_assets_link_probe(void);
