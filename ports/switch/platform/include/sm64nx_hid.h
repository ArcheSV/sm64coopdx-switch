#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SM64NX_HID_BUTTON_A             (UINT64_C(1) << 0)
#define SM64NX_HID_BUTTON_B             (UINT64_C(1) << 1)
#define SM64NX_HID_BUTTON_X             (UINT64_C(1) << 2)
#define SM64NX_HID_BUTTON_Y             (UINT64_C(1) << 3)
#define SM64NX_HID_BUTTON_L             (UINT64_C(1) << 6)
#define SM64NX_HID_BUTTON_R             (UINT64_C(1) << 7)
#define SM64NX_HID_BUTTON_ZL            (UINT64_C(1) << 8)
#define SM64NX_HID_BUTTON_ZR            (UINT64_C(1) << 9)
#define SM64NX_HID_BUTTON_PLUS          (UINT64_C(1) << 10)
#define SM64NX_HID_BUTTON_LEFT          (UINT64_C(1) << 12)
#define SM64NX_HID_BUTTON_UP            (UINT64_C(1) << 13)
#define SM64NX_HID_BUTTON_RIGHT         (UINT64_C(1) << 14)
#define SM64NX_HID_BUTTON_DOWN          (UINT64_C(1) << 15)
#define SM64NX_HID_BUTTON_STICK_R_LEFT  (UINT64_C(1) << 20)
#define SM64NX_HID_BUTTON_STICK_R_UP    (UINT64_C(1) << 21)
#define SM64NX_HID_BUTTON_STICK_R_RIGHT (UINT64_C(1) << 22)
#define SM64NX_HID_BUTTON_STICK_R_DOWN  (UINT64_C(1) << 23)
#define SM64NX_HID_BUTTON_LAGON_C_LEFT  (UINT64_C(1) << 31)
#define SM64NX_HID_BUTTON_LAGON_C_UP    (UINT64_C(1) << 32)
#define SM64NX_HID_BUTTON_LAGON_C_RIGHT (UINT64_C(1) << 33)
#define SM64NX_HID_BUTTON_LAGON_C_DOWN  (UINT64_C(1) << 34)

typedef struct Sm64NxHidSnapshot {
    bool connected;
    uint64_t buttons;
    uint64_t buttons_down;
    int32_t left_x;
    int32_t left_y;
    int32_t right_x;
    int32_t right_y;
    bool touch_active;
    bool touch_down;
    bool touch_up;
    int32_t touch_x;
    int32_t touch_y;
} Sm64NxHidSnapshot;

void sm64nx_hid_init(void);
void sm64nx_hid_update(Sm64NxHidSnapshot* snapshot);
void sm64nx_hid_shutdown(void);
