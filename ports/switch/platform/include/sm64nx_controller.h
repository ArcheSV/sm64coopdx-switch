#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct Sm64NxControllerSnapshot {
    bool connected;
    uint64_t nx_buttons;
    uint64_t nx_buttons_down;
    uint16_t n64_buttons;
    int8_t stick_x;
    int8_t stick_y;
    int8_t ext_stick_x;
    int8_t ext_stick_y;
} Sm64NxControllerSnapshot;

void sm64nx_controller_init(void);
void sm64nx_controller_update(void);
void sm64nx_controller_shutdown(void);
Sm64NxControllerSnapshot sm64nx_controller_snapshot(void);
uint64_t sm64nx_controller_buttons_down(void);
bool sm64nx_controller_primary_pressed(void);
bool sm64nx_controller_should_exit(void);
