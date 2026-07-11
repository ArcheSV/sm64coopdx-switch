#pragma once

// CoopDX gameplay code reads these settings even when no session is running.
// The Switch's first game target provides them locally with vanilla defaults.
#define SM64NX_OFFLINE 1
#include "pc/network/network.h"

void sm64nx_offline_network_init(void);
void sm64nx_offline_update(void);
void sm64nx_offline_apply_settings(void);
void sm64nx_offline_start_game(void);
void sm64nx_offline_leave_game(void);
