#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SM64NX_ROOT_PATH "sdmc:/switch/sm64coopdx-switch"
#define SM64NX_LOG_DIR SM64NX_ROOT_PATH "/logs"
#define SM64NX_CONFIG_DIR SM64NX_ROOT_PATH "/config"
#define SM64NX_SAVE_DIR SM64NX_ROOT_PATH "/saves"
#define SM64NX_MODS_DIR SM64NX_ROOT_PATH "/mods"
#define SM64NX_DYNOS_DIR SM64NX_ROOT_PATH "/dynos"
#define SM64NX_DYNOS_PACKS_DIR SM64NX_DYNOS_DIR "/packs"
#define SM64NX_CACHE_DIR SM64NX_ROOT_PATH "/cache"
#define SM64NX_RUNTIME_LOG_PATH SM64NX_LOG_DIR "/sm64coopdx-switch.log"
#define SM64NX_DEFAULT_CONFIG_PATH SM64NX_CONFIG_DIR "/sm64config.txt"

typedef struct Sm64NxPlatformStatus {
    bool root_ready;
    bool log_dir_ready;
    bool config_dir_ready;
    bool save_dir_ready;
    bool mods_dir_ready;
    bool dynos_dir_ready;
    bool cache_dir_ready;
    bool log_write_ok;
    bool config_write_ok;
} Sm64NxPlatformStatus;

bool sm64nx_platform_init(Sm64NxPlatformStatus* status);
void sm64nx_platform_exit(void);

const char* sm64nx_user_path(void);
const char* sm64nx_resource_path(void);
const char* sm64nx_log_path(void);
const char* sm64nx_config_path(void);

bool sm64nx_ensure_dir(const char* path);
bool sm64nx_append_log_line(const char* line);
bool sm64nx_write_file_if_missing(const char* path, const char* contents);
uint64_t sm64nx_ticks_ms(void);
