#include "pc/platform.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "sm64nx_platform.h"

char* sys_strdup(const char* src) {
    const size_t len = strlen(src) + 1;
    char* dst = malloc(len);
    if (dst != NULL) {
        memcpy(dst, src, len);
    }
    return dst;
}

char* sys_strlwr(char* src) {
    for (unsigned char* p = (unsigned char*)src; *p != '\0'; p++) {
        *p = (unsigned char)tolower(*p);
    }
    return src;
}

int sys_strcasecmp(const char* s1, const char* s2) {
    const unsigned char* p1 = (const unsigned char*)s1;
    const unsigned char* p2 = (const unsigned char*)s2;

    while (*p1 != '\0' && *p2 != '\0') {
        const int diff = tolower(*p1) - tolower(*p2);
        if (diff != 0) {
            return diff;
        }
        p1++;
        p2++;
    }

    return tolower(*p1) - tolower(*p2);
}

const char* sys_user_path(void) {
    return sm64nx_user_path();
}

const char* sys_resource_path(void) {
    return sm64nx_resource_path();
}

const char* sys_exe_path_dir(void) {
    return SM64NX_ROOT_PATH;
}

const char* sys_exe_path_file(void) {
    return SM64NX_ROOT_PATH "/sm64coopdx-switch.nro";
}

const char* sys_file_extension(const char* fpath) {
    const char* fname = sys_file_name(fpath);
    const char* dot = strrchr(fname, '.');
    if (dot == NULL || dot[1] == '\0' || dot == fname) {
        return NULL;
    }
    return dot + 1;
}

const char* sys_file_name(const char* fpath) {
    const char* sep1 = strrchr(fpath, '/');
    const char* sep2 = strrchr(fpath, '\\');
    const char* sep = sep1 > sep2 ? sep1 : sep2;
    return sep != NULL ? sep + 1 : fpath;
}

void sys_swap_backslashes(char* buffer) {
    for (char* p = buffer; *p != '\0'; p++) {
        if (*p == '\\') {
            *p = '/';
        }
    }
}

void sys_fatal(const char* fmt, ...) {
    char msg[1024];

    va_list args;
    va_start(args, fmt);
    vsnprintf(msg, sizeof(msg), fmt, args);
    va_end(args);

    fprintf(stderr, "FATAL: %s\n", msg);
    sm64nx_append_log_line(msg);
    exit(1);
}
