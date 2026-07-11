#include "sm64nx_offline.h"

#include "game/area.h"
#include "game/hardcoded.h"
#include "game/ingame_menu.h"
#include "game/level_update.h"
#include "game/save_file.h"
#include "pc/configfile.h"
#include "pc/djui/djui_panel.h"
#include "pc/djui/djui_panel_main.h"
#include "pc/lua/smlua.h"
#include "pc/lua/smlua_hooks.h"
#include "pc/mods/mods.h"
#include "pc/network/sync_object.h"
#include "pc/utils/misc.h"

extern s16 gChangeLevelTransition;

#if !defined(SM64NX_ENABLE_NETWORK)
struct ServerSettings gServerSettings = {
    .playerInteractions = PLAYER_INTERACTIONS_SOLID,
    .bouncyLevelBounds = BOUNCY_LEVEL_BOUNDS_OFF,
    .pvpType = PLAYER_PVP_CLASSIC,
    .stayInLevelAfterStar = STAR_LEAVE_LEVEL,
    .playerKnockbackStrength = 25,
    .skipIntro = FALSE,
    .bubbleDeath = TRUE,
    .enablePlayersInLevelDisplay = FALSE,
    .enablePlayerList = FALSE,
    .headlessServer = FALSE,
    .nametags = FALSE,
    .maxPlayers = 1,
    .pauseAnywhere = FALSE,
};

struct NametagsSettings gNametagsSettings = {
    .showHealth = false,
    .showSelfTag = false,
};
#endif

// The Switch target has no desktop update service, so the real DJUI main
// panel should always display its version label instead of an update prompt.
bool gUpdateMessage = false;

void sm64nx_offline_apply_settings(void) {
    gServerSettings.playerInteractions = configPlayerInteraction;
    gServerSettings.playerKnockbackStrength = configPlayerKnockbackStrength;
    gServerSettings.pvpType = configPvpType;
    gServerSettings.stayInLevelAfterStar = configStayInLevelAfterStar;
    gServerSettings.bouncyLevelBounds = configBouncyLevelBounds;
    gServerSettings.skipIntro = configSkipIntro;
    gServerSettings.pauseAnywhere = configPauseAnywhere;
    gServerSettings.bubbleDeath = configBubbleDeath;
    gServerSettings.nametags = configNametags;
    gServerSettings.maxPlayers = 1;
}

void sm64nx_offline_start_game(void) {
#if defined(SM64NX_ENABLE_NETWORK)
    extern void djui_panel_do_host(bool reconnecting, bool playSound);
    network_reset_reconnect_and_rehost();
    djui_panel_do_host(false, true);
#else
    stop_demo(NULL);
    djui_panel_shutdown();

    // Apply the selection made in the host menu. Reinitializing Lua also
    // clears hooks and level overrides from mods that were just disabled.
    mods_activate(&gLocalMods);
    smlua_init();

    if (configHostSaveSlot < 1 || configHostSaveSlot > NUM_SAVE_FILES) {
        configHostSaveSlot = 1;
    }
    gCurrSaveFileNum = (s16) configHostSaveSlot;
    gNetworkType = NT_SERVER;

    update_all_mario_stars();
    sm64nx_offline_apply_settings();
    sm64nx_offline_network_init();
    fake_lvl_init_from_save_file();
    gChangeLevelTransition = gLevelValues.entryLevel;
    play_transition(WARP_TRANSITION_FADE_INTO_STAR, 0x14, 0x00, 0x00, 0x00);
#endif
}

void sm64nx_offline_leave_game(void) {
#if defined(SM64NX_ENABLE_NETWORK)
    network_reset_reconnect_and_rehost();
    network_shutdown(true, false, false, false);
#else
    smlua_call_event_hooks(HOOK_ON_EXIT);
    djui_panel_shutdown();

    sync_objects_clear();
    mods_clear(&gActiveMods);
    smlua_shutdown();
    smlua_init();

    sm64nx_offline_network_init();
    gNetworkType = NT_NONE;
    gMenuMode = -1;
    gChangeLevel = -1;
    gChangeLevelTransition = -1;
    gDjuiInMainMenu = true;
    djui_panel_main_create(NULL);
    update_menu_level();
#endif
}
