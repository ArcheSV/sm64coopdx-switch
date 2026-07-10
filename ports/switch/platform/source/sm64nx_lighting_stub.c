#include "engine/lighting_engine.h"

Color gLEAmbientColor = { 127, 127, 127 };

static bool sEnabled;
static enum LEMode sMode = LE_MODE_AFFECT_ALL_SHADED_AND_COLORED;

bool le_is_enabled(void) { return sEnabled; }
void le_set_mode(enum LEMode mode) { sMode = mode; }
enum LEMode le_get_mode(void) { return sMode; }
void le_set_tone_mapping(enum LEToneMapping toneMapping) { (void)toneMapping; }
void le_get_ambient_color(Color out) { out[0] = gLEAmbientColor[0]; out[1] = gLEAmbientColor[1]; out[2] = gLEAmbientColor[2]; }
void le_set_ambient_color(u8 r, u8 g, u8 b) { gLEAmbientColor[0] = r; gLEAmbientColor[1] = g; gLEAmbientColor[2] = b; sEnabled = true; }
void le_set_max_lights_per_vertex(u8 count) { (void)count; }
void le_set_enabled(bool value) { sEnabled = value; }
void le_calculate_vertex_lighting(const Vtx_t *v, Vec3f pos, Color out) {
    (void)v;
    (void)pos;
    le_get_ambient_color(out);
}
void le_calculate_lighting_color(Vec3f pos, Color out, f32 intensity) {
    (void)pos;
    (void)intensity;
    le_get_ambient_color(out);
}
void le_calculate_lighting_color_with_normal(Vec3f pos, Vec3f normal, Color out, f32 intensity) {
    (void)pos;
    (void)normal;
    (void)intensity;
    le_get_ambient_color(out);
}
void le_calculate_lighting_dir(Vec3f pos, Vec3f out) {
    (void)pos;
    out[0] = 0.0f;
    out[1] = 1.0f;
    out[2] = 0.0f;
}
s16 le_add_light(f32 x, f32 y, f32 z, u8 r, u8 g, u8 b, f32 radius, f32 intensity) {
    (void)x; (void)y; (void)z; (void)r; (void)g; (void)b; (void)radius; (void)intensity;
    return -1;
}
void le_remove_light(s16 id) { (void)id; }
s16 le_get_light_count(void) { return 0; }
bool le_light_exists(s16 id) { (void)id; return false; }
void le_get_light_pos(s16 id, Vec3f out) { (void)id; out[0] = 0.0f; out[1] = 0.0f; out[2] = 0.0f; }
void le_set_light_pos(s16 id, f32 x, f32 y, f32 z) { (void)id; (void)x; (void)y; (void)z; }
void le_get_light_color(s16 id, Color out) { (void)id; le_get_ambient_color(out); }
void le_set_light_color(s16 id, u8 r, u8 g, u8 b) { (void)id; (void)r; (void)g; (void)b; }
f32 le_get_light_radius(s16 id) { (void)id; return 0.0f; }
void le_set_light_radius(s16 id, f32 radius) { (void)id; (void)radius; }
f32 le_get_light_intensity(s16 id) { (void)id; return 0.0f; }
void le_set_light_intensity(s16 id, f32 intensity) { (void)id; (void)intensity; }
bool le_get_light_use_surface_normals(s16 id) { (void)id; return false; }
void le_set_light_use_surface_normals(s16 id, bool useSurfaceNormals) { (void)id; (void)useSurfaceNormals; }
void le_clear(void) { sEnabled = false; gLEAmbientColor[0] = 127; gLEAmbientColor[1] = 127; gLEAmbientColor[2] = 127; }
void le_shutdown(void) { le_clear(); }
