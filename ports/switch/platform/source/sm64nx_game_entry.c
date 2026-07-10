#include "pc/pc_main.h"
#include "sm64nx_platform.h"

int main(int argc, char* argv[]) {
    Sm64NxPlatformStatus platform_status;
    if (!sm64nx_platform_init(&platform_status)) {
        return 1;
    }

    const int result = sm64nx_game_main(argc, argv);
    sm64nx_platform_exit();
    return result;
}
