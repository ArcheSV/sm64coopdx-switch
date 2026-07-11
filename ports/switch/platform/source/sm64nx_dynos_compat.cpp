#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

extern "C" {
#include "include/types.h"
#include "engine/behavior_script.h"
#include "game/moving_texture.h"
typedef struct lua_State lua_State;
}

const struct TextureInfo *DynOS_Builtin_Tex_GetInfoFromName(const char *name);
const struct TextureInfo *DynOS_Builtin_Tex_GetInfoFromData(const Texture *data);

extern "C" Gfx *gfx_allocate_internal(Gfx *gfx, u32 length);
extern "C" Vtx *vtx_allocate_internal(Vtx *vtx, u32 count);

enum Sm64nxModDataError {
    SM64NX_MOD_DATA_ERROR_NONE = 0,
    SM64NX_MOD_DATA_ERROR_NAME_IS_NULL,
    SM64NX_MOD_DATA_ERROR_NAME_IS_EMPTY,
    SM64NX_MOD_DATA_ERROR_NAME_NOT_FOUND,
    SM64NX_MOD_DATA_ERROR_POINTER_IS_NULL,
    SM64NX_MOD_DATA_ERROR_POINTER_NOT_FOUND,
    SM64NX_MOD_DATA_ERROR_SIZE_IS_ZERO,
    SM64NX_MOD_DATA_ERROR_SIZE_IS_ABOVE_MAX,
    SM64NX_MOD_DATA_ERROR_ALREADY_EXISTS,
    SM64NX_MOD_DATA_ERROR_POOL_IS_FULL,
};

template <typename T>
struct Sm64nxNamedBuffer {
    char *name;
    T *data;
    u32 size;
    bool active;
};

static constexpr size_t SM64NX_MOD_DATA_POOL_SIZE = 64;
static constexpr u32 SM64NX_GFX_MAX_LENGTH = 0x800;
static constexpr u32 SM64NX_VTX_MAX_COUNT = 0x1000;
static Sm64nxNamedBuffer<Gfx> sGfxBuffers[SM64NX_MOD_DATA_POOL_SIZE] = {};
static Sm64nxNamedBuffer<Vtx> sVtxBuffers[SM64NX_MOD_DATA_POOL_SIZE] = {};
static u32 sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;

template <typename T, size_t N>
static Sm64nxNamedBuffer<T> *sm64nx_find_buffer_by_name(Sm64nxNamedBuffer<T> (&buffers)[N], const char *name) {
    if (name == nullptr) {
        return nullptr;
    }
    for (auto &entry : buffers) {
        if (entry.active && entry.name != nullptr && std::strcmp(entry.name, name) == 0) {
            return &entry;
        }
    }
    return nullptr;
}

template <typename T, size_t N>
static Sm64nxNamedBuffer<T> *sm64nx_find_buffer_by_pointer(Sm64nxNamedBuffer<T> (&buffers)[N], T *data) {
    if (data == nullptr) {
        return nullptr;
    }
    for (auto &entry : buffers) {
        if (entry.active && entry.data == data) {
            return &entry;
        }
    }
    return nullptr;
}

template <typename T, size_t N>
static T *sm64nx_create_buffer(Sm64nxNamedBuffer<T> (&buffers)[N], const char *name, u32 size,
                               u32 maximum, T *(*allocator)(T *, u32)) {
    sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;
    if (name == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_NAME_IS_NULL;
        return nullptr;
    }
    if (*name == '\0') {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_NAME_IS_EMPTY;
        return nullptr;
    }
    if (size == 0) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_SIZE_IS_ZERO;
        return nullptr;
    }
    if (size > maximum) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_SIZE_IS_ABOVE_MAX;
        return nullptr;
    }
    if (sm64nx_find_buffer_by_name(buffers, name) != nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_ALREADY_EXISTS;
        return nullptr;
    }

    Sm64nxNamedBuffer<T> *available = nullptr;
    for (auto &entry : buffers) {
        if (!entry.active) {
            available = &entry;
            break;
        }
    }
    if (available == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_POOL_IS_FULL;
        return nullptr;
    }

    if (available->data == nullptr) {
        available->data = allocator(nullptr, maximum);
        if (available->data == nullptr) {
            sModDataLastError = SM64NX_MOD_DATA_ERROR_POOL_IS_FULL;
            return nullptr;
        }
    }
    char *storedName = static_cast<char *>(std::malloc(std::strlen(name) + 1));
    if (storedName == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_POOL_IS_FULL;
        return nullptr;
    }
    std::strcpy(storedName, name);
    std::free(available->name);
    available->name = storedName;
    available->size = size;
    available->active = true;
    allocator(available->data, size);
    return available->data;
}

template <typename T, size_t N>
static bool sm64nx_resize_buffer(Sm64nxNamedBuffer<T> (&buffers)[N], T *data, u32 newSize,
                                 u32 maximum, T *(*allocator)(T *, u32)) {
    sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;
    if (data == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_POINTER_IS_NULL;
        return false;
    }
    if (newSize == 0) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_SIZE_IS_ZERO;
        return false;
    }
    if (newSize > maximum) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_SIZE_IS_ABOVE_MAX;
        return false;
    }
    Sm64nxNamedBuffer<T> *entry = sm64nx_find_buffer_by_pointer(buffers, data);
    if (entry == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_POINTER_NOT_FOUND;
        return false;
    }

    if (newSize < entry->size) {
        allocator(entry->data + newSize, 0);
    } else if (newSize > entry->size) {
        allocator(entry->data + entry->size, newSize - entry->size);
    }
    entry->size = newSize;
    return true;
}

template <typename T, size_t N>
static bool sm64nx_delete_buffer(Sm64nxNamedBuffer<T> (&buffers)[N], T *data) {
    sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;
    if (data == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_POINTER_IS_NULL;
        return false;
    }
    Sm64nxNamedBuffer<T> *entry = sm64nx_find_buffer_by_pointer(buffers, data);
    if (entry == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_POINTER_NOT_FOUND;
        return false;
    }
    std::free(entry->name);
    entry->name = nullptr;
    entry->size = 0;
    entry->active = false;
    return true;
}

template <typename T, size_t N>
static void sm64nx_delete_all_buffers(Sm64nxNamedBuffer<T> (&buffers)[N]) {
    for (auto &entry : buffers) {
        if (entry.active) {
            std::free(entry.name);
            entry.name = nullptr;
            entry.size = 0;
            entry.active = false;
        }
    }
    sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;
}

static u8 sm64nx_expand_4(u8 value) {
    return (u8) ((value << 4) | value);
}

static u8 sm64nx_expand_5(u8 value) {
    return (u8) ((value << 3) | (value >> 2));
}

extern "C" {

char gLastRemoteBhv[256] = {};

void dynos_generate_mod_pack(char *modPath) {
    (void) modPath;
}

void dynos_behavior_hook_all_custom_behaviors(void) {
}

void dynos_mod_shutdown(void) {
}

void dynos_actor_register_modified_graph_node(struct GraphNode *node) {
    (void) node;
}

void dynos_add_scroll_target(u32 index, const char *name, u32 offset, u32 size) {
    (void) index;
    (void) name;
    (void) offset;
    (void) size;
}

LevelScript *dynos_get_level_script(const char *scriptEntryName) {
    (void) scriptEntryName;
    return nullptr;
}

Gfx *dynos_gfx_get(const char *name, u32 *outLength) {
    if (outLength != nullptr) {
        *outLength = 0;
    }
    sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;
    if (name == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_NAME_IS_NULL;
        return nullptr;
    }
    Sm64nxNamedBuffer<Gfx> *entry = sm64nx_find_buffer_by_name(sGfxBuffers, name);
    if (entry == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_NAME_NOT_FOUND;
        return nullptr;
    }
    if (outLength != nullptr) {
        *outLength = entry->size;
    }
    return entry->data;
}

const char *dynos_gfx_get_name(Gfx *gfx) {
    sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;
    Sm64nxNamedBuffer<Gfx> *entry = sm64nx_find_buffer_by_pointer(sGfxBuffers, gfx);
    if (entry == nullptr) {
        sModDataLastError = gfx == nullptr ? SM64NX_MOD_DATA_ERROR_POINTER_IS_NULL
                                          : SM64NX_MOD_DATA_ERROR_POINTER_NOT_FOUND;
        return nullptr;
    }
    return entry->name;
}

Gfx *dynos_gfx_create(const char *name, u32 length) {
    return sm64nx_create_buffer(sGfxBuffers, name, length, SM64NX_GFX_MAX_LENGTH, gfx_allocate_internal);
}

bool dynos_gfx_resize(Gfx *gfx, u32 newLength) {
    return sm64nx_resize_buffer(sGfxBuffers, gfx, newLength, SM64NX_GFX_MAX_LENGTH, gfx_allocate_internal);
}

bool dynos_gfx_delete(Gfx *gfx) {
    return sm64nx_delete_buffer(sGfxBuffers, gfx);
}

void dynos_gfx_delete_all(void) {
    sm64nx_delete_all_buffers(sGfxBuffers);
}

Vtx *dynos_vtx_get(const char *name, u32 *outCount) {
    if (outCount != nullptr) {
        *outCount = 0;
    }
    sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;
    if (name == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_NAME_IS_NULL;
        return nullptr;
    }
    Sm64nxNamedBuffer<Vtx> *entry = sm64nx_find_buffer_by_name(sVtxBuffers, name);
    if (entry == nullptr) {
        sModDataLastError = SM64NX_MOD_DATA_ERROR_NAME_NOT_FOUND;
        return nullptr;
    }
    if (outCount != nullptr) {
        *outCount = entry->size;
    }
    return entry->data;
}

const char *dynos_vtx_get_name(Vtx *vtx) {
    sModDataLastError = SM64NX_MOD_DATA_ERROR_NONE;
    Sm64nxNamedBuffer<Vtx> *entry = sm64nx_find_buffer_by_pointer(sVtxBuffers, vtx);
    if (entry == nullptr) {
        sModDataLastError = vtx == nullptr ? SM64NX_MOD_DATA_ERROR_POINTER_IS_NULL
                                          : SM64NX_MOD_DATA_ERROR_POINTER_NOT_FOUND;
        return nullptr;
    }
    return entry->name;
}

Vtx *dynos_vtx_create(const char *name, u32 count) {
    return sm64nx_create_buffer(sVtxBuffers, name, count, SM64NX_VTX_MAX_COUNT, vtx_allocate_internal);
}

bool dynos_vtx_resize(Vtx *vtx, u32 newCount) {
    return sm64nx_resize_buffer(sVtxBuffers, vtx, newCount, SM64NX_VTX_MAX_COUNT, vtx_allocate_internal);
}

bool dynos_vtx_delete(Vtx *vtx) {
    return sm64nx_delete_buffer(sVtxBuffers, vtx);
}

void dynos_vtx_delete_all(void) {
    sm64nx_delete_all_buffers(sVtxBuffers);
}

u32 dynos_mod_data_get_last_error(void) {
    return sModDataLastError;
}

u64 dynos_level_cmd_get(void *cmd, u64 offset) {
    (void) cmd;
    (void) offset;
    return 0;
}

void dynos_level_parse_script(const void *script, s32 (*preprocess)(u8, void *)) {
    (void) script;
    (void) preprocess;
}

void *dynos_level_get_script(s32 level) {
    (void) level;
    return nullptr;
}

s32 dynos_level_get_mod_index(s32 level) {
    (void) level;
    return -1;
}

Collision *dynos_level_get_collision(u32 level, u16 area) {
    (void) level;
    (void) area;
    return nullptr;
}

Trajectory *dynos_level_get_trajectory(const char *name) {
    (void) name;
    return nullptr;
}

void dynos_movtexqc_register(const char *name, s16 level, s16 area, s16 type) {
    (void) name;
    (void) level;
    (void) area;
    (void) type;
}

bool dynos_texture_get(const char *name, struct TextureInfo *outTextureInfo) {
    if (name == nullptr || outTextureInfo == nullptr) {
        return false;
    }
    const struct TextureInfo *info = DynOS_Builtin_Tex_GetInfoFromName(name);
    if (info == nullptr) {
        return false;
    }
    *outTextureInfo = *info;
    return true;
}

bool dynos_texture_get_from_data(const Texture *texture, struct TextureInfo *outTextureInfo) {
    if (texture == nullptr || outTextureInfo == nullptr) {
        return false;
    }
    const struct TextureInfo *info = DynOS_Builtin_Tex_GetInfoFromData(texture);
    if (info == nullptr) {
        return false;
    }
    *outTextureInfo = *info;
    return true;
}

void dynos_texture_override_set(const char *name, struct TextureInfo *overrideTextureInfo) {
    (void) name;
    (void) overrideTextureInfo;
}

void dynos_texture_override_reset(const char *name) {
    (void) name;
}

u8 *dynos_texture_convert_to_rgba32(const Texture *texture, u32 width, u32 height, u8 format, u8 size) {
    if (texture == nullptr || width == 0 || height == 0 ||
        width > std::numeric_limits<size_t>::max() / height ||
        (size_t) width * height > std::numeric_limits<size_t>::max() / 4) {
        return nullptr;
    }

    const size_t pixelCount = (size_t) width * height;
    u8 *output = static_cast<u8 *>(std::malloc(pixelCount * 4));
    if (output == nullptr) {
        return nullptr;
    }
    const u8 *source = reinterpret_cast<const u8 *>(texture);

    for (size_t i = 0; i < pixelCount; ++i) {
        u8 r = 0;
        u8 g = 0;
        u8 b = 0;
        u8 a = 0xff;

        if (format == G_IM_FMT_RGBA && size == G_IM_SIZ_32b) {
            r = source[i * 4 + 0];
            g = source[i * 4 + 1];
            b = source[i * 4 + 2];
            a = source[i * 4 + 3];
        } else if (format == G_IM_FMT_RGBA && size == G_IM_SIZ_16b) {
            const u16 value = (u16) ((source[i * 2] << 8) | source[i * 2 + 1]);
            r = sm64nx_expand_5((u8) ((value >> 11) & 0x1f));
            g = sm64nx_expand_5((u8) ((value >> 6) & 0x1f));
            b = sm64nx_expand_5((u8) ((value >> 1) & 0x1f));
            a = (value & 1) != 0 ? 0xff : 0;
        } else if (format == G_IM_FMT_IA && size == G_IM_SIZ_16b) {
            r = g = b = source[i * 2];
            a = source[i * 2 + 1];
        } else if (format == G_IM_FMT_IA && size == G_IM_SIZ_8b) {
            r = g = b = sm64nx_expand_4((u8) (source[i] >> 4));
            a = sm64nx_expand_4((u8) (source[i] & 0xf));
        } else if (format == G_IM_FMT_IA && size == G_IM_SIZ_4b) {
            const u8 value = (i & 1) == 0 ? (u8) (source[i / 2] >> 4) : (u8) (source[i / 2] & 0xf);
            const u8 intensity = (u8) ((value >> 1) & 0x7);
            r = g = b = (u8) ((intensity << 5) | (intensity << 2) | (intensity >> 1));
            a = (value & 1) != 0 ? 0xff : 0;
        } else if (format == G_IM_FMT_I && size == G_IM_SIZ_8b) {
            r = g = b = source[i];
        } else if (format == G_IM_FMT_I && size == G_IM_SIZ_4b) {
            const u8 value = (i & 1) == 0 ? (u8) (source[i / 2] >> 4) : (u8) (source[i / 2] & 0xf);
            r = g = b = sm64nx_expand_4(value);
        } else {
            std::free(output);
            return nullptr;
        }

        output[i * 4 + 0] = r;
        output[i * 4 + 1] = g;
        output[i * 4 + 2] = b;
        output[i * 4 + 3] = a;
    }
    return output;
}

bool dynos_smlua_parse_gfx_command(lua_State *state, Gfx *gfx, const char *command,
                                   bool hasSpecifiers, char *errorMessage, u32 errorSize) {
    (void) state;
    (void) gfx;
    (void) command;
    (void) hasSpecifiers;
    if (errorMessage != nullptr && errorSize > 0) {
        std::snprintf(errorMessage, errorSize, "%s", "DynOS display-list commands are unavailable on Switch");
    }
    return false;
}

bool dynos_warp_to_warpnode(s32 level, s32 area, s32 act, s32 warpId) {
    (void) level;
    (void) area;
    (void) act;
    (void) warpId;
    return false;
}

bool dynos_warp_to_level(s32 level, s32 area, s32 act) {
    (void) level;
    (void) area;
    (void) act;
    return false;
}

bool dynos_warp_restart_level(void) {
    return false;
}

bool dynos_warp_exit_level(s32 delay) {
    (void) delay;
    return false;
}

bool dynos_warp_to_castle(s32 level) {
    (void) level;
    return false;
}

}
