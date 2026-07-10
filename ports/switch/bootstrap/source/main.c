#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <switch.h>

#include "pc/audio/audio_api.h"
#include "pc/fs/fs.h"
#include "pc/gfx/gfx_rendering_api.h"
#include "pc/gfx/gfx_window_manager_api.h"
#include "game_init_link_probe.h"
#include "pc_main_link_probe.h"
#include "rom_assets_link_probe.h"
#include "sm64nx_audio.h"
#include "sm64nx_controller.h"
#include "sm64nx_deko_probe.h"
#include "sm64nx_gfx.h"
#include "sm64nx_platform.h"

#define BOOTSTRAP_STATUS_REPORT_PATH SM64NX_ROOT_PATH "/bootstrap-status.txt"
#define BOOTSTRAP_STATUS_REPORT_LOG_PATH SM64NX_LOG_DIR "/bootstrap-status.txt"
#define BOOTSTRAP_STATUS_REPORT_PATH_SIZE 256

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
    printf("  multi present:  %s (%d)\n", status->multi_present_ok ? "ok" : "fail", status->present_count);
    printf("  visible frames: %s (%d)\n", status->visible_sequence_ok ? "ok" : "fail", status->visible_frame_count);
    printf("  shutdown:       %s\n\n", status->shutdown_ok ? "ok" : "fail");
}

static bool fs_probe_all_ok(const BootstrapFsProbe* status) {
    return status->init_ok && status->write_ok && status->open_ok && status->read_ok && status->content_ok;
}

static bool startup_probe_all_ok(const Sm64NxPcStartupProbeStatus* status) {
    return status->link_ok && status->cli_parse_ok && status->fs_init_ok && status->config_load_ok &&
           status->legacy_folder_ok && status->backend_select_ok && status->window_api_ok && status->render_api_ok &&
           status->audio_api_ok && status->audio_init_ok && status->gfx_init_ok && status->rom_handler_ran_ok &&
           status->rom_handler_no_rom_ok && status->rom_setup_text_ok && status->main_loop_once_ok &&
           status->gfx_frame_ok && status->gfx_dimensions_ok;
}

static bool deko_probe_all_ok(const Sm64NxDekoProbeStatus* status) {
    return status->device_ok && status->framebuffer_mem_ok && status->swapchain_ok && status->command_mem_ok &&
           status->command_buffer_ok && status->command_lists_ok && status->queue_ok && status->acquire_ok &&
           status->clear_present_ok && status->multi_present_ok && status->visible_sequence_ok && status->shutdown_ok;
}

static bool renderer_lifecycle_probe_all_ok(const Sm64NxGfxRendererLifecycleProbeStatus* status) {
    return status->init_ok && status->start_frame_ok && status->finish_render_ok && status->solid_triangle_ok &&
           status->dynamic_vbo_ok && status->state_surface_ok && status->rgba_texture_ok &&
           status->djui_no_rom_frame_ok && status->shutdown_ok && !status->queue_error && status->presented_frames == 1 &&
           status->draw_triangle_calls == 1 && status->drawn_triangles == 1 &&
           status->textured_triangles == 1 && status->djui_frame_triangles == 8;
}

static bool pc_frame_probe_all_ok(const Sm64NxGfxPcFrameProbeStatus* status) {
    const bool base_ok = status->init_ok && status->run_ok && status->finish_ok && status->shutdown_ok &&
                         !status->queue_error && status->presented_frames == 1 &&
                         status->draw_triangle_calls >= 1 && status->drawn_triangles >= 8;
    const bool color_only_ok = status->textured_triangles == 0 && status->texture_uploads == 0 &&
                               status->sampler_updates == 0 && !status->texture_backend_skipped;
    const bool override_execute_ok = status->textured_triangles == 0 && status->texture_uploads >= 1 &&
                                     status->texture_backend_skipped && status->skipped_textured_triangles == 0;
    const bool texture_parse_ok = status->drawn_triangles >= 10 && status->textured_triangles >= 2 &&
                                  status->texture_uploads >= 1 && status->sampler_updates >= 1 &&
                                  status->texture_backend_skipped && status->skipped_textured_triangles >= 2;
    const bool texture_draw_ok = status->drawn_triangles >= 10 && status->textured_triangles >= 2 &&
                                 status->texture_uploads >= 1 && status->sampler_updates >= 1 &&
                                 !status->texture_backend_skipped && status->skipped_textured_triangles == 0;
    return base_ok && (color_only_ok || override_execute_ok || texture_parse_ok || texture_draw_ok);
}

static bool game_init_probe_all_ok(const Sm64NxGameInitProbeStatus* status) {
    return status->link_ok && status->controller_globals_ok && status->adjust_analog_ok;
}

static const char* rom_assets_probe_summary(const Sm64NxRomAssetsProbeStatus* status) {
    if (!status->rom_file_present) {
        return "missing";
    }

    return status->load_ok ? "ok" : "fail";
}

static bool audio_probe_all_ok(const Sm64NxAudioProbeStatus* status) {
    return status->init_ok && status->play_ok;
}

static bool write_bootstrap_status_report_file(const char* report_path,
                                               const BootstrapFsProbe* fs_status,
                                               const Sm64NxPcStartupProbeStatus* startup_status,
                                               const Sm64NxGameInitProbeStatus* game_init_status,
                                               const Sm64NxRomAssetsProbeStatus* rom_assets_status,
                                               const Sm64NxDekoProbeStatus* deko_status,
                                               const Sm64NxGfxRendererLifecycleProbeStatus* renderer_status,
                                               const Sm64NxGfxPcFrameProbeStatus* pc_frame_status,
                                               const Sm64NxAudioProbeStatus* audio_status,
                                               const Sm64NxControllerSnapshot* controller_status,
                                               uint32_t raw_key) {
    FILE* out = fopen(report_path, "w");
    if (out == NULL) {
        return false;
    }

    fprintf(out, "SM64CoopDX Switch bootstrap status\n");
    fprintf(out, "report path: %s\n", report_path);
    fprintf(out, "fs: %s\n", fs_probe_all_ok(fs_status) ? "ok" : "fail");
    fprintf(out, "startup: %s\n", startup_probe_all_ok(startup_status) ? "ok" : "fail");
    fprintf(out, "game init link: %s\n", game_init_probe_all_ok(game_init_status) ? "ok" : "fail");
    fprintf(out, "rom assets: %s\n", rom_assets_probe_summary(rom_assets_status));
    fprintf(out, "rom assets path: %s\n", rom_assets_status->rom_path);
    fprintf(out, "rom assets file present: %s\n", rom_assets_status->rom_file_present ? "yes" : "no");
    fprintf(out, "rom assets queue: %s\n", rom_assets_status->queue_ok ? "ok" : "not run");
    fprintf(out, "rom assets load: %s\n", rom_assets_status->load_ok ? "ok" : "not ok");
    fprintf(out, "rom assets loaded nonzero: %s\n", rom_assets_status->loaded_nonzero ? "yes" : "no");
    fprintf(out, "rom assets expected sample: %s\n", rom_assets_status->expected_sample_ok ? "ok" : "fail");
    fprintf(out, "rom assets sample sum: %u\n", rom_assets_status->sample_sum);
    fprintf(out, "deko3d: %s\n", deko_probe_all_ok(deko_status) ? "ok" : "fail");
    fprintf(out, "renderer lifecycle: %s\n", renderer_lifecycle_probe_all_ok(renderer_status) ? "ok" : "fail");
    fprintf(out, "gfx_pc displaylist frame: %s\n", pc_frame_probe_all_ok(pc_frame_status) ? "ok" : "fail");
    fprintf(out, "audio: %s\n", audio_probe_all_ok(audio_status) ? "ok" : "fail");
    fprintf(out, "input connected: %s\n", controller_status->connected ? "yes" : "no");
    fprintf(out, "raw key: 0x%08x\n", raw_key);
    fprintf(out, "game controller globals: %s\n", game_init_status->controller_globals_ok ? "ok" : "fail");
    fprintf(out, "game adjust analog: %s\n", game_init_status->adjust_analog_ok ? "ok" : "fail");
    fprintf(out, "game adjusted stick: %.2f, %.2f mag %.2f\n",
            game_init_status->stick_x,
            game_init_status->stick_y,
            game_init_status->stick_mag);
    fprintf(out, "deko acquired slot: %d\n", deko_status->acquired_slot);
    fprintf(out, "deko present count: %d\n", deko_status->present_count);
    fprintf(out, "deko visible frame count: %d\n", deko_status->visible_frame_count);
    fprintf(out, "deko visible sequence: %s\n", deko_status->visible_sequence_ok ? "ok" : "fail");
    fprintf(out, "renderer acquired slot: %d\n", renderer_status->acquired_slot);
    fprintf(out, "renderer presented frames: %d\n", renderer_status->presented_frames);
    fprintf(out, "renderer solid triangle: %s\n", renderer_status->solid_triangle_ok ? "ok" : "fail");
    fprintf(out, "renderer dynamic vbo: %s\n", renderer_status->dynamic_vbo_ok ? "ok" : "fail");
    fprintf(out, "renderer state surface: %s\n", renderer_status->state_surface_ok ? "ok" : "fail");
    fprintf(out, "renderer rgba texture: %s\n", renderer_status->rgba_texture_ok ? "ok" : "fail");
    fprintf(out, "renderer djui no-rom frame: %s\n", renderer_status->djui_no_rom_frame_ok ? "ok" : "fail");
    fprintf(out, "renderer draw triangle calls: %d\n", renderer_status->draw_triangle_calls);
    fprintf(out, "renderer drawn triangles: %d\n", renderer_status->drawn_triangles);
    fprintf(out, "renderer textured triangles: %d\n", renderer_status->textured_triangles);
    fprintf(out, "renderer djui frame triangles: %d\n", renderer_status->djui_frame_triangles);
    fprintf(out, "renderer texture uploads: %d\n", renderer_status->texture_uploads);
    fprintf(out, "renderer sampler updates: %d\n", renderer_status->sampler_updates);
    fprintf(out, "renderer queue error: %s\n", renderer_status->queue_error ? "yes" : "no");
    fprintf(out, "gfx_pc frame init: %s\n", pc_frame_status->init_ok ? "ok" : "fail");
    fprintf(out, "gfx_pc frame run: %s\n", pc_frame_status->run_ok ? "ok" : "fail");
    fprintf(out, "gfx_pc frame finish: %s\n", pc_frame_status->finish_ok ? "ok" : "fail");
    fprintf(out, "gfx_pc frame shutdown: %s\n", pc_frame_status->shutdown_ok ? "ok" : "fail");
    fprintf(out, "gfx_pc frame presented frames: %d\n", pc_frame_status->presented_frames);
    fprintf(out, "gfx_pc frame drawn triangles: %d\n", pc_frame_status->drawn_triangles);
    fprintf(out, "gfx_pc frame textured triangles: %d\n", pc_frame_status->textured_triangles);
    fprintf(out, "gfx_pc frame skipped textured triangles: %d\n", pc_frame_status->skipped_textured_triangles);
    fprintf(out, "gfx_pc frame texture uploads: %d\n", pc_frame_status->texture_uploads);
    fprintf(out, "gfx_pc frame sampler updates: %d\n", pc_frame_status->sampler_updates);
    fprintf(out, "gfx_pc frame texture backend skipped: %s\n", pc_frame_status->texture_backend_skipped ? "yes" : "no");
    fprintf(out, "gfx_pc frame queue error: %s\n", pc_frame_status->queue_error ? "yes" : "no");
    fclose(out);
    return true;
}

static bool write_bootstrap_status_report(const BootstrapFsProbe* fs_status,
                                          const Sm64NxPcStartupProbeStatus* startup_status,
                                          const Sm64NxGameInitProbeStatus* game_init_status,
                                          const Sm64NxRomAssetsProbeStatus* rom_assets_status,
                                          const Sm64NxDekoProbeStatus* deko_status,
                                          const Sm64NxGfxRendererLifecycleProbeStatus* renderer_status,
                                          const Sm64NxGfxPcFrameProbeStatus* pc_frame_status,
                                          const Sm64NxAudioProbeStatus* audio_status,
                                          const Sm64NxControllerSnapshot* controller_status,
                                          uint32_t raw_key,
                                          char* written_path,
                                          size_t written_path_size) {
    const char* report_paths[] = {
        BOOTSTRAP_STATUS_REPORT_PATH,
        BOOTSTRAP_STATUS_REPORT_LOG_PATH,
        fs_get_write_path("bootstrap-status.txt"),
    };

    for (size_t i = 0; i < sizeof(report_paths) / sizeof(report_paths[0]); i++) {
        const char* report_path = report_paths[i];
        if (report_path == NULL || report_path[0] == '\0') {
            continue;
        }

        if (write_bootstrap_status_report_file(report_path, fs_status, startup_status, game_init_status,
                                               rom_assets_status, deko_status, renderer_status, pc_frame_status, audio_status,
                                               controller_status, raw_key)) {
            snprintf(written_path, written_path_size, "%s", report_path);
            return true;
        }
    }

    snprintf(written_path, written_path_size, "%s", BOOTSTRAP_STATUS_REPORT_PATH);
    return false;
}

static void print_compact_summary(const BootstrapFsProbe* fs_status,
                                  const Sm64NxPcStartupProbeStatus* startup_status,
                                  const Sm64NxGameInitProbeStatus* game_init_status,
                                  const Sm64NxRomAssetsProbeStatus* rom_assets_status,
                                  const Sm64NxDekoProbeStatus* deko_status,
                                  const Sm64NxGfxRendererLifecycleProbeStatus* renderer_status,
                                  const Sm64NxGfxPcFrameProbeStatus* pc_frame_status,
                                  const Sm64NxAudioProbeStatus* audio_status,
                                  bool report_ok) {
    printf("Summary: fs:%s startup:%s game:%s rom:%s deko:%s gfxapi:%s pcgfx:%s audio:%s report:%s\n",
           fs_probe_all_ok(fs_status) ? "ok" : "fail",
           startup_probe_all_ok(startup_status) ? "ok" : "fail",
           game_init_probe_all_ok(game_init_status) ? "ok" : "fail",
           rom_assets_probe_summary(rom_assets_status),
           deko_probe_all_ok(deko_status) ? "ok" : "fail",
           renderer_lifecycle_probe_all_ok(renderer_status) ? "ok" : "fail",
           pc_frame_probe_all_ok(pc_frame_status) ? "ok" : "fail",
           audio_probe_all_ok(audio_status) ? "ok" : "fail",
           report_ok ? "ok" : "fail");
}

static void print_live_controller_state(const Sm64NxControllerSnapshot* controller_status, bool last_audio_replay_ok) {
    printf("\x1b[12;1HLive input:");
    printf("\x1b[13;1H  n64=0x%04x left=%4d,%4d right=%4d,%4d       ",
           controller_status->n64_buttons,
           controller_status->stick_x,
           controller_status->stick_y,
           controller_status->ext_stick_x,
           controller_status->ext_stick_y);
    printf("\x1b[14;1H  A plays tone: %s                         ",
           last_audio_replay_ok ? "last ok" : "not played/fail");
}

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    const Sm64NxDekoProbeStatus deko_status = sm64nx_deko_probe_clear();
    const Sm64NxGfxRendererLifecycleProbeStatus renderer_lifecycle_status = sm64nx_gfx_renderer_lifecycle_probe();
    const Sm64NxGfxPcFrameProbeStatus pc_frame_status = sm64nx_gfx_pc_displaylist_frame_probe();

    consoleInit(NULL);

    Sm64NxPlatformStatus platform;
    const bool platform_ok = sm64nx_platform_init(&platform);
    const Sm64NxPcStartupProbeStatus startup_status = sm64nx_pc_main_pre_rom_probe();
    const Sm64NxGameInitProbeStatus game_init_status = sm64nx_game_init_link_probe();
    sm64nx_controller_init();

    printf("SM64CoopDX Switch bootstrap\n");
    printf("pc_main pre-ROM startup probe without ROM/assets.\n");
    printf("platform init: %s\n", platform_ok ? "ok" : "fail");
    printf("Filesystem root: %s\n\n", sm64nx_user_path());

    const BootstrapFsProbe fs_probe = run_fs_probe(startup_status.fs_init_ok);
    const Sm64NxRomAssetsProbeStatus rom_assets_status = sm64nx_rom_assets_link_probe();

    sm64nx_controller_update();
    const Sm64NxControllerSnapshot controller_status = sm64nx_controller_snapshot();
    const uint32_t raw_key = controller_get_raw_key();
    const Sm64NxAudioProbeStatus audio_status = sm64nx_audio_probe_play_tone(440);
    char report_path[BOOTSTRAP_STATUS_REPORT_PATH_SIZE] = BOOTSTRAP_STATUS_REPORT_PATH;
    const bool report_ok = write_bootstrap_status_report(&fs_probe, &startup_status, &game_init_status,
                                                         &rom_assets_status, &deko_status,
                                                         &renderer_lifecycle_status, &pc_frame_status, &audio_status,
                                                         &controller_status, raw_key,
                                                         report_path, sizeof(report_path));

    const bool show_details = false;
    if (show_details) {
        print_fs_probe_status(&fs_probe);
        print_runtime_probe_status(&audio_status, &controller_status, &startup_status, raw_key);
        print_deko_probe_status(&deko_status);
    }

    consoleClear();
    printf("\x1b[1;1H");
    printf("SM64CoopDX Switch bootstrap\n");
    print_compact_summary(&fs_probe, &startup_status, &game_init_status, &rom_assets_status, &deko_status, &renderer_lifecycle_status,
                          &pc_frame_status, &audio_status, report_ok);
    printf("Deko visible: %d frames, last slot %d\n", deko_status.visible_frame_count, deko_status.acquired_slot);
    printf("Gfx API: init %s frame %s tri %s vbo %s state %s tex %s djui %s p%d\n",
           renderer_lifecycle_status.init_ok ? "ok" : "fail",
           renderer_lifecycle_status.start_frame_ok && renderer_lifecycle_status.finish_render_ok ? "ok" : "fail",
           renderer_lifecycle_status.solid_triangle_ok ? "ok" : "fail",
           renderer_lifecycle_status.dynamic_vbo_ok ? "ok" : "fail",
           renderer_lifecycle_status.state_surface_ok ? "ok" : "fail",
           renderer_lifecycle_status.rgba_texture_ok ? "ok" : "fail",
           renderer_lifecycle_status.djui_no_rom_frame_ok ? "ok" : "fail",
           renderer_lifecycle_status.presented_frames);
    printf("Gfx PC: init %s run %s frame %s shutdown %s tris %d tex %d skip %d\n",
           pc_frame_status.init_ok ? "ok" : "fail",
           pc_frame_status.run_ok ? "ok" : "fail",
           pc_frame_status.finish_ok ? "ok" : "fail",
           pc_frame_status.shutdown_ok ? "ok" : "fail",
           pc_frame_status.drawn_triangles,
           pc_frame_status.textured_triangles,
           pc_frame_status.skipped_textured_triangles);
    printf("Game init: link %s ctrl %s analog %s (%.0f, %.0f m%.0f)\n",
           game_init_status.link_ok ? "ok" : "fail",
           game_init_status.controller_globals_ok ? "ok" : "fail",
           game_init_status.adjust_analog_ok ? "ok" : "fail",
           game_init_status.stick_x,
           game_init_status.stick_y,
           game_init_status.stick_mag);
    printf("ROM asset: %s file %s load %s sum %u\n",
           rom_assets_status.rom_file_present ? "present" : "missing",
           rom_assets_status.rom_file_present ? "yes" : "no",
           rom_assets_status.load_ok ? "ok" : "not-run/fail",
           rom_assets_status.sample_sum);
    printf("Renderer: %s | Input: %s | Raw key: 0x%08x\n",
           gRenderApi->get_name(),
           controller_status.connected ? "connected" : "not connected",
           raw_key);
    printf("Report: %s\n", report_ok ? "ok" : "fail");
    printf("Path: %s\n", report_path);
    printf("Expected: all ok; rom ok only if baserom.us.z64 is on SD.\n");
    printf("Press A to replay the audio tone. Press + to exit.\n");
    consoleUpdate(NULL);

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
