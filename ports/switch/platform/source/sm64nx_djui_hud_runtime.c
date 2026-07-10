#include "pc/djui/djui.h"
#include "pc/djui/djui_gfx.h"
#include "pc/djui/djui_hud_utils.h"
#include "pc/lua/smlua_hooks.h"
#include "game/ingame_menu.h"

#if !defined(SM64NX_ENABLE_DJUI)

void djui_reset_hud_params(void) {
    djui_hud_set_resolution(RESOLUTION_DJUI);
    djui_hud_set_font(FONT_NORMAL);
    djui_hud_set_rotation(0, ROTATION_PIVOT_X_LEFT, ROTATION_PIVOT_Y_TOP);
    djui_hud_set_text_alignment(TEXT_HALIGN_LEFT, TEXT_VALIGN_TOP);
    djui_hud_reset_color();
    djui_hud_reset_text_color();
    djui_hud_set_filter(FILTER_NEAREST);
    djui_hud_reset_viewport();
    djui_hud_reset_scissor();
}

void djui_render(void) {
    if (gDjuiDisabled || gLuaState == NULL) {
        return;
    }

    gDjuiHudUtilsZ = 0;
    djui_reset_hud_params();
    create_dl_ortho_matrix();
    djui_gfx_displaylist_begin();
    smlua_call_event_hooks(HOOK_ON_HUD_RENDER, djui_reset_hud_params);
    djui_gfx_displaylist_end();
}

#endif
