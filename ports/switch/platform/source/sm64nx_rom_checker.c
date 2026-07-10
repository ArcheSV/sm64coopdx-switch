#include "pc/platform.h"
#include "pc/rom_checker.h"

#include <stdio.h>
#include <string.h>

#include "pc/fs/fs.h"

bool gRomIsValid = false;
char gRomFilename[SYS_MAX_PATH] = "";

void legacy_folder_handler(void) {
}

bool main_rom_handler(void) {
    snprintf(gRomFilename, sizeof(gRomFilename), "%s", fs_get_write_path("baserom.us.z64"));
    gRomIsValid = fs_sys_file_exists(gRomFilename);
    return gRomIsValid;
}

void rom_on_drop_file(const char* path) {
    (void)path;
}
