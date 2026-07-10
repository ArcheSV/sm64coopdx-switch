#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <switch.h>

#include "pc/audio/audio_api.h"
#include "pc/fs/fs.h"
#include "pc/gfx/gfx_rendering_api.h"
#include "pc/gfx/gfx_window_manager_api.h"
#include "pc_main_link_probe.h"
#include "sm64nx_audio.h"
#include "sm64nx_controller.h"
#include "sm64nx_deko_probe.h"
#include "sm64nx_gfx.h"
#include "sm64nx_platform.h"

extern struct AudioAPI* gAudioApi;
extern struct GfxWindowManagerAPI* gWindowApi;
extern struct GfxRenderingAPI* gRenderApi;

void gfx_shutdown(void);
uint32_t controller_get_raw_key(void);

typedef struct BootstrapFsProbe {
    bool init_ok;
    bool write_ok;
    bool open_ok;
    bool read_ok;
    bool content_ok;
} BootstrapFsProbe;

static BootstrapFsProbe run_fs_probe(bool fs_initialized) {
    BootstrapFsProbe status = { 0 };
    const char* probe_text = "sm64coopdx switch bootstrap probe\n";

    status.init_ok = fs_initialized || fs_init(sm64nx_user_path());
    if (!status.init_ok) {
        return status;
    }

    const char* probe_path = fs_get_write_path("bootstrap-probe.txt");
    FILE* out = fopen(probe_path, "w");
    if (out != NULL) {
        status.write_ok = fputs(probe_text, out) >= 0;
        fclose(out);
    }

    fs_file_t* probe = fs_open("bootstrap-probe.txt");
    status.open_ok = probe != NULL;
    if (probe != NULL) {
        char buffer[96] = { 0 };
        const int64_t bytes = fs_read(probe, buffer, sizeof(buffer) - 1);
        fs_close(probe);

        status.read_ok = bytes > 0;
        status.content_ok = strcmp(buffer, probe_text) == 0;
    }

    return status;
}

static void print_fs_probe_status(const BootstrapFsProbe* status) {
    printf("SM64CoopDX fs layer:\n");
    printf("  fs_init:   %s\n", status->init_ok ? "ok" : "fail");
    printf("  write:     %s\n", status->write_ok ? "ok" : "fail");
    printf("  fs_open:   %s\n", status->open_ok ? "ok" : "fail");
    printf("  fs_read:   %s\n", status->read_ok ? "ok" : "fail");
    printf("  content:   %s\n\n", status->content_ok ? "ok" : "fail");
}

static void print_runtime_probe_status(const Sm64NxAudioProbeStatus* audio_status,
                                       const Sm64NxControllerSnapshot* controller_status,
                                       const Sm64NxPcStartupProbeStatus* startup_status,
                                       uint32_t raw_key) {
    uint32_t width = 0;
    uint32_t height = 0;
    gWindowApi->get_dimensions(&width, &height);

    printf("Switch linked startup probe:\n");
    printf("  pc_main object: %s\n", startup_status->link_ok ? "linked" : "unexpected state");
    printf("  cli parse:      %s\n", startup_status->cli_parse_ok ? "ok" : "fail");
    printf("  fs init:        %s\n", startup_status->fs_init_ok ? "ok" : "fail");
    printf("  config load:    %s\n", startup_status->config_load_ok ? "ok" : "fail");
    printf("  legacy folders: %s\n", startup_status->legacy_folder_ok ? "ok" : "fail");
    printf("  backend select: %s\n", startup_status->backend_select_ok ? "ok" : "fail");
    printf("  window api:     %s\n", startup_status->window_api_ok ? "Switch" : "unexpected");
    printf("  renderer api:   %s\n", startup_status->render_api_ok ? "Switch" : "unexpected");
    printf("  audio api:      %s\n", startup_status->audio_api_ok ? "Switch" : "unexpected");
    printf("  gfx init:       %s\n", startup_status->gfx_init_ok ? "ok" : "fail");
    printf("  rom handler:    %s\n", startup_status->rom_handler_ran_ok ? "ran" : "fail");
    printf("  rom status:     %s\n", startup_status->rom_handler_no_rom_ok ? "no ROM ok" : "unexpected ROM");
    printf("  rom setup text: %s\n", startup_status->rom_setup_text_ok ? "ok" : "fail");
    printf("  main loop:      %s\n", startup_status->main_loop_once_ok ? "one-shot ok" : "unexpected");
    printf("  gfx dimensions: %s\n", startup_status->gfx_dimensions_ok ? "ok" : "fail");
    printf("  gfx frame:      %s\n", startup_status->gfx_frame_ok ? "ok" : "fail");
    printf("  controller API: raw key 0x%08x\n", raw_key);
    printf("  wm dimensions:  %ux%u\n", width, height);
    printf("  renderer:       %s\n", gRenderApi->get_name());
    printf("  input:          %s\n", controller_status->connected ? "connected" : "not connected");
    printf("  n64 buttons:    0x%04x\n", controller_status->n64_buttons);
    printf("  left stick:     %d, %d\n", controller_status->stick_x, controller_status->stick_y);
    printf("  right stick:    %d, %d\n", controller_status->ext_stick_x, controller_status->ext_stick_y);
    printf("  audio init:     %s (0x%08x)\n", audio_status->init_ok ? "ok" : "fail", audio_status->init_result);
    printf("  audio play:     %s (0x%08x)\n", audio_status->play_ok ? "ok" : "fail", audio_status->play_result);
    printf("  audio format:   %u Hz, %u ch, pcm 0x%x\n\n",
           audio_status->sample_rate,
           audio_status->channel_count,
           audio_status->pcm_format);
}

static void print_deko_probe_status(const Sm64NxDekoProbeStatus* status) {
    printf("Switch deko3d probe:\n");
    printf("  deko device:    %s\n", status->device_ok ? "ok" : "fail");
    printf("  framebuffer:    %s\n", status->framebuffer_mem_ok ? "ok" : "fail");
    printf("  swapchain:      %s\n", status->swapchain_ok ? "ok" : "fail");
    printf("  command memory: %s\n", status->command_mem_ok ? "ok" : "fail");
    printf("  command buffer: %s\n", status->command_buffer_ok ? "ok" : "fail");
    printf("  command lists:  %s\n", status->command_lists_ok ? "ok" : "fail");
    printf("  queue:          %s\n", status->queue_ok ? "ok" : "fail");
    printf("  acquire image:  %s (%d)\n", status->acquire_ok ? "ok" : "fail", status->acquired_slot);
    printf("  clear present:  %s\n", status->clear_present_ok ? "ok" : "fail");
    printf("  shutdown:       %s\n\n", status->shutdown_ok ? "ok" : "fail");
}

static void print_live_controller_state(const Sm64NxControllerSnapshot* controller_status, bool last_audio_replay_ok) {
    printf("\x1b[30;1HLive input:");
    printf("\x1b[31;1H  n64=0x%04x left=%4d,%4d right=%4d,%4d       ",
           controller_status->n64_buttons,
           controller_status->stick_x,
           controller_status->stick_y,
           controller_status->ext_stick_x,
           controller_status->ext_stick_y);
    printf("\x1b[32;1H  A plays tone: %s                         ",
           last_audio_replay_ok ? "last ok" : "not played/fail");
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    const Sm64NxDekoProbeStatus deko_status = sm64nx_deko_probe_clear();

    consoleInit(NULL);

    Sm64NxPlatformStatus platform;
    const bool platform_ok = sm64nx_platform_init(&platform);
    const Sm64NxPcStartupProbeStatus startup_status = sm64nx_pc_main_pre_rom_probe();
    sm64nx_controller_init();

    printf("SM64CoopDX Switch bootstrap\n");
    printf("pc_main pre-ROM startup probe without ROM/assets.\n");
    printf("platform init: %s\n", platform_ok ? "ok" : "fail");
    printf("Filesystem root: %s\n\n", sm64nx_user_path());

    const BootstrapFsProbe fs_probe = run_fs_probe(startup_status.fs_init_ok);
    print_fs_probe_status(&fs_probe);

    sm64nx_controller_update();
    const Sm64NxControllerSnapshot controller_status = sm64nx_controller_snapshot();
    const uint32_t raw_key = controller_get_raw_key();
    const Sm64NxAudioProbeStatus audio_status = sm64nx_audio_probe_play_tone(440);
    print_runtime_probe_status(&audio_status, &controller_status, &startup_status, raw_key);
    print_deko_probe_status(&deko_status);

    printf("Expected: pre-ROM startup ok, fs all ok, audio ok.\n");
    printf("Press A to replay the audio tone. Press + to exit.\n");

    bool last_audio_replay_ok = audio_status.play_ok;
    while (appletMainLoop()) {
        sm64nx_controller_update();
        const Sm64NxControllerSnapshot live_controller_status = sm64nx_controller_snapshot();

        if (sm64nx_controller_should_exit()) {
            break;
        }

        if (sm64nx_controller_primary_pressed()) {
            last_audio_replay_ok = sm64nx_audio_play_test_tone(660);
        }

        print_live_controller_state(&live_controller_status, last_audio_replay_ok);
        consoleUpdate(NULL);
    }

    sm64nx_controller_shutdown();
    if (gAudioApi != NULL && gAudioApi->shutdown != NULL) {
        gAudioApi->shutdown();
    }
    gfx_shutdown();
    sm64nx_platform_exit();
    consoleExit(NULL);
    return 0;
}
