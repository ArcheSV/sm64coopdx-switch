#pragma once

#include <stdbool.h>

#define SWITCH_SM64COOPDX_ROOT_PATH "sdmc:/switch/sm64coopdx-switch"
#define SWITCH_SM64COOPDX_LOG_DIR SWITCH_SM64COOPDX_ROOT_PATH "/logs"
#define SWITCH_SM64COOPDX_CONFIG_DIR SWITCH_SM64COOPDX_ROOT_PATH "/config"
#define SWITCH_SM64COOPDX_SAVE_DIR SWITCH_SM64COOPDX_ROOT_PATH "/saves"
#define SWITCH_SM64COOPDX_LOG_PATH SWITCH_SM64COOPDX_LOG_DIR "/smoke.log"
#define SWITCH_SM64COOPDX_CONFIG_PATH SWITCH_SM64COOPDX_CONFIG_DIR "/smoke.ini"

typedef struct SwitchPlatformState {
    bool root_ready;
    bool log_dir_ready;
    bool config_dir_ready;
    bool save_dir_ready;
    bool log_write_ok;
    bool config_write_ok;
} SwitchPlatformState;

void switch_platform_init(SwitchPlatformState* state);
void switch_platform_log_line(const char* line);
void switch_platform_print_status(const SwitchPlatformState* state);
