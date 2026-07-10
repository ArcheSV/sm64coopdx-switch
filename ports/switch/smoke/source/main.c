#include <stdio.h>

#include <switch.h>

#include "switch_platform.h"

int main(int argc, char* argv[]) {
    consoleInit(NULL);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    PadState pad;
    padInitializeDefault(&pad);

    SwitchPlatformState platform;
    switch_platform_init(&platform);

    printf("SM64CoopDX Switch smoke app\n");
    printf("libnx console initialized.\n");
    switch_platform_print_status(&platform);
    printf("Press + to exit.\n");

    while (appletMainLoop()) {
        padUpdate(&pad);

        const u64 down = padGetButtonsDown(&pad);
        if ((down & HidNpadButton_Plus) != 0) {
            break;
        }

        consoleUpdate(NULL);
    }

    switch_platform_log_line("smoke app exit");
    consoleExit(NULL);
    return 0;
}
