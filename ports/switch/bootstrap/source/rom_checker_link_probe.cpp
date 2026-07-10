#include <string.h>

extern "C" {
#include "pc/rom_checker.h"

void mod_cache_md5(const char* inPath, u8* outDataPath) {
    (void)inPath;
    memset(outDataPath, 0, 16);
}

bool path_ends_with(const char* path, const char* suffix) {
    if (path == NULL || suffix == NULL) {
        return false;
    }

    const size_t pathLength = strlen(path);
    const size_t suffixLength = strlen(suffix);
    if (suffixLength > pathLength) {
        return false;
    }

    return strcmp(path + pathLength - suffixLength, suffix) == 0;
}
}

#include "pc/rom_checker.cpp"
