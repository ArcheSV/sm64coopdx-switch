#include <stdio.h>

#include <switch.h>

#include "sm64nx_platform.h"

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
