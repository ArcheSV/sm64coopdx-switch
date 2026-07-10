#include "sm64nx_hid.h"

#include <string.h>

#include <switch.h>

static PadState s_pad;
static bool s_hid_initialized = false;
static bool s_touch_active = false;

void sm64nx_hid_init(void) {
    if (s_hid_initialized) {
        return;
    }

    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&s_pad);
    s_hid_initialized = true;
}

void sm64nx_hid_update(Sm64NxHidSnapshot* snapshot) {
    if (snapshot == NULL) {
        return;
    }

    sm64nx_hid_init();
    padUpdate(&s_pad);

    memset(snapshot, 0, sizeof(*snapshot));
    snapshot->connected = padIsConnected(&s_pad);
    snapshot->buttons = padGetButtons(&s_pad);
    snapshot->buttons_down = padGetButtonsDown(&s_pad);

    const HidAnalogStickState left_stick = padGetStickPos(&s_pad, 0);
    const HidAnalogStickState right_stick = padGetStickPos(&s_pad, 1);
    snapshot->left_x = left_stick.x;
    snapshot->left_y = left_stick.y;
    snapshot->right_x = right_stick.x;
    snapshot->right_y = right_stick.y;

    HidTouchScreenState touch_state = { 0 };
    const bool touch_active = hidGetTouchScreenStates(&touch_state, 1) > 0 && touch_state.count > 0;
    snapshot->touch_active = touch_active;
    snapshot->touch_down = touch_active && !s_touch_active;
    snapshot->touch_up = !touch_active && s_touch_active;
    if (touch_active) {
        snapshot->touch_x = (int32_t)touch_state.touches[0].x;
        snapshot->touch_y = (int32_t)touch_state.touches[0].y;
    }
    s_touch_active = touch_active;
}

void sm64nx_hid_shutdown(void) {
    s_hid_initialized = false;
    s_touch_active = false;
}
