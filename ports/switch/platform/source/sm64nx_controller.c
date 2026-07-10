#include "sm64nx_controller.h"

#include <string.h>

#include "sm64nx_controller_api.h"
#include "sm64nx_hid.h"
#if !defined(SM64NX_SMOKE)
#include "pc/controller/controller_mouse.h"
#include "pc/configfile.h"
#endif

static Sm64NxHidSnapshot s_hid = { 0 };
static uint32_t s_last_raw_key = VK_INVALID;
static Sm64NxControllerSnapshot s_snapshot = { 0 };

static int8_t sm64nx_scale_axis(int32_t value) {
    if (value > -4096 && value < 4096) {
        return 0;
    }

    value /= 256;
    if (value > 127) {
        return 127;
    }
    if (value < -128) {
        return -128;
    }
    return (int8_t)value;
}

static void sm64nx_update_last_raw_key(uint64_t buttons_down) {
    if (buttons_down == 0) {
        return;
    }

    for (uint32_t i = 0; i < 64; ++i) {
        if ((buttons_down & (UINT64_C(1) << i)) != 0) {
            s_last_raw_key = i;
            return;
        }
    }
}

static uint16_t sm64nx_map_buttons(uint64_t buttons) {
    uint16_t mapped = 0;

    if ((buttons & SM64NX_HID_BUTTON_A) != 0) mapped |= A_BUTTON;
    if ((buttons & SM64NX_HID_BUTTON_B) != 0) mapped |= B_BUTTON;
    if ((buttons & SM64NX_HID_BUTTON_X) != 0) mapped |= X_BUTTON;
    if ((buttons & SM64NX_HID_BUTTON_Y) != 0) mapped |= Y_BUTTON;
    if ((buttons & SM64NX_HID_BUTTON_L) != 0) mapped |= L_TRIG;
    if ((buttons & SM64NX_HID_BUTTON_R) != 0) mapped |= R_TRIG;
    if ((buttons & (SM64NX_HID_BUTTON_ZL | SM64NX_HID_BUTTON_ZR)) != 0) mapped |= Z_TRIG;
    if ((buttons & SM64NX_HID_BUTTON_PLUS) != 0) mapped |= START_BUTTON;

    if ((buttons & SM64NX_HID_BUTTON_UP) != 0) mapped |= U_JPAD;
    if ((buttons & SM64NX_HID_BUTTON_DOWN) != 0) mapped |= D_JPAD;
    if ((buttons & SM64NX_HID_BUTTON_LEFT) != 0) mapped |= L_JPAD;
    if ((buttons & SM64NX_HID_BUTTON_RIGHT) != 0) mapped |= R_JPAD;

    if ((buttons & (SM64NX_HID_BUTTON_STICK_R_UP | SM64NX_HID_BUTTON_LAGON_C_UP)) != 0) mapped |= U_CBUTTONS;
    if ((buttons & (SM64NX_HID_BUTTON_STICK_R_DOWN | SM64NX_HID_BUTTON_LAGON_C_DOWN)) != 0) mapped |= D_CBUTTONS;
    if ((buttons & (SM64NX_HID_BUTTON_STICK_R_LEFT | SM64NX_HID_BUTTON_LAGON_C_LEFT)) != 0) mapped |= L_CBUTTONS;
    if ((buttons & (SM64NX_HID_BUTTON_STICK_R_RIGHT | SM64NX_HID_BUTTON_LAGON_C_RIGHT)) != 0) mapped |= R_CBUTTONS;

    return mapped;
}

void sm64nx_controller_init(void) {
    sm64nx_hid_init();
}

static void sm64nx_controller_read_pad(OSContPad* pad) {
    if (pad == NULL) {
        return;
    }

    sm64nx_hid_update(&s_hid);

    memset(pad, 0, sizeof(*pad));
    pad->button = sm64nx_map_buttons(s_hid.buttons);
    pad->stick_x = sm64nx_scale_axis(s_hid.left_x);
    pad->stick_y = sm64nx_scale_axis(s_hid.left_y);
    pad->ext_stick_x = sm64nx_scale_axis(s_hid.right_x);
    pad->ext_stick_y = sm64nx_scale_axis(s_hid.right_y);
    pad->errnum = 0;

    if (s_hid.right_x < -12000) pad->button |= L_CBUTTONS;
    if (s_hid.right_x > 12000) pad->button |= R_CBUTTONS;
    if (s_hid.right_y > 12000) pad->button |= U_CBUTTONS;
    if (s_hid.right_y < -12000) pad->button |= D_CBUTTONS;

    sm64nx_update_last_raw_key(s_hid.buttons_down);

#if !defined(SM64NX_SMOKE)
    mouse_window_buttons_pressed = s_hid.touch_down ? L_MOUSE_BUTTON : 0;
    mouse_window_buttons_released = s_hid.touch_up ? L_MOUSE_BUTTON : 0;
    mouse_window_buttons = s_hid.touch_active ? L_MOUSE_BUTTON : 0;
    if (s_hid.touch_active) {
        mouse_window_x = (s_hid.touch_x * configWindow.w) / 1280;
        mouse_window_y = (s_hid.touch_y * configWindow.h) / 720;
        mouse_init_ok = true;
    }
#endif

    s_snapshot.connected = s_hid.connected;
    s_snapshot.nx_buttons = s_hid.buttons;
    s_snapshot.nx_buttons_down = s_hid.buttons_down;
    s_snapshot.n64_buttons = pad->button;
    s_snapshot.stick_x = pad->stick_x;
    s_snapshot.stick_y = pad->stick_y;
    s_snapshot.ext_stick_x = pad->ext_stick_x;
    s_snapshot.ext_stick_y = pad->ext_stick_y;
}

void sm64nx_controller_update(void) {
    OSContPad pad;
    sm64nx_controller_read_pad(&pad);
}

static uint32_t controller_switch_rawkey(void) {
    const uint32_t key = s_last_raw_key;
    s_last_raw_key = VK_INVALID;
    return key;
}

static void controller_switch_rumble_play(float strength, float time) {
    (void)strength;
    (void)time;
}

static void controller_switch_rumble_stop(void) {
}

static void controller_switch_reconfig(void) {
}

void sm64nx_controller_shutdown(void) {
    sm64nx_hid_shutdown();
    memset(&s_hid, 0, sizeof(s_hid));
    memset(&s_snapshot, 0, sizeof(s_snapshot));
    s_last_raw_key = VK_INVALID;
}

static void controller_switch_init(void) {
    sm64nx_controller_init();
}

static void controller_switch_read(OSContPad* pad) {
    sm64nx_controller_read_pad(pad);
}

static void controller_switch_shutdown(void) {
    sm64nx_controller_shutdown();
}

struct ControllerAPI controller_switch = {
    VK_BASE_SWITCH,
    controller_switch_init,
    controller_switch_read,
    controller_switch_rawkey,
    controller_switch_rumble_play,
    controller_switch_rumble_stop,
    controller_switch_reconfig,
    controller_switch_shutdown,
};

Sm64NxControllerSnapshot sm64nx_controller_snapshot(void) {
    return s_snapshot;
}

uint64_t sm64nx_controller_buttons_down(void) {
    return s_snapshot.nx_buttons_down;
}

bool sm64nx_controller_primary_pressed(void) {
    return (s_snapshot.nx_buttons_down & SM64NX_HID_BUTTON_A) != 0;
}

bool sm64nx_controller_should_exit(void) {
    return (s_snapshot.nx_buttons_down & SM64NX_HID_BUTTON_PLUS) != 0;
}
