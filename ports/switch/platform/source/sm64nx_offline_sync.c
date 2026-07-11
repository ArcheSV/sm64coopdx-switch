#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "game/object_list_processor.h"
#include "game/mario.h"
#include "object_fields.h"
#include "pc/network/sync_object.h"

#if !defined(SM64NX_ENABLE_NETWORK)

typedef struct Sm64NxSyncEntry {
    struct SyncObject sync;
    struct Sm64NxSyncEntry* next;
} Sm64NxSyncEntry;

static Sm64NxSyncEntry* sSyncObjects;
static Sm64NxSyncEntry* sSyncIterator;
static u32 sNextSyncId = 1;

static Sm64NxSyncEntry* sm64nx_sync_find(u32 sync_id, Sm64NxSyncEntry** previous) {
    Sm64NxSyncEntry* prev = NULL;
    for (Sm64NxSyncEntry* entry = sSyncObjects; entry != NULL; entry = entry->next) {
        if (entry->sync.id == sync_id) {
            if (previous != NULL) *previous = prev;
            return entry;
        }
        prev = entry;
    }
    if (previous != NULL) *previous = NULL;
    return NULL;
}

static u32 sm64nx_sync_next_id(void) {
    for (u32 attempts = 0; attempts < UINT32_MAX - 1; ++attempts) {
        const u32 candidate = sNextSyncId++;
        if (sNextSyncId == 0) sNextSyncId = 1;
        if (candidate != 0 && sm64nx_sync_find(candidate, NULL) == NULL) return candidate;
    }
    return 0;
}

void sync_objects_init_system(void) {
    sync_objects_clear();
}

void sync_objects_update(void) {
}

void sync_objects_clear(void) {
    Sm64NxSyncEntry* entry = sSyncObjects;
    while (entry != NULL) {
        Sm64NxSyncEntry* next = entry->next;
        if (entry->sync.o != NULL) {
            entry->sync.o->coopFlags &= ~COOP_OBJ_FLAG_INITIALIZED;
            entry->sync.o->oSyncID = 0;
        }
        free(entry);
        entry = next;
    }
    sSyncObjects = NULL;
    sSyncIterator = NULL;
    sNextSyncId = 1;
}

void sync_object_forget(u32 sync_id) {
    Sm64NxSyncEntry* previous = NULL;
    Sm64NxSyncEntry* entry = sm64nx_sync_find(sync_id, &previous);
    if (entry == NULL) return;
    if (entry->sync.on_forget != NULL) entry->sync.on_forget();
    if (entry->sync.o != NULL) {
        entry->sync.o->coopFlags &= ~COOP_OBJ_FLAG_INITIALIZED;
        entry->sync.o->oSyncID = 0;
    }
    if (previous != NULL) previous->next = entry->next;
    else sSyncObjects = entry->next;
    if (sSyncIterator == entry) sSyncIterator = entry->next;
    free(entry);
}

void sync_object_forget_last_reliable_packet(u32 sync_id) {
    struct SyncObject* sync = sync_object_get(sync_id);
    if (sync != NULL) sync->lastReliablePacket.error = true;
}

bool sync_object_set_id(struct Object* object) {
    if (object == NULL || (object->coopFlags & COOP_OBJ_FLAG_NON_SYNC)) return false;

    u32 sync_id = object->oSyncID;
    Sm64NxSyncEntry* entry = sync_id != 0 ? sm64nx_sync_find(sync_id, NULL) : NULL;
    if (entry != NULL && entry->sync.o != object) {
        sync_id = 0;
        entry = NULL;
    }
    if (sync_id == 0) sync_id = sm64nx_sync_next_id();
    if (sync_id == 0) return false;

    if (entry == NULL) {
        entry = calloc(1, sizeof(*entry));
        if (entry == NULL) return false;
        entry->next = sSyncObjects;
        sSyncObjects = entry;
        entry->sync.extendedModelId = 0xFFFF;
    }

    entry->sync.id = sync_id;
    entry->sync.o = object;
    entry->sync.behavior = (void*)object->behavior;
    entry->sync.ctx = object->ctx;
    entry->sync.owned = true;
    object->oSyncID = sync_id;
    return true;
}

struct SyncObject* sync_object_init(struct Object* object, float max_sync_distance) {
    if (object == NULL || (object->coopFlags & COOP_OBJ_FLAG_NON_SYNC)) return NULL;
    if (!sync_object_set_id(object)) return NULL;

    struct SyncObject* sync = sync_object_get(object->oSyncID);
    if (sync == NULL) return NULL;
    if (object->coopFlags & COOP_OBJ_FLAG_INITIALIZED) return sync;

    const u16 extended_model_id = sync->extendedModelId;
    memset(sync, 0, sizeof(*sync));
    sync->id = object->oSyncID;
    sync->o = object;
    sync->behavior = (void*)object->behavior;
    sync->ctx = object->ctx;
    sync->owned = true;
    sync->maxSyncDistance = max_sync_distance;
    sync->hasStandardFields = max_sync_distance >= 0.0f;
    sync->syncDeathEvent = true;
    sync->rememberLastReliablePacket = true;
    sync->minUpdateRate = 0.33f;
    sync->extendedModelId = extended_model_id;
    sync->randomSeed = (u16)(object->oSyncID * 7951U);
    sync->lastReliablePacket.error = true;
    object->coopFlags |= COOP_OBJ_FLAG_INITIALIZED;
    return sync;
}

void sync_object_init_field_with_size(struct Object* object, void* field, u8 size_bytes) {
    if (object == NULL || field == NULL || size_bytes == 0) return;
    struct SyncObject* sync = sync_object_get(object->oSyncID);
    if (sync == NULL || sync->extraFieldCount >= MAX_SYNC_OBJECT_FIELDS) return;
    const u32 index = sync->extraFieldCount++;
    sync->extraFields[index] = field;
    sync->extraFieldsSizeBytes[index] = size_bytes;
}

struct SyncObject* sync_object_get(u32 sync_id) {
    Sm64NxSyncEntry* entry = sync_id != 0 ? sm64nx_sync_find(sync_id, NULL) : NULL;
    return entry != NULL ? &entry->sync : NULL;
}

struct SyncObject* sync_object_get_first(void) {
    sSyncIterator = sSyncObjects;
    return sSyncIterator != NULL ? &sSyncIterator->sync : NULL;
}

struct SyncObject* sync_object_get_next(void) {
    if (sSyncIterator != NULL) sSyncIterator = sSyncIterator->next;
    return sSyncIterator != NULL ? &sSyncIterator->sync : NULL;
}

struct Object* sync_object_get_object(u32 sync_id) {
    struct SyncObject* sync = sync_object_get(sync_id);
    return sync != NULL ? sync->o : NULL;
}

bool sync_object_is_initialized(u32 sync_id) {
    struct SyncObject* sync = sync_object_get(sync_id);
    return sync != NULL && sync->o != NULL && (sync->o->coopFlags & COOP_OBJ_FLAG_INITIALIZED);
}

bool sync_object_is_owned_locally(u32 sync_id) {
    struct SyncObject* sync = sync_object_get(sync_id);
    return sync != NULL && sync->owned;
}

struct Packet* sync_object_get_last_reliable_packet(u32 sync_id) {
    struct SyncObject* sync = sync_object_get(sync_id);
    return sync != NULL ? &sync->lastReliablePacket : NULL;
}

void sync_object_override_object(u32 sync_id, struct Object* object) {
    struct SyncObject* sync = sync_object_get(sync_id);
    if (sync != NULL) sync->o = object;
}

float player_distance(struct MarioState* mario_state, struct Object* object) {
    if (mario_state == NULL || mario_state->marioObj == NULL || object == NULL) return 0.0f;
    const float dx = mario_state->marioObj->header.gfx.pos[0] - object->oPosX;
    const float dy = mario_state->marioObj->header.gfx.pos[1] - object->oPosY;
    const float dz = mario_state->marioObj->header.gfx.pos[2] - object->oPosZ;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

bool sync_object_should_own(u32 sync_id) {
    return sync_object_get(sync_id) != NULL;
}

#endif
