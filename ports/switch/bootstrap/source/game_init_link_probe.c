#include "game_init_link_probe.h"

#include <string.h>

#include "game/game_init.c"

Sm64NxGameInitProbeStatus sm64nx_game_init_link_probe(void) {
    Sm64NxGameInitProbeStatus status = { 0 };

    status.link_ok = gPlayer1Controller == &gControllers[0] && gPlayer2Controller == &gControllers[1];

    struct Controller* controller = &gControllers[0];
    memset(controller, 0, sizeof(*controller));
    controller->rawStickX = 70;
    controller->rawStickY = 0;
    adjust_analog_stick(controller);

    status.controller_globals_ok = gPlayer1Controller == controller && gPlayer1Controller->rawStickX == 70;
    status.stick_x = controller->stickX;
    status.stick_y = controller->stickY;
    status.stick_mag = controller->stickMag;
    status.adjust_analog_ok = controller->stickX == 64.0f &&
                              controller->stickY == 0.0f &&
                              controller->stickMag == 64.0f;

    return status;
}
