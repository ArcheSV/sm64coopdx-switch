#include <stdbool.h>
#include <stddef.h>

#include "data/dynos.c.h"
#include "engine/geo_layout.h"
#include "engine/graph_node.h"
#include "game/memory.h"
#include "model_ids.h"
#include "pc/lua/utils/smlua_model_utils.h"

#define SM64NX_MODEL_CAPACITY 4096
#define SM64NX_MODEL_OVERRIDE_CAPACITY 256

struct Sm64NxModelEntry {
    u32 id;
    void *asset;
    struct GraphNode *node;
    enum ModelPool pool;
};

struct Sm64NxModelOverride {
    u32 source;
    u32 target;
};

static struct DynamicPool *sModelPools[MODEL_POOL_MAX];
static struct Sm64NxModelEntry sModels[SM64NX_MODEL_CAPACITY];
static struct Sm64NxModelOverride sOverrides[SM64NX_MODEL_OVERRIDE_CAPACITY];
static u32 sModelCount;
static u32 sOverrideCount;

static u32 sm64nx_model_resolve_id(u32 id) {
    for (u32 depth = 0; depth < SM64NX_MODEL_OVERRIDE_CAPACITY; ++depth) {
        bool found = false;
        for (u32 i = 0; i < sOverrideCount; ++i) {
            if (sOverrides[i].source == id) {
                id = sOverrides[i].target;
                found = true;
                break;
            }
        }
        if (!found) {
            break;
        }
    }
    return id;
}

static struct Sm64NxModelEntry *sm64nx_model_find_id(u32 id) {
    for (u32 i = sModelCount; i > 0; --i) {
        struct Sm64NxModelEntry *entry = &sModels[i - 1];
        if (entry->id == id) {
            return entry;
        }
    }
    return NULL;
}

static bool sm64nx_model_can_reuse(enum ModelPool requested, enum ModelPool existing) {
    if (existing == MODEL_POOL_PERMANENT) {
        return true;
    }
    if (requested == MODEL_POOL_SESSION) {
        return existing == MODEL_POOL_SESSION || existing == MODEL_POOL_LEVEL;
    }
    return requested == existing;
}

static struct Sm64NxModelEntry *sm64nx_model_find_asset(enum ModelPool pool, void *asset) {
    for (u32 i = sModelCount; i > 0; --i) {
        struct Sm64NxModelEntry *entry = &sModels[i - 1];
        if (entry->asset == asset && sm64nx_model_can_reuse(pool, entry->pool)) {
            return entry;
        }
    }
    return NULL;
}

static bool sm64nx_model_id_in_use(u32 id) {
    return sm64nx_model_find_id(id) != NULL;
}

static u32 sm64nx_model_find_free_id(bool permanent) {
    u32 id = permanent ? 9999 : VANILLA_ID_END + 1;
    const s32 direction = permanent ? -1 : 1;

    while (id != 0 && !sm64nx_model_id_in_use(id)) {
        return id;
    }

    while (id != 0) {
        id = (u32)((s32)id + direction);
        if (id != 0 && !sm64nx_model_id_in_use(id)) {
            return id;
        }
    }

    return MODEL_ERROR_MODEL;
}

static void sm64nx_model_add_override(u32 source, u32 target) {
    for (u32 i = 0; i < sOverrideCount; ++i) {
        if (sOverrides[i].source == source) {
            sOverrides[i].target = target;
            return;
        }
    }

    if (sOverrideCount < SM64NX_MODEL_OVERRIDE_CAPACITY) {
        sOverrides[sOverrideCount++] = (struct Sm64NxModelOverride) {
            .source = source,
            .target = target,
        };
    }
}

static struct GraphNode *sm64nx_model_record(u32 *id, enum ModelPool pool, void *asset, struct GraphNode *node) {
    if (node == NULL || sModelCount >= SM64NX_MODEL_CAPACITY) {
        return NULL;
    }

    if (*id == 0) {
        *id = sm64nx_model_find_free_id(pool == MODEL_POOL_PERMANENT);
    }

    sModels[sModelCount++] = (struct Sm64NxModelEntry) {
        .id = *id,
        .asset = asset,
        .node = node,
        .pool = pool,
    };
    smlua_model_util_register_model_id(*id, asset);
    return node;
}

struct GraphNode *dynos_model_load_geo(u32 *id, enum ModelPool pool, void *asset, bool deduplicate) {
    if (id == NULL || asset == NULL || pool >= MODEL_POOL_MAX) {
        return NULL;
    }

    if (deduplicate) {
        struct Sm64NxModelEntry *existing = sm64nx_model_find_asset(pool, asset);
        if (existing != NULL && (pool != MODEL_POOL_PERMANENT || *id == 0 || *id == existing->id)) {
            if (pool != MODEL_POOL_PERMANENT && *id != 0 && *id != existing->id) {
                sm64nx_model_add_override(*id, existing->id);
            }
            *id = existing->id;
            return existing->node;
        }
    }

    if (sModelPools[pool] == NULL) {
        sModelPools[pool] = dynamic_pool_init();
    }
    if (sModelPools[pool] == NULL) {
        return NULL;
    }

    return sm64nx_model_record(id, pool, asset, process_geo_layout(sModelPools[pool], asset));
}

struct GraphNode *dynos_model_load_dl(u32 *id, enum ModelPool pool, u8 layer, void *asset) {
    if (id == NULL || asset == NULL || pool >= MODEL_POOL_MAX) {
        return NULL;
    }

    struct Sm64NxModelEntry *existing = sm64nx_model_find_asset(pool, asset);
    if (existing != NULL && (pool != MODEL_POOL_PERMANENT || *id == 0 || *id == existing->id)) {
        if (pool != MODEL_POOL_PERMANENT && *id != 0 && *id != existing->id) {
            sm64nx_model_add_override(*id, existing->id);
        }
        *id = existing->id;
        return existing->node;
    }

    if (sModelPools[pool] == NULL) {
        sModelPools[pool] = dynamic_pool_init();
    }
    if (sModelPools[pool] == NULL) {
        return NULL;
    }

    return sm64nx_model_record(id, pool, asset,
        (struct GraphNode *)init_graph_node_display_list(sModelPools[pool], NULL, layer, asset));
}

struct GraphNode *dynos_model_store_geo(u32 *id, enum ModelPool pool, void *asset, struct GraphNode *node) {
    if (id == NULL || node == NULL || pool >= MODEL_POOL_MAX) {
        return NULL;
    }
    return sm64nx_model_record(id, pool, asset, node);
}

struct GraphNode *dynos_model_get_geo(u32 id) {
    if (id == 0) {
        return NULL;
    }

    struct Sm64NxModelEntry *entry = sm64nx_model_find_id(sm64nx_model_resolve_id(id));
    return entry != NULL ? entry->node : NULL;
}

void dynos_model_overwrite_slot(u32 source, u32 target) {
    sm64nx_model_add_override(source, target);
}

u32 dynos_model_get_id_from_asset(void *asset) {
    if (asset == NULL) {
        return MODEL_NONE;
    }

    u32 result = MODEL_ERROR_MODEL;
    for (u32 i = 0; i < sModelCount; ++i) {
        if (sModels[i].asset == asset) {
            u32 id = sm64nx_model_resolve_id(sModels[i].id);
            if (result == MODEL_ERROR_MODEL || id < result) {
                result = id;
            }
        }
    }
    return result;
}

u32 dynos_model_get_id_from_graph_node(struct GraphNode *node) {
    for (u32 i = 0; i < sModelCount; ++i) {
        if (sModels[i].node == node) {
            return sm64nx_model_resolve_id(sModels[i].id);
        }
    }
    return MODEL_ERROR_MODEL;
}

void dynos_model_clear_pool(enum ModelPool pool) {
    if (pool >= MODEL_POOL_MAX) {
        return;
    }

    if (sModelPools[pool] != NULL) {
        dynamic_pool_free_pool(sModelPools[pool]);
        sModelPools[pool] = NULL;
    }

    u32 destination = 0;
    for (u32 i = 0; i < sModelCount; ++i) {
        if (sModels[i].pool != pool) {
            sModels[destination++] = sModels[i];
        }
    }
    sModelCount = destination;

    if (pool == MODEL_POOL_LEVEL) {
        sOverrideCount = 0;
    }
}

Gfx *dynos_gfx_get_writable_display_list(Gfx *gfx) {
    return gfx;
}

void dynos_gfx_swap_animations(void *ptr) {
    (void)ptr;
}

void dynos_actor_override(struct Object *obj, void **sharedChild) {
    (void)obj;
    (void)sharedChild;
}

void *dynos_swap_cmd(void *cmd) {
    return cmd;
}
