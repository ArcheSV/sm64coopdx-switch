#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <ultra64.h>

#include "sm64nx_offline.h"

#include "engine/math_util.h"
#include "game/object_helpers.h"
#include "game/object_list_processor.h"
#include "game/camera.h"
#include "game/ingame_menu.h"
#include "object_constants.h"
#include "object_fields.h"
#include "behavior_table.h"
#include "pc/lua/smlua.h"
#include "pc/lua/utils/smlua_gfx_utils.h"
#include "pc/lua/utils/smlua_obj_utils.h"
#include "pc/djui/djui.h"
#include "pc/mods/mods.h"
#include "pc/network/network.h"
#include "pc/network/network_player.h"
#include "pc/network/network_utils.h"

struct NetworkPlayer gNetworkPlayers[MAX_PLAYERS] = {
    [0] = {
        .connected = true,
        .type = NPT_LOCAL,
        .localIndex = 0,
        .globalIndex = 0,
    },
};
struct NetworkPlayer *gNetworkPlayerLocal = &gNetworkPlayers[0];
struct NetworkPlayer *gNetworkPlayerServer = &gNetworkPlayers[0];
struct NetworkSystem *gNetworkSystem = NULL;
enum NetworkType gNetworkType = NT_NONE;
bool gNetworkAreaLoaded;
bool gNetworkAreaSyncing;
u32 gNetworkAreaTimer;
u32 gNetworkAreaTimerClock;
void *gNetworkServerAddr;
bool gNetworkSentJoin;
u16 gNetworkRequestLocationTimer;
u8 gDebugPacketIdBuffer[256];
u8 gDebugPacketSentBuffer[256];
u8 gDebugPacketOnBuffer;
u32 gNetworkStartupTimer;

void sm64nx_offline_network_init(void) {
    struct NetworkPlayer *player = &gNetworkPlayers[0];
    player->connected = true;
    player->type = NPT_LOCAL;
    player->localIndex = 0;
    player->globalIndex = 0;
    player->moderator = true;
    player->modelIndex = (u8) configPlayerModel;
    player->overrideModelIndex = player->modelIndex;
    player->palette = configPlayerPalette;
    player->overridePalette = configPlayerPalette;
    snprintf(player->name, sizeof(player->name), "%s", configPlayerName[0] != '\0' ? configPlayerName : "Player");
    snprintf(player->discordId, sizeof(player->discordId), "%s", "0");
    gNetworkAreaTimer = 0;
    gNetworkAreaTimerClock = 0;
}

void network_player_update_model(u8 localIndex) {
    if (localIndex >= MAX_PLAYERS) return;
    struct MarioState* mario = &gMarioStates[localIndex];
    struct NetworkPlayer* player = &gNetworkPlayers[localIndex];
    u8 character = player->overrideModelIndex;
    if (character >= CT_MAX) character = CT_MARIO;
    mario->character = &gCharacters[character];
    if (mario->marioObj != NULL && mario->marioObj->behavior == bhvMario) {
        obj_set_model(mario->marioObj, mario->character->modelId);
    }
}

void sm64nx_offline_update(void) {
    sm64nx_offline_apply_settings();
    if (!network_check_singleplayer_pause() && !gDjuiInMainMenu) {
        ++gNetworkAreaTimer;
    }
}

bool network_player_name_valid(char *buffer) {
    return buffer != NULL && buffer[0] != '\0';
}

u8 network_player_connected_count(void) {
    return 1;
}

struct NetworkPlayer *network_player_from_global_index(u8 globalIndex) {
    return globalIndex == 0 ? &gNetworkPlayers[0] : NULL;
}

struct NetworkPlayer *get_network_player_smallest_global(void) {
    return &gNetworkPlayers[0];
}

u8 network_local_index_from_global(u8 globalIndex) {
    return globalIndex == 0 ? 0 : UNKNOWN_LOCAL_INDEX;
}

bool network_check_singleplayer_pause(void) {
    return ((gMenuMode != -1) || (gCameraMovementFlags & CAM_MOVE_PAUSE_SCREEN)) &&
           !gDjuiInPlayerMenu && mods_get_all_pausable();
}

u8 network_global_index_from_local(u8 localIndex) {
    return localIndex == 0 ? 0 : UNKNOWN_GLOBAL_INDEX;
}

bool network_is_server(void) {
    return true;
}

bool network_is_moderator(void) {
    return true;
}

const char *network_get_player_text_color_string(u8 localIndex) {
    static char colorString[10];
    struct NetworkPlayer *player = localIndex == 0 ? &gNetworkPlayers[0] : NULL;
    if (player == NULL) {
        return "\\#ffffff\\";
    }

    Color color = {
        (u8) (127 + player->overridePalette.parts[CAP][0] / 2),
        (u8) (127 + player->overridePalette.parts[CAP][1] / 2),
        (u8) (127 + player->overridePalette.parts[CAP][2] / 2),
    };
    snprintf(colorString, sizeof(colorString), "\\#%02x%02x%02x\\", color[0], color[1], color[2]);
    return colorString;
}

const char *network_discord_id_from_local_index(u8 localIndex) {
    return localIndex == 0 ? gNetworkPlayers[0].discordId : "0";
}

struct NetworkPlayer *get_network_player_from_level(s16 courseNum, s16 actNum, s16 levelNum) {
    struct NetworkPlayer *player = &gNetworkPlayers[0];
    if (!player->connected || !player->currLevelSyncValid) {
        return NULL;
    }
    return player->currCourseNum == courseNum && player->currActNum == actNum && player->currLevelNum == levelNum
        ? player : NULL;
}

struct NetworkPlayer *get_network_player_from_area(s16 courseNum, s16 actNum, s16 levelNum, s16 areaIndex) {
    struct NetworkPlayer *player = get_network_player_from_level(courseNum, actNum, levelNum);
    return player != NULL && player->currAreaSyncValid && player->currAreaIndex == areaIndex ? player : NULL;
}

void network_player_set_description(struct NetworkPlayer *player, const char *description, u8 r, u8 g, u8 b, u8 a) {
    if (player == NULL) {
        return;
    }
    snprintf(player->description, sizeof(player->description), "%s", description != NULL ? description : "");
    player->descriptionR = r;
    player->descriptionG = g;
    player->descriptionB = b;
    player->descriptionA = a;
}

void network_player_set_override_location(struct NetworkPlayer *player, const char *location) {
    if (player != NULL) {
        snprintf(player->overrideLocation, sizeof(player->overrideLocation), "%s", location != NULL ? location : "");
    }
}

u8 network_player_get_palette_color_channel(struct NetworkPlayer *player, enum PlayerPart part, u8 index) {
    if (player == NULL || part < 0 || part >= PLAYER_PART_MAX || index > 2) {
        return 0;
    }
    return player->palette.parts[part][index];
}

u8 network_player_get_override_palette_color_channel(struct NetworkPlayer *player, enum PlayerPart part, u8 index) {
    if (player == NULL || part < 0 || part >= PLAYER_PART_MAX || index > 2) {
        return 0;
    }
    return player->overridePalette.parts[part][index];
}

void network_player_set_override_palette_color(struct NetworkPlayer *player, enum PlayerPart part, Color color) {
    if (player == NULL || part < 0 || part >= PLAYER_PART_MAX || color == NULL) {
        return;
    }
    memcpy(player->overridePalette.parts[part], color, sizeof(Color));
}

void network_player_reset_override_palette(struct NetworkPlayer *player) {
    if (player != NULL) {
        player->overridePalette = player->palette;
    }
}

bool network_player_is_override_palette_same(struct NetworkPlayer *player) {
    return player != NULL && memcmp(&player->palette, &player->overridePalette, sizeof(player->palette)) == 0;
}

void lag_compensation_store(void) {
}

bool lag_compensation_get_local_state_ready(void) {
    return false;
}

u32 lag_compensation_get_local_state_index(void) {
    return 0;
}

struct LSTNetworkType;

void network_send_lua_sync_table(u8 toLocalIndex, u64 seq, u16 remoteIndex, u16 keyCount,
                                 struct LSTNetworkType *keys, struct LSTNetworkType *value) {
    (void) toLocalIndex;
    (void) seq;
    (void) remoteIndex;
    (void) keyCount;
    (void) keys;
    (void) value;
}

void network_send_lua_custom(bool broadcast) {
    (void) broadcast;
}

void network_send_lua_custom_bytestring(bool broadcast) {
    (void) broadcast;
}

void network_send_change_water_level(u8 index, s16 height) {
    (void) index;
    (void) height;
}

void network_send_global_popup(const char *message, int lines) {
    (void) message;
    (void) lines;
}

void network_send_save_remove_flag(s32 fileIndex, s32 courseIndex, u8 courseStarsToRemove, u32 flagsToRemove) {
    (void) fileIndex;
    (void) courseIndex;
    (void) courseStarsToRemove;
    (void) flagsToRemove;
}

void network_player_update_course_level(struct NetworkPlayer *player, s16 courseNum, s16 actNum, s16 levelNum, s16 areaIndex) {
    if (player == NULL) {
        return;
    }

    player->currCourseNum = courseNum;
    player->currActNum = actNum;
    player->currLevelNum = levelNum;
    player->currAreaIndex = areaIndex;
    player->currLevelSyncValid = true;
    player->currAreaSyncValid = true;
}

#if !defined(SM64NX_ENABLE_LUA)
static struct Object *sm64nx_obj_get_next_internal(struct Object *object, enum ObjectList objectList) {
    if (gObjectLists == NULL || object == NULL) {
        return NULL;
    }

    u32 sanityDepth = 0;
    struct Object *head = (struct Object *)&gObjectLists[objectList];
    struct Object *next = (struct Object *)object->header.next;
    while (next != head) {
        if (++sanityDepth > 10000) {
            break;
        }
        if (next->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            return next;
        }
        next = (struct Object *)next->header.next;
    }
    return NULL;
}

static struct Object *sm64nx_obj_get_first(enum ObjectList objectList) {
    if (gObjectLists == NULL || objectList < 0 || objectList >= NUM_OBJ_LISTS) {
        return NULL;
    }

    u32 sanityDepth = 0;
    struct Object *head = (struct Object *)&gObjectLists[objectList];
    struct Object *object = (struct Object *)head->header.next;
    while (object != head) {
        if (++sanityDepth > 10000) {
            break;
        }
        if (object->activeFlags != ACTIVE_FLAG_DEACTIVATED) {
            return object;
        }
        object = (struct Object *)object->header.next;
    }
    return NULL;
}

struct Object *obj_get_first_with_behavior_id(enum BehaviorId behaviorId) {
    const BehaviorScript *behavior = get_behavior_from_id(behaviorId);
    if (behavior == NULL) {
        return NULL;
    }

    enum ObjectList objectList = get_object_list_from_behavior(behavior);
    for (struct Object *object = sm64nx_obj_get_first(objectList); object != NULL;
         object = sm64nx_obj_get_next_internal(object, objectList)) {
        if (object->behavior == behavior) {
            return object;
        }
    }
    return NULL;
}

struct Object *obj_get_first_with_behavior_id_and_field_s32(enum BehaviorId behaviorId, s32 fieldIndex, s32 value) {
    if (fieldIndex < 0 || fieldIndex >= OBJECT_NUM_FIELDS) {
        return NULL;
    }

    const BehaviorScript *behavior = get_behavior_from_id(behaviorId);
    if (behavior == NULL) {
        return NULL;
    }

    enum ObjectList objectList = get_object_list_from_behavior(behavior);
    for (struct Object *object = sm64nx_obj_get_first(objectList); object != NULL;
         object = sm64nx_obj_get_next_internal(object, objectList)) {
        if (object->behavior == behavior && object->OBJECT_FIELD_S32(fieldIndex) == value) {
            return object;
        }
    }
    return NULL;
}

struct Object *obj_get_nearest_object_with_behavior_id(struct Object *source, enum BehaviorId behaviorId) {
    const BehaviorScript *behavior = get_behavior_from_id(behaviorId);
    if (source == NULL || behavior == NULL) {
        return NULL;
    }

    struct Object *closest = NULL;
    f32 closestDistance = 0x20000;
    enum ObjectList objectList = get_object_list_from_behavior(behavior);
    for (struct Object *object = sm64nx_obj_get_first(objectList); object != NULL;
         object = sm64nx_obj_get_next_internal(object, objectList)) {
        if (object->behavior != behavior) {
            continue;
        }

        f32 distance = dist_between_objects(source, object);
        if (distance < closestDistance) {
            closest = object;
            closestDistance = distance;
        }
    }
    return closest;
}

struct Object *obj_get_next_with_same_behavior_id(struct Object *object) {
    if (object == NULL) {
        return NULL;
    }

    enum ObjectList objectList = get_object_list_from_behavior(object->behavior);
    for (struct Object *next = sm64nx_obj_get_next_internal(object, objectList); next != NULL;
         next = sm64nx_obj_get_next_internal(next, objectList)) {
        if (next->behavior == object->behavior) {
            return next;
        }
    }
    return NULL;
}

u32 gfx_get_length_no_sentinel(const Gfx *gfx) {
    if (gfx == NULL) {
        return 0;
    }

    for (u32 i = 0;; ++i) {
        u32 op = GFX_OP(gfx + i);
        if (op == G_DL && C0(gfx + i, 16, 1) == G_DL_NOPUSH) {
            return i + 1;
        }
        if (op == G_ENDDL) {
            return i + 1;
        }
    }
}
#endif
