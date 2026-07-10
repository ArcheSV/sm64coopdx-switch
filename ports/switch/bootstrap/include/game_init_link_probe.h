#pragma once

#include <stdbool.h>

typedef struct Sm64NxGameInitProbeStatus {
    bool link_ok;
    bool controller_globals_ok;
    bool adjust_analog_ok;
    float stick_x;
    float stick_y;
    float stick_mag;
} Sm64NxGameInitProbeStatus;

Sm64NxGameInitProbeStatus sm64nx_game_init_link_probe(void);
