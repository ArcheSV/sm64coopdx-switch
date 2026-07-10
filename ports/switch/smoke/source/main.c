#include <stdio.h>

#include <switch.h>

int main(int argc, char* argv[]) {
    consoleInit(NULL);

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);

    PadState pad;
    padInitializeDefault(&pad);

    printf("SM64CoopDX Switch smoke app\n");
    printf("libnx console initialized.\n\n");
    printf("Press + to exit.\n");

    while (appletMainLoop()) {
        padUpdate(&pad);

        const u64 down = padGetButtonsDown(&pad);
        if ((down & HidNpadButton_Plus) != 0) {
            break;
        }

        consoleUpdate(NULL);
    }

    consoleExit(NULL);
    return 0;
}
