#include "sm64nx_network.h"

#include <stdio.h>
#include <switch.h>

#include "sm64nx_platform.h"

static bool sNetworkInitialized = false;

// Retained for malformed remote behavior diagnostics when the desktop crash
// handler is not part of the Switch target.
char gLastRemoteBhv[256] = "";

bool sm64nx_network_platform_init(void) {
    if (sNetworkInitialized) return true;

    Result result = socketInitializeDefault();
    if (R_FAILED(result)) {
        char line[96];
        snprintf(line, sizeof(line), "network: socketInitializeDefault failed: 0x%08x", result);
        sm64nx_append_log_line(line);
        return false;
    }

    sNetworkInitialized = true;
    sm64nx_append_log_line("network: libnx socket service ready");
    return true;
}

void sm64nx_network_platform_exit(void) {
    if (!sNetworkInitialized) return;
    socketExit();
    sNetworkInitialized = false;
}
