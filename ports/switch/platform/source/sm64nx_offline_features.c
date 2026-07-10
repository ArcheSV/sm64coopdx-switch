#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(SM64NX_ENABLE_DJUI_HUD)
struct DjuiColor {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
};
#endif

// The offline Switch target keeps desktop-only UI, online networking, and full
// DynOS packs disabled. These fallbacks cover extension points that remain
// outside the native base-game and Lua HUD runtime.
#define SM64NX_STUB(name) __attribute__((noinline)) unsigned long long name() { return 0; }
#define SM64NX_STORAGE(name, size) __attribute__((aligned(16))) unsigned char name[size]

extern bool sm64nx_append_log_line(const char *line);

#if defined(SM64NX_ENABLE_DJUI)
const char *translate_bind_to_name(int bind) {
    static char name[16];
    if ((unsigned int) bind == 0xffffffffU) {
        return "";
    }
    snprintf(name, sizeof(name), "0x%X", (unsigned int) bind);
    return name;
}
#endif

static void sm64nx_log_lua_ui(const char *kind, const char *message) {
    char line[512];
    snprintf(line, sizeof(line), "lua %s: %.470s", kind, message != NULL ? message : "");
    sm64nx_append_log_line(line);
}

#if !defined(SM64NX_ENABLE_LUA)
unsigned long long camera_config_get_x_sensitivity() { return 50; }
unsigned long long camera_config_get_y_sensitivity() { return 50; }
unsigned long long camera_config_get_aggression() { return 50; }
unsigned long long camera_config_get_centering() { return 50; }
unsigned long long camera_config_get_deceleration() { return 50; }
unsigned long long camera_config_get_pan_level() { return 50; }
unsigned long long camera_config_is_analog_cam_enabled() { return 1; }
unsigned long long camera_config_is_collision_enabled() { return 1; }
unsigned long long camera_config_is_dpad_enabled() { return 1; }
unsigned long long camera_config_is_free_cam_enabled() { return 0; }
unsigned long long camera_config_is_mouse_look_enabled() { return 0; }
unsigned long long camera_config_is_x_inverted() { return 0; }
unsigned long long camera_config_is_y_inverted() { return 0; }
#endif
SM64NX_STUB(controller_mouse_read_window)

SM64NX_STUB(ban_list_add)

#if !defined(SM64NX_ENABLE_DJUI)
SM64NX_STUB(djui_base_destroy)
SM64NX_STUB(djui_base_set_visible)
SM64NX_STUB(djui_console_message_create)
#if !defined(SM64NX_ENABLE_DJUI_HUD)
SM64NX_STUB(djui_gfx_displaylist_begin)
SM64NX_STUB(djui_gfx_displaylist_end)
SM64NX_STUB(djui_hud_clear_interp_data)
#endif
SM64NX_STUB(djui_panel_pause_create)
#if !defined(SM64NX_ENABLE_DJUI_HUD)
SM64NX_STUB(djui_render)
SM64NX_STUB(djui_reset_hud_params)
#endif
SM64NX_STUB(djui_shutdown)

void djui_chat_message_create(const char *message) {
    sm64nx_log_lua_ui("chat", message);
}

void djui_console_toggle(void) {
    sm64nx_append_log_line("lua console: unavailable in HUD-only mode");
}

bool djui_console_is_open(void) {
    return false;
}

char *djui_language_get(const char *section, const char *key) {
    (void) section;
    return (char *) (key != NULL ? key : "");
}

char *djui_menu_get_rainbow_string_color(int color) {
    static char *colors[] = { "\\#ff4040\\", "\\#40ff40\\", "\\#4080ff\\", "\\#ffff40\\" };
    return colors[color >= 0 && color < 4 ? color : 0];
}

void djui_popup_create(const char *message, int lines) {
    (void) lines;
    sm64nx_log_lua_ui("popup", message);
}

#if defined(SM64NX_ENABLE_DJUI_HUD)
bool djui_text_parse_color(char *begin, const char *end, bool ignore_alpha,
                           const struct DjuiColor *base_color, char **next_char,
                           struct DjuiColor *parsed_color) {
    if (begin == NULL || end == NULL || begin >= end || begin[0] != '\\' ||
        begin + 2 > end || begin[1] != '#') {
        return false;
    }

    char *cursor = begin + 2;
    uint32_t color = 0;
    size_t length = 0;
    while (cursor < end && *cursor != '\\') {
        uint8_t piece;
        if (*cursor >= '0' && *cursor <= '9') {
            piece = (uint8_t) (*cursor - '0');
        } else if (*cursor >= 'a' && *cursor <= 'f') {
            piece = (uint8_t) (10 + *cursor - 'a');
        } else if (*cursor >= 'A' && *cursor <= 'F') {
            piece = (uint8_t) (10 + *cursor - 'A');
        } else {
            return false;
        }
        color = (color << 4) | piece;
        ++length;
        ++cursor;
    }
    if (cursor >= end || *cursor != '\\') {
        return false;
    }

    if (parsed_color != NULL) {
        switch (length) {
            case 0:
                if (base_color != NULL) {
                    *parsed_color = *base_color;
                }
                break;
            case 3:
                parsed_color->r = (uint8_t) ((((color >> 8) & 0xf) << 4) | ((color >> 8) & 0xf));
                parsed_color->g = (uint8_t) ((((color >> 4) & 0xf) << 4) | ((color >> 4) & 0xf));
                parsed_color->b = (uint8_t) (((color & 0xf) << 4) | (color & 0xf));
                parsed_color->a = 0xff;
                break;
            case 4:
                parsed_color->r = (uint8_t) ((((color >> 12) & 0xf) << 4) | ((color >> 12) & 0xf));
                parsed_color->g = (uint8_t) ((((color >> 8) & 0xf) << 4) | ((color >> 8) & 0xf));
                parsed_color->b = (uint8_t) ((((color >> 4) & 0xf) << 4) | ((color >> 4) & 0xf));
                parsed_color->a = ignore_alpha ? 0xff : (uint8_t) (((color & 0xf) << 4) | (color & 0xf));
                break;
            case 6:
                parsed_color->r = (uint8_t) ((color >> 16) & 0xff);
                parsed_color->g = (uint8_t) ((color >> 8) & 0xff);
                parsed_color->b = (uint8_t) (color & 0xff);
                parsed_color->a = 0xff;
                break;
            case 8:
                parsed_color->r = (uint8_t) ((color >> 24) & 0xff);
                parsed_color->g = (uint8_t) ((color >> 16) & 0xff);
                parsed_color->b = (uint8_t) ((color >> 8) & 0xff);
                parsed_color->a = ignore_alpha ? 0xff : (uint8_t) (color & 0xff);
                break;
            default:
                return false;
        }
    } else if (length != 0 && length != 3 && length != 4 && length != 6 && length != 8) {
        return false;
    }

    if (next_char != NULL) {
        *next_char = cursor + 1;
    }
    return true;
}

bool djui_text_is_printable(const char *text) {
    return text != NULL && (!iscntrl((unsigned char) *text) || (unsigned char) *text == 0x7f);
}
#endif

char *djui_text_get_uncolored_string(char *dest, size_t length, const char *str) {
    if (length == 0 || str == NULL) {
        return dest;
    }

    if (dest == NULL) {
        dest = malloc(length);
        if (dest == NULL) {
            return NULL;
        }
    }

    const char *src = str;
    char *out = dest;
    char *out_end = dest + length - 1;
    while (*src != '\0' && out < out_end) {
        if (src[0] == '\\' && src[1] == '#') {
            const char *color_end = strchr(src + 2, '\\');
            if (color_end != NULL) {
                const size_t digits = (size_t) (color_end - (src + 2));
                bool valid_length = digits == 0 || digits == 3 || digits == 4 || digits == 6 || digits == 8;
                bool valid_digits = true;
                for (const char *c = src + 2; c < color_end; ++c) {
                    if (!isxdigit((unsigned char) *c)) {
                        valid_digits = false;
                        break;
                    }
                }
                if (valid_length && valid_digits) {
                    src = color_end + 1;
                    continue;
                }
            }
        }
        *out++ = *src++;
    }
    *out = '\0';
    return dest;
}
#endif

SM64NX_STUB(dynos_actor_get_mod_index_and_token)
SM64NX_STUB(dynos_behavior_get_active_mod_index)
SM64NX_STUB(dynos_behavior_get_token)
SM64NX_STUB(dynos_collision_get)
SM64NX_STUB(dynos_geolayout_get)
SM64NX_STUB(dynos_level_get_token)
SM64NX_STUB(dynos_level_load_background)
unsigned long long dynos_level_is_vanilla_level() { return 1; }
SM64NX_STUB(dynos_movtexqc_get_from_id)
SM64NX_STUB(dynos_pack_get_count)
SM64NX_STUB(dynos_pack_get_enabled)
SM64NX_STUB(dynos_pack_get_name)
SM64NX_STUB(dynos_smlua_clear_gfx_command_cache)
void *dynos_update_cmd(void *cmd) {
    (void) cmd;
    return NULL;
}
SM64NX_STUB(dynos_update_gfx)
SM64NX_STUB(dynos_warp_to_start_level)

#if !defined(SM64NX_ENABLE_HMAP)
SM64NX_STUB(hmap_begin)
SM64NX_STUB(hmap_create)
SM64NX_STUB(hmap_destroy)
SM64NX_STUB(hmap_get)
SM64NX_STUB(hmap_next)
SM64NX_STUB(hmap_put)
#endif

SM64NX_STUB(lock_mutex)
SM64NX_STUB(lag_compensation_get_local_state)
#if !defined(SM64NX_ENABLE_LUA)
SM64NX_STUB(lua_rawgeti)
SM64NX_STUB(lua_pushinteger)
#endif
SM64NX_STUB(moderator_list_add)
SM64NX_STUB(nametags_render)
SM64NX_STUB(nametags_reset)
SM64NX_STUB(network_allow_mod_dev_mode)
SM64NX_STUB(network_mod_dev_mode_reload)
SM64NX_STUB(network_send_collect_coin)
SM64NX_STUB(network_send_collect_item)
SM64NX_STUB(network_send_collect_star)
SM64NX_STUB(network_send_level_area_inform)
SM64NX_STUB(network_send_level_respawn_info)
SM64NX_STUB(network_send_object)
SM64NX_STUB(network_send_object_reliability)
SM64NX_STUB(network_send_save_file)
SM64NX_STUB(network_send_save_set_flag)
SM64NX_STUB(network_send_spawn_objects)
SM64NX_STUB(network_send_spawn_star)
SM64NX_STUB(network_send_spawn_star_nle)

#if !defined(SM64NX_ENABLE_LUA)
SM64NX_STUB(smlua_audio_utils_override)
SM64NX_STUB(smlua_call_action_hook)
SM64NX_STUB(smlua_call_behavior_hook)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ALLOW_FORCE_WATER_ACTION)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ALLOW_HAZARD_SURFACE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ALLOW_INTERACT)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ALLOW_PVP_ATTACK)
SM64NX_STUB(smlua_call_event_hooks_HOOK_BEFORE_GEO_PROCESS)
SM64NX_STUB(smlua_call_event_hooks_HOOK_BEFORE_MARIO_UPDATE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_BEFORE_PHYS_STEP)
SM64NX_STUB(smlua_call_event_hooks_HOOK_BEFORE_PLAY_MODE_UPDATE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_BEFORE_SET_MARIO_ACTION)
SM64NX_STUB(smlua_call_event_hooks_HOOK_BEFORE_WARP)
SM64NX_STUB(smlua_call_event_hooks_HOOK_CHARACTER_SOUND)
SM64NX_STUB(smlua_call_event_hooks_HOOK_DIALOG_SOUND)
SM64NX_STUB(smlua_call_event_hooks_HOOK_GET_STAR_COLLECTION_DIALOG)
SM64NX_STUB(smlua_call_event_hooks_HOOK_MARIO_OVERRIDE_FLOOR_CLASS)
SM64NX_STUB(smlua_call_event_hooks_HOOK_MARIO_OVERRIDE_GEOMETRY_INPUTS)
SM64NX_STUB(smlua_call_event_hooks_HOOK_MARIO_OVERRIDE_PHYS_STEP_DEFACTO_SPEED)
SM64NX_STUB(smlua_call_event_hooks_HOOK_MARIO_UPDATE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_OBJECT_SET_MODEL)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_ADD_SURFACE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_ATTACK_OBJECT)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_CHANGE_CAMERA_ANGLE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_CLEAR_AREAS)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_COLLIDE_LEVEL_BOUNDS)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_DEATH)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_DIALOG)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_FIND_CEIL)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_FIND_FLOOR)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_FIND_POISON_GAS_LEVEL)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_FIND_SURFACE_ON_RAY)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_FIND_WALL_COLLISION)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_FIND_WATER_LEVEL)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_GEO_PROCESS)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_GEO_PROCESS_CHILDREN)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_HUD_RENDER_BEHIND)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_INSTANT_WARP)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_INTERACT)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_INTERACTIONS)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_OBJECT_UNLOAD)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_PLAY_MODE_UPDATE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_PLAY_SOUND)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_PVP_ATTACK)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_SCREEN_TRANSITION)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_SEQ_LOAD)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_SYNC_OBJECT_UNLOAD)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_WARP)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_LEVEL_INIT)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_OBJECT_ANIM_UPDATE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_OBJECT_LOAD)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_OBJECT_RENDER)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_PAUSE_EXIT)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_SET_CAMERA_MODE)
SM64NX_STUB(smlua_call_event_hooks_HOOK_ON_SET_MARIO_ACTION)
SM64NX_STUB(smlua_call_event_hooks_HOOK_USE_ACT_SELECT)
SM64NX_STUB(smlua_call_event_hooks_HOOK_MIRROR_MARIO_RENDER)
SM64NX_STUB(smlua_call_hook)
SM64NX_STUB(smlua_cobject_invalidate)
SM64NX_STUB(smlua_free)
SM64NX_STUB(smlua_get_action_interaction_type)
SM64NX_STUB(smlua_get_any_integer_mod_variable)
SM64NX_STUB(smlua_get_behavior_command)
SM64NX_STUB(smlua_get_function_mod_variable)
SM64NX_STUB(smlua_get_integer_mod_variable)
SM64NX_STUB(smlua_get_original_behavior_from_id)
SM64NX_STUB(smlua_level_util_get_info)
SM64NX_STUB(smlua_mod_error)
SM64NX_STUB(smlua_logline)
SM64NX_STUB(smlua_override_behavior)
SM64NX_STUB(smlua_push_object)
#endif

SM64NX_STUB(sync_object_forget)
SM64NX_STUB(sync_object_forget_last_reliable_packet)
SM64NX_STUB(sync_object_get)
SM64NX_STUB(sync_object_get_object)
SM64NX_STUB(sync_object_init)
SM64NX_STUB(sync_object_init_field_with_size)
SM64NX_STUB(sync_object_is_initialized)
SM64NX_STUB(sync_object_is_owned_locally)
SM64NX_STUB(sync_object_override_object)
SM64NX_STUB(sync_object_set_id)
SM64NX_STUB(sync_object_should_own)
SM64NX_STUB(sync_objects_clear)
SM64NX_STUB(unlock_mutex)

#if !defined(SM64NX_ENABLE_LUA)
float *smlua_get_vec3f_for_play_sound(float *position) {
    return position;
}
#endif

#if !defined(SM64NX_ENABLE_MODS)
SM64NX_STORAGE(gActiveMods, 4096);
#endif
#if !defined(SM64NX_ENABLE_DJUI)
// The full DJUI runtime owns these symbols when the Switch build includes it.
SM64NX_STORAGE(gDjuiChatBoxFocus, 16);
SM64NX_STORAGE(gDjuiConsoleFocus, 16);
SM64NX_STORAGE(gDjuiConsoleTmpBuffer, 1024);
SM64NX_STORAGE(gDjuiInMainMenu, 16);
SM64NX_STORAGE(gDjuiInPlayerMenu, 16);
SM64NX_STORAGE(gDjuiDisabled, 16);
SM64NX_STORAGE(gDjuiPaletteToggle, 16);
SM64NX_STORAGE(gDjuiPanelPauseCreated, 16);
SM64NX_STORAGE(gInteractablePad, 64);
SM64NX_STORAGE(gInteractableOverridePad, 64);
SM64NX_STORAGE(gMainMenuSounds, 4096);
#endif
#if !defined(SM64NX_ENABLE_MODS)
SM64NX_STORAGE(gLocalMods, 4096);
#endif
#if !defined(SM64NX_ENABLE_LUA)
void *gLuaLoadingMod = 0;
void *gLuaState = 0;
#endif
static unsigned char sModerator[64];
void *gModerator = sModerator;
void *gModeratorAddresses = 0;
unsigned short gModeratorCount;
unsigned int gBanCount;
void *gBanAddresses = 0;
void *gBanPerm = 0;
SM64NX_STORAGE(gPcDebug, 4096);
#if !defined(SM64NX_ENABLE_LUA)
SM64NX_STORAGE(gReplacedCourseActNameTable, 16384);
SM64NX_STORAGE(gSmLuaConvertSuccess, 16);
SM64NX_STORAGE(gSmLuaSuppressErrors, 16);
#endif

bool mouse_init_ok;
uint32_t mouse_buttons;
int32_t mouse_x;
int32_t mouse_y;
uint32_t mouse_window_buttons;
uint32_t mouse_window_buttons_pressed;
uint32_t mouse_window_buttons_released;
int32_t mouse_window_x;
int32_t mouse_window_y;
uint32_t mouse_scroll_timestamp;
float mouse_scroll_x;
float mouse_scroll_y;
bool mouse_relative_enabled;
