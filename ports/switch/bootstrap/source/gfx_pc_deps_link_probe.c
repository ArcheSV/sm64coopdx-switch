#include "types.h"
#include "engine/lighting_engine.h"
#include "pc/debug_context.h"

#include <string.h>

f32 gProjectionMaxNearValue = 5.0f;
s16 gProjectionVanillaNearValue = 100;
s16 gProjectionVanillaFarValue = 1000;
Color gLEAmbientColor = { 127, 127, 127 };

void mtxf_mul(Mat4 dest, Mat4 a, Mat4 b) {
    Mat4 tmp;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            tmp[i][j] = a[i][0] * b[0][j] +
                        a[i][1] * b[1][j] +
                        a[i][2] * b[2][j] +
                        a[i][3] * b[3][j];
        }
    }
    memcpy(dest, tmp, sizeof(tmp));
}

s32 absi(s32 x) {
    return x < 0 ? -x : x;
}

s32 dynos_tex_import(void** output, void* ptr, s32 tile, void* grapi,
                     void** hashmap, void* pool, s32* poolpos, s32 poolsize) {
    (void)output;
    (void)ptr;
    (void)tile;
    (void)grapi;
    (void)hashmap;
    (void)pool;
    (void)poolpos;
    (void)poolsize;
    return 0;
}

bool le_is_enabled(void) {
    return false;
}

enum LEMode le_get_mode(void) {
    return LE_MODE_AFFECT_ALL_SHADED_AND_COLORED;
}

void le_calculate_vertex_lighting(const Vtx_t* v, Vec3f pos, Color out) {
    (void)v;
    (void)pos;
    out[0] = gLEAmbientColor[0];
    out[1] = gLEAmbientColor[1];
    out[2] = gLEAmbientColor[2];
}

void le_calculate_lighting_color(Vec3f pos, Color out, f32 lightIntensityScalar) {
    (void)pos;
    (void)lightIntensityScalar;
    out[0] = gLEAmbientColor[0];
    out[1] = gLEAmbientColor[1];
    out[2] = gLEAmbientColor[2];
}

void le_calculate_lighting_color_with_normal(Vec3f pos, Vec3f normal, Color out, f32 lightIntensityScalar) {
    (void)pos;
    (void)normal;
    (void)lightIntensityScalar;
    out[0] = gLEAmbientColor[0];
    out[1] = gLEAmbientColor[1];
    out[2] = gLEAmbientColor[2];
}

void debug_context_begin(enum DebugContext ctx) {
    (void)ctx;
}

void debug_context_end(enum DebugContext ctx) {
    (void)ctx;
}
