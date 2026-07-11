#ifndef WINSOCK
#include "socket_linux.h"
#include <stdio.h>
#include "../network.h"
#include "pc/debuglog.h"
#if defined(__SWITCH__)
#include "sm64nx_network.h"
#include "sm64nx_platform.h"
#endif

#if defined(__SWITCH__)
static void sm64nx_log_socket_failure(const char* stage, int error) {
    char line[160];
    snprintf(line, sizeof(line), "network: %s failed (errno %d)", stage, error);
    sm64nx_append_log_line(line);
}
#endif

SOCKET socket_initialize(void) {
#if defined(__SWITCH__)
    if (!sm64nx_network_platform_init()) {
        LOG_ERROR("failed to initialize libnx socket service");
        return INVALID_SOCKET;
    }
#endif
    // initialize socket
#if defined(__SWITCH__)
    // Switch direct connections use the IPv4 transport used by libnx's UDP
    // samples. The desktop backend remains IPv6 dual-stack below.
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
#else
    SOCKET sock = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
#endif
    if (sock == INVALID_SOCKET) {
        LOG_ERROR("socket failed with error %d", SOCKET_LAST_ERROR);
#if defined(__SWITCH__)
        sm64nx_log_socket_failure("UDP socket creation", SOCKET_LAST_ERROR);
        sm64nx_network_platform_exit();
#endif
        return INVALID_SOCKET;
    }

    // set non-blocking mode
    int flags = fcntl(sock, F_GETFL, 0);
    int rc = (flags < 0) ? SOCKET_ERROR : fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    if (rc == SOCKET_ERROR) {
        int error = SOCKET_LAST_ERROR;
        LOG_ERROR("fcntl failed with error: %d", error);
        closesocket(sock);
#if defined(__SWITCH__)
        sm64nx_log_socket_failure("UDP nonblocking setup", error);
        sm64nx_network_platform_exit();
#endif
        return INVALID_SOCKET;
    }

#if defined(__SWITCH__)
    sm64nx_append_log_line("network: IPv4 UDP transport selected");
#else
    // Set socket to dual-stack
    int v6only = 0;
    if (setsockopt(sock, IPPROTO_IPV6, IPV6_V6ONLY, (void *)&v6only, sizeof(v6only)) < 0) {
        LOG_ERROR("setsockopt(IPV6_V6ONLY) failed.");
        closesocket(sock);
        return INVALID_SOCKET;
    };
#endif

    LOG_INFO("socket initialized.");
#if defined(__SWITCH__)
    sm64nx_append_log_line("network: UDP socket initialized");
#endif

    return sock;
}

void socket_shutdown(SOCKET socket) {
    if (socket != INVALID_SOCKET) {
        int rc = closesocket(socket);
        if (rc == (int)SOCKET_ERROR) {
            LOG_ERROR("closesocket failed with error %d\n", SOCKET_LAST_ERROR);
        }
    }
#if defined(__SWITCH__)
    sm64nx_network_platform_exit();
#endif
}

#endif
