#include "rom_assets_link_probe.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "pc/fs/fs.h"
#include "pc/cliopts.h"
#include "pc/rom_assets.h"
#include "pc/rom_checker.h"
#include "sm64nx_platform.h"
#include "types.h"

__attribute__((weak)) bool clock_is_date(u8 month, u8 day) {
    (void)month;
    (void)day;
    return false;
}

#define SM64NX_WEAK_VTX(name) __attribute__((weak)) Vtx name[1]

SM64NX_WEAK_VTX(hoot_seg5_vertex_05002E50);
SM64NX_WEAK_VTX(hoot_seg5_vertex_05002F78);
SM64NX_WEAK_VTX(hoot_seg5_vertex_050030A0);
SM64NX_WEAK_VTX(hoot_seg5_vertex_050031C8);
SM64NX_WEAK_VTX(hoot_seg5_vertex_050032F0);
SM64NX_WEAK_VTX(hoot_seg5_vertex_05003418);
SM64NX_WEAK_VTX(hoot_seg5_vertex_05003540);
SM64NX_WEAK_VTX(hoot_seg5_vertex_05003668);
SM64NX_WEAK_VTX(yellow_sphere_seg5_vertex_05000000);
SM64NX_WEAK_VTX(castle_courtyard_seg7_vertex_070021C0);
SM64NX_WEAK_VTX(castle_courtyard_seg7_vertex_070022A0);
SM64NX_WEAK_VTX(bbh_seg7_vertex_070076C0);
SM64NX_WEAK_VTX(bbh_seg7_vertex_070077B0);
SM64NX_WEAK_VTX(lll_seg7_vertex_07013830);
SM64NX_WEAK_VTX(ttc_seg7_vertex_0700B238);
SM64NX_WEAK_VTX(dirt_seg3_vertex_0302BDC8);

#include "pc/rom_assets.c"

static uint8_t sBooEyesProbe[16];

Sm64NxRomAssetsProbeStatus sm64nx_rom_assets_link_probe(void) {
    static const uint8_t kExpectedBooEyesPrefix[16] = {
        0xdf, 0x7e, 0x7e, 0x7e, 0x7e, 0x7e, 0x7e, 0x7e,
        0x7e, 0x7e, 0x7e, 0x7e, 0x7e, 0x7e, 0x7e, 0x7e,
    };

    Sm64NxRomAssetsProbeStatus status = { 0 };
    status.link_ok = true;

    const char* rom_path = fs_get_write_path("baserom.us.z64");
    snprintf(status.rom_path, sizeof(status.rom_path), "%s", rom_path);
    snprintf(gRomFilename, SYS_MAX_PATH, "%s", rom_path);
    status.rom_path_checked = true;
    status.rom_file_present = fs_sys_file_exists(gRomFilename);
    if (!status.rom_file_present) {
        return status;
    }

    memset(sBooEyesProbe, 0, sizeof(sBooEyesProbe));
    rom_assets_queue(sBooEyesProbe, ROM_ASSET_TEXTURE, 0x00166c60, 26968, 0x00009b40, sizeof(sBooEyesProbe));
    status.queue_ok = true;
    rom_assets_load();

    for (size_t i = 0; i < sizeof(sBooEyesProbe); i++) {
        status.sample_sum += sBooEyesProbe[i];
    }

    status.loaded_nonzero = status.sample_sum != 0;
    status.expected_sample_ok = memcmp(sBooEyesProbe, kExpectedBooEyesPrefix, sizeof(sBooEyesProbe)) == 0;
    status.load_ok = status.loaded_nonzero && status.expected_sample_ok;
    return status;
}
