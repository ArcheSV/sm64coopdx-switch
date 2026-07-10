#include <stdio.h>
#include <string.h>

#include <switch.h>

#include "pc/fs/fs.h"
#include "sm64nx_audio.h"
#include "sm64nx_controller.h"
#include "sm64nx_gfx.h"
#include "sm64nx_platform.h"

typedef struct FsProbeStatus {
    bool init_ok;
    bool write_ok;
    bool open_ok;
    bool read_ok;
    bool content_ok;
} FsProbeStatus;

static void print_status(const Sm64NxPlatformStatus* status) {
    printf("Filesystem root: %s\n", sm64nx_user_path());
    printf("  root:   %s\n", status->root_ready ? "ok" : "fail");
    printf("  logs:   %s\n", status->log_dir_ready ? "ok" : "fail");
    printf("  config: %s\n", status->config_dir_ready ? "ok" : "fail");
    printf("  saves:  %s\n", status->save_dir_ready ? "ok" : "fail");
    printf("  mods:   %s\n", status->mods_dir_ready ? "ok" : "fail");
    printf("  dynos:  %s\n", status->dynos_dir_ready ? "ok" : "fail");
    printf("  cache:  %s\n", status->cache_dir_ready ? "ok" : "fail");
    printf("  log write:    %s\n", status->log_write_ok ? "ok" : "fail");
    printf("  config write: %s\n", status->config_write_ok ? "ok" : "fail");
    printf("\nLog: %s\n", sm64nx_log_path());
    printf("Config: %s\n\n", sm64nx_config_path());
}

static FsProbeStatus run_fs_probe(void) {
    FsProbeStatus status = { 0 };
    const char* probe_text = "sm64coopdx switch fs probe\n";

    status.init_ok = fs_init(sm64nx_user_path());
    if (!status.init_ok) {
        return status;
    }

    const char* probe_path = fs_get_write_path("fs-probe.txt");
    FILE* out = fopen(probe_path, "w");
    if (out != NULL) {
        status.write_ok = fputs(probe_text, out) >= 0;
        fclose(out);
    }

    fs_file_t* probe = fs_open("fs-probe.txt");
    status.open_ok = probe != NULL;
    if (probe != NULL) {
        char buffer[64] = { 0 };
        const int64_t bytes = fs_read(probe, buffer, sizeof(buffer) - 1);
        fs_close(probe);

        status.read_ok = bytes > 0;
        status.content_ok = strcmp(buffer, probe_text) == 0;
    }

    return status;
}

static void print_fs_probe_status(const FsProbeStatus* status) {
    printf("SM64CoopDX fs layer:\n");
    printf("  fs_init:   %s\n", status->init_ok ? "ok" : "fail");
    printf("  write:     %s\n", status->write_ok ? "ok" : "fail");
    printf("  fs_open:   %s\n", status->open_ok ? "ok" : "fail");
    printf("  fs_read:   %s\n", status->read_ok ? "ok" : "fail");
    printf("  content:   %s\n\n", status->content_ok ? "ok" : "fail");
}

static void print_runtime_probe_status(const Sm64NxAudioProbeStatus* audio_status,
                                       const Sm64NxControllerSnapshot* controller_status) {
    uint32_t width = 0;
    uint32_t height = 0;
    gfx_switch_wm_api.get_dimensions(&width, &height);

    printf("Switch video/input/audio layer:\n");
    printf("  wm dimensions: %ux%u\n", width, height);
    printf("  renderer:      %s\n", gfx_switch_renderer_api.get_name());
    printf("  input:         %s\n", controller_status->connected ? "connected" : "not connected");
    printf("  n64 buttons:   0x%04x\n", controller_status->n64_buttons);
    printf("  left stick:    %d, %d\n", controller_status->stick_x, controller_status->stick_y);
    printf("  right stick:   %d, %d\n", controller_status->ext_stick_x, controller_status->ext_stick_y);
    printf("  audio init:    %s (0x%08x)\n", audio_status->init_ok ? "ok" : "fail", audio_status->init_result);
    printf("  audio play:    %s (0x%08x)\n", audio_status->play_ok ? "ok" : "fail", audio_status->play_result);
    printf("  audio format:  %u Hz, %u ch, pcm 0x%x\n\n",
           audio_status->sample_rate,
           audio_status->channel_count,
           audio_status->pcm_format);
}

static void print_live_controller_state(const Sm64NxControllerSnapshot* controller_status, bool last_audio_replay_ok) {
    printf("\x1b[32;1HLive input:");
    printf("\x1b[33;1H  n64=0x%04x left=%4d,%4d right=%4d,%4d       ",
           controller_status->n64_buttons,
           controller_status->stick_x,
           controller_status->stick_y,
           controller_status->ext_stick_x,
           controller_status->ext_stick_y);
    printf("\x1b[34;1H  A plays tone: %s                         ",
           last_audio_replay_ok ? "last ok" : "not played/fail");
}

int main(int argc, char* argv[]) {
    consoleInit(NULL);

    Sm64NxPlatformStatus platform;
    const bool platform_ok = sm64nx_platform_init(&platform);
    gfx_switch_wm_api.init("SM64CoopDX Switch Smoke");
    gfx_switch_renderer_api.init();
    sm64nx_controller_init();

    printf("SM64CoopDX Switch smoke app\n");
    printf("libnx console initialized.\n");
    printf("platform init: %s\n", platform_ok ? "ok" : "fail");
    print_status(&platform);

    const FsProbeStatus fs_probe = run_fs_probe();
    print_fs_probe_status(&fs_probe);

    sm64nx_controller_update();
    const Sm64NxControllerSnapshot controller_status = sm64nx_controller_snapshot();
    const Sm64NxAudioProbeStatus audio_status = sm64nx_audio_probe_play_tone(440);
    print_runtime_probe_status(&audio_status, &controller_status);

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
    audio_switch.shutdown();
    gfx_switch_renderer_api.shutdown();
    gfx_switch_wm_api.shutdown();
    sm64nx_platform_exit();
    consoleExit(NULL);
    return 0;
}
