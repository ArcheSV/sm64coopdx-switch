#include "sm64nx_platform.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include <switch.h>

static const char* kDefaultConfig =
    "# SM64CoopDX Switch configuration\n"
    "# Local mods remain disabled until selected in the Mods menu.\n";

bool sm64nx_ensure_dir(const char* path) {
    if (mkdir(path, 0777) == 0) {
        return true;
    }

    return errno == EEXIST;
}

bool sm64nx_append_log_line(const char* line) {
    FILE* file = fopen(SM64NX_RUNTIME_LOG_PATH, "a");
    if (file == NULL) {
        return false;
    }

    fprintf(file, "[%llu ms] %s\n", (unsigned long long)sm64nx_ticks_ms(), line);
    fclose(file);
    return true;
}

bool sm64nx_write_file_if_missing(const char* path, const char* contents) {
    FILE* existing = fopen(path, "r");
    if (existing != NULL) {
        fclose(existing);
        return true;
    }

    FILE* file = fopen(path, "w");
    if (file == NULL) {
        return false;
    }

    fputs(contents, file);
    fclose(file);
    return true;
}

bool sm64nx_platform_init(Sm64NxPlatformStatus* status) {
    memset(status, 0, sizeof(*status));

    status->root_ready = sm64nx_ensure_dir("sdmc:/switch") && sm64nx_ensure_dir(SM64NX_ROOT_PATH);
    status->log_dir_ready = status->root_ready && sm64nx_ensure_dir(SM64NX_LOG_DIR);
    status->config_dir_ready = status->root_ready && sm64nx_ensure_dir(SM64NX_CONFIG_DIR);
    status->save_dir_ready = status->root_ready && sm64nx_ensure_dir(SM64NX_SAVE_DIR);
    status->mods_dir_ready = status->root_ready && sm64nx_ensure_dir(SM64NX_MODS_DIR);
    status->dynos_dir_ready = status->root_ready && sm64nx_ensure_dir(SM64NX_DYNOS_DIR) &&
                              sm64nx_ensure_dir(SM64NX_DYNOS_PACKS_DIR);
    status->cache_dir_ready = status->root_ready && sm64nx_ensure_dir(SM64NX_CACHE_DIR);

    status->log_write_ok = status->log_dir_ready && sm64nx_append_log_line("platform init");
    status->config_write_ok = status->config_dir_ready &&
                              sm64nx_write_file_if_missing(SM64NX_DEFAULT_CONFIG_PATH, kDefaultConfig);

    return status->root_ready && status->log_dir_ready && status->config_dir_ready &&
           status->save_dir_ready && status->mods_dir_ready && status->dynos_dir_ready &&
           status->cache_dir_ready && status->log_write_ok && status->config_write_ok;
}

void sm64nx_platform_exit(void) {
    sm64nx_append_log_line("platform exit");
}

const char* sm64nx_user_path(void) {
    return SM64NX_ROOT_PATH;
}

const char* sm64nx_resource_path(void) {
    return SM64NX_ROOT_PATH;
}

const char* sm64nx_log_path(void) {
    return SM64NX_RUNTIME_LOG_PATH;
}

const char* sm64nx_config_path(void) {
    return SM64NX_DEFAULT_CONFIG_PATH;
}

uint64_t sm64nx_ticks_ms(void) {
    return armTicksToNs(armGetSystemTick()) / 1000000ULL;
}
