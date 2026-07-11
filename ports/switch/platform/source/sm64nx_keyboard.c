#include "sm64nx_keyboard.h"

#include <switch.h>

bool sm64nx_keyboard_show(char* output, size_t output_size, const char* initial_text) {
    if (output == NULL || output_size < 2) return false;

    SwkbdConfig keyboard;
    Result result = swkbdCreate(&keyboard, 0);
    if (R_FAILED(result)) return false;

    swkbdConfigMakePresetDefault(&keyboard);
    swkbdConfigSetStringLenMax(&keyboard, (u32)(output_size - 1));
    if (initial_text != NULL) swkbdConfigSetInitialText(&keyboard, initial_text);
    result = swkbdShow(&keyboard, output, output_size);
    swkbdClose(&keyboard);
    return R_SUCCEEDED(result);
}
