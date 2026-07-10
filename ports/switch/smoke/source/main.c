#include <stdio.h>
#include <string.h>

#include <switch.h>

#include "pc/fs/fs.h"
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

int main(int argc, char* argv[]) {
    consoleInit(NULL);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    PadState pad;
    padInitializeDefault(&pad);

    Sm64NxPlatformStatus platform;
    const bool platform_ok = sm64nx_platform_init(&platform);

    printf("SM64CoopDX Switch smoke app\n");
    printf("libnx console initialized.\n");
    printf("platform init: %s\n", platform_ok ? "ok" : "fail");
    print_status(&platform);

    const FsProbeStatus fs_probe = run_fs_probe();
    print_fs_probe_status(&fs_probe);

    printf("Press + to exit.\n");

    while (appletMainLoop()) {
        padUpdate(&pad);

        const u64 down = padGetButtonsDown(&pad);
        if ((down & HidNpadButton_Plus) != 0) {
            break;
        }

        consoleUpdate(NULL);
    }

    sm64nx_platform_exit();
    consoleExit(NULL);
    return 0;
}
