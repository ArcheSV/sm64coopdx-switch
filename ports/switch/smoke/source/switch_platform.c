#include "switch_platform.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static bool ensure_dir(const char* path) {
    if (mkdir(path, 0777) == 0) {
        return true;
    }

    return errno == EEXIST;
}

static bool append_line(const char* path, const char* line) {
    FILE* file = fopen(path, "a");
    if (file == NULL) {
        return false;
    }

    fprintf(file, "%s\n", line);
    fclose(file);
    return true;
}

static bool write_default_config_if_missing(void) {
    FILE* existing = fopen(SWITCH_SM64COOPDX_CONFIG_PATH, "r");
    if (existing != NULL) {
        fclose(existing);
        return true;
    }

    FILE* file = fopen(SWITCH_SM64COOPDX_CONFIG_PATH, "w");
    if (file == NULL) {
        return false;
    }

    fprintf(file, "# SM64CoopDX Switch smoke config\n");
    fprintf(file, "fullscreen=1\n");
    fprintf(file, "audio=1\n");
    fclose(file);
    return true;
}

void switch_platform_init(SwitchPlatformState* state) {
    memset(state, 0, sizeof(*state));

    state->root_ready = ensure_dir("sdmc:/switch") && ensure_dir(SWITCH_SM64COOPDX_ROOT_PATH);
    state->log_dir_ready = state->root_ready && ensure_dir(SWITCH_SM64COOPDX_LOG_DIR);
    state->config_dir_ready = state->root_ready && ensure_dir(SWITCH_SM64COOPDX_CONFIG_DIR);
    state->save_dir_ready = state->root_ready && ensure_dir(SWITCH_SM64COOPDX_SAVE_DIR);

    state->log_write_ok = state->log_dir_ready && append_line(SWITCH_SM64COOPDX_LOG_PATH, "smoke app start");
    state->config_write_ok = state->config_dir_ready && write_default_config_if_missing();
}

void switch_platform_log_line(const char* line) {
    append_line(SWITCH_SM64COOPDX_LOG_PATH, line);
}

void switch_platform_print_status(const SwitchPlatformState* state) {
    printf("Filesystem root: %s\n", SWITCH_SM64COOPDX_ROOT_PATH);
    printf("  root:   %s\n", state->root_ready ? "ok" : "fail");
    printf("  logs:   %s\n", state->log_dir_ready ? "ok" : "fail");
    printf("  config: %s\n", state->config_dir_ready ? "ok" : "fail");
    printf("  saves:  %s\n", state->save_dir_ready ? "ok" : "fail");
    printf("  log write:    %s\n", state->log_write_ok ? "ok" : "fail");
    printf("  config write: %s\n", state->config_write_ok ? "ok" : "fail");
    printf("\nLog: %s\n", SWITCH_SM64COOPDX_LOG_PATH);
    printf("Config: %s\n\n", SWITCH_SM64COOPDX_CONFIG_PATH);
}
