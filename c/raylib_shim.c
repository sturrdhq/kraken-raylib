#include "raylib_shim.h"

#include <raylib.h>
#include <stdlib.h>
#include <string.h>

struct krl_image { Image raw; };
struct krl_texture { Texture2D raw; };
struct krl_render_texture { RenderTexture2D raw; };
struct krl_model { Model raw; };
struct krl_shader { Shader raw; };

static inline Vector2 to_v2(krl_vec2 v) { return (Vector2){v.x, v.y}; }
static inline krl_vec2 from_v2(Vector2 v) { return (krl_vec2){v.x, v.y}; }
static inline Vector3 to_v3(krl_vec3 v) { return (Vector3){v.x, v.y, v.z}; }
static inline krl_vec3 from_v3(Vector3 v) { return (krl_vec3){v.x, v.y, v.z}; }
static inline Rectangle to_rect(krl_rect r) { return (Rectangle){r.x, r.y, r.width, r.height}; }
static inline Color to_col(krl_color c) { return (Color){c.r, c.g, c.b, c.a}; }
static inline BoundingBox to_bbox(krl_bbox b) { return (BoundingBox){to_v3(b.min), to_v3(b.max)}; }
static inline krl_bbox from_bbox(BoundingBox b) { return (krl_bbox){from_v3(b.min), from_v3(b.max)}; }

const char *krl_version(void) { return RAYLIB_VERSION; }
void krl_set_log_level(int32_t level) { SetTraceLogLevel(level); }
void krl_set_config_flags(uint32_t flags) { SetConfigFlags(flags); }
void krl_init_window(int32_t width, int32_t height, const char *title) { InitWindow(width, height, title); }
void krl_close_window(void) { if (IsWindowReady()) CloseWindow(); }
bool krl_window_should_close(void) { return WindowShouldClose(); }
bool krl_is_window_ready(void) { return IsWindowReady(); }
int32_t krl_screen_width(void) { return GetScreenWidth(); }
int32_t krl_screen_height(void) { return GetScreenHeight(); }
void krl_set_window_title(const char *title) { SetWindowTitle(title); }
void krl_set_window_size(int32_t w, int32_t h) { SetWindowSize(w, h); }
void krl_set_target_fps(int32_t fps) { SetTargetFPS(fps); }
int32_t krl_get_fps(void) { return GetFPS(); }
float krl_get_frame_time(void) { return GetFrameTime(); }
double krl_get_time(void) { return GetTime(); }
void krl_take_screenshot(const char *path) { TakeScreenshot(path); }

void krl_begin_drawing(void) { BeginDrawing(); }
void krl_end_drawing(void) { EndDrawing(); }
void krl_clear_background(krl_color c) { ClearBackground(to_col(c)); }

void krl_begin_mode_2d(krl_vec2 offset, krl_vec2 target, float rotation, float zoom) {
    Camera2D cam = {to_v2(offset), to_v2(target), rotation, zoom};
    BeginMode2D(cam);
}
void krl_end_mode_2d(void) { EndMode2D(); }

void krl_begin_mode_3d(krl_vec3 pos, krl_vec3 target, krl_vec3 up, float fovy, int32_t projection) {
    Camera3D cam = {to_v3(pos), to_v3(target), to_v3(up), fovy, projection};
    BeginMode3D(cam);
}
void krl_end_mode_3d(void) { EndMode3D(); }

void krl_begin_texture_mode(krl_render_texture *rt) { if (rt) BeginTextureMode(rt->raw); }
void krl_end_texture_mode(void) { EndTextureMode(); }
void krl_begin_shader_mode(krl_shader *sh) { if (sh) BeginShaderMode(sh->raw); }
void krl_end_shader_mode(void) { EndShaderMode(); }

void krl_draw_rect(float x, float y, float w, float h, krl_color c) {
    DrawRectangleRec((Rectangle){x, y, w, h}, to_col(c));
}
void krl_draw_rect_lines(float x, float y, float w, float h, float thick, krl_color c) {
    DrawRectangleLinesEx((Rectangle){x, y, w, h}, thick, to_col(c));
}
void krl_draw_rect_rounded(float x, float y, float w, float h, float roundness, int32_t segments, krl_color c) {
    DrawRectangleRounded((Rectangle){x, y, w, h}, roundness, segments, to_col(c));
}
void krl_draw_circle(float cx, float cy, float radius, krl_color c) {
    DrawCircleV((Vector2){cx, cy}, radius, to_col(c));
}
void krl_draw_circle_lines(float cx, float cy, float radius, krl_color c) {
    DrawCircleLinesV((Vector2){cx, cy}, radius, to_col(c));
}
void krl_draw_line(float x1, float y1, float x2, float y2, float thick, krl_color c) {
    DrawLineEx((Vector2){x1, y1}, (Vector2){x2, y2}, thick, to_col(c));
}
void krl_draw_triangle(krl_vec2 v1, krl_vec2 v2, krl_vec2 v3, krl_color c) {
    DrawTriangle(to_v2(v1), to_v2(v2), to_v2(v3), to_col(c));
}
void krl_draw_poly(krl_vec2 center, int32_t sides, float radius, float rotation, krl_color c) {
    DrawPoly(to_v2(center), sides, radius, rotation, to_col(c));
}
void krl_draw_text(const char *text, int32_t x, int32_t y, int32_t font_size, krl_color c) {
    DrawText(text, x, y, font_size, to_col(c));
}
int32_t krl_measure_text(const char *text, int32_t font_size) {
    return MeasureText(text, font_size);
}
void krl_draw_fps(int32_t x, int32_t y) { DrawFPS(x, y); }

void krl_draw_grid(int32_t slices, float spacing) { DrawGrid(slices, spacing); }
void krl_draw_cube(krl_vec3 pos, float w, float h, float l, krl_color c) {
    DrawCube(to_v3(pos), w, h, l, to_col(c));
}
void krl_draw_cube_wires(krl_vec3 pos, float w, float h, float l, krl_color c) {
    DrawCubeWires(to_v3(pos), w, h, l, to_col(c));
}
void krl_draw_sphere(krl_vec3 center, float radius, krl_color c) {
    DrawSphere(to_v3(center), radius, to_col(c));
}
void krl_draw_sphere_wires(krl_vec3 center, float radius, int32_t rings, int32_t slices, krl_color c) {
    DrawSphereWires(to_v3(center), radius, rings, slices, to_col(c));
}
void krl_draw_cylinder(krl_vec3 pos, float r_top, float r_bot, float height, int32_t slices, krl_color c) {
    DrawCylinder(to_v3(pos), r_top, r_bot, height, slices, to_col(c));
}
void krl_draw_cylinder_wires(krl_vec3 pos, float r_top, float r_bot, float height, int32_t slices, krl_color c) {
    DrawCylinderWires(to_v3(pos), r_top, r_bot, height, slices, to_col(c));
}
void krl_draw_plane(krl_vec3 center, krl_vec2 size, krl_color c) {
    DrawPlane(to_v3(center), to_v2(size), to_col(c));
}
void krl_draw_line_3d(krl_vec3 start, krl_vec3 end, krl_color c) {
    DrawLine3D(to_v3(start), to_v3(end), to_col(c));
}
void krl_draw_point_3d(krl_vec3 pos, krl_color c) {
    DrawPoint3D(to_v3(pos), to_col(c));
}
void krl_draw_bounding_box(krl_bbox box, krl_color c) {
    DrawBoundingBox(to_bbox(box), to_col(c));
}

bool krl_is_key_down(int32_t key) { return IsKeyDown(key); }
bool krl_is_key_pressed(int32_t key) { return IsKeyPressed(key); }
bool krl_is_key_released(int32_t key) { return IsKeyReleased(key); }
bool krl_is_mouse_down(int32_t btn) { return IsMouseButtonDown(btn); }
bool krl_is_mouse_pressed(int32_t btn) { return IsMouseButtonPressed(btn); }
krl_vec2 krl_mouse_position(void) { return from_v2(GetMousePosition()); }
krl_vec2 krl_mouse_delta(void) { return from_v2(GetMouseDelta()); }
float krl_mouse_wheel(void) { return GetMouseWheelMove(); }
bool krl_is_gamepad_available(int32_t gamepad) { return IsGamepadAvailable(gamepad); }

bool krl_check_recs(krl_rect a, krl_rect b) { return CheckCollisionRecs(to_rect(a), to_rect(b)); }
bool krl_check_circles(krl_vec2 c1, float r1, krl_vec2 c2, float r2) {
    return CheckCollisionCircles(to_v2(c1), r1, to_v2(c2), r2);
}
bool krl_check_circle_rec(krl_vec2 center, float radius, krl_rect rec) {
    return CheckCollisionCircleRec(to_v2(center), radius, to_rect(rec));
}
bool krl_check_point_rec(krl_vec2 pt, krl_rect rec) {
    return CheckCollisionPointRec(to_v2(pt), to_rect(rec));
}
bool krl_check_point_circle(krl_vec2 pt, krl_vec2 center, float radius) {
    return CheckCollisionPointCircle(to_v2(pt), to_v2(center), radius);
}
bool krl_check_spheres(krl_vec3 c1, float r1, krl_vec3 c2, float r2) {
    return CheckCollisionSpheres(to_v3(c1), r1, to_v3(c2), r2);
}
bool krl_check_boxes(krl_bbox b1, krl_bbox b2) {
    return CheckCollisionBoxes(to_bbox(b1), to_bbox(b2));
}
bool krl_check_box_sphere(krl_bbox box, krl_vec3 center, float radius) {
    return CheckCollisionBoxSphere(to_bbox(box), to_v3(center), radius);
}
krl_ray_hit krl_ray_sphere(krl_vec3 origin, krl_vec3 dir, krl_vec3 center, float radius) {
    Ray r = {to_v3(origin), to_v3(dir)};
    RayCollision c = GetRayCollisionSphere(r, to_v3(center), radius);
    return (krl_ray_hit){c.hit, c.distance, from_v3(c.point), from_v3(c.normal)};
}
krl_ray_hit krl_ray_box(krl_vec3 origin, krl_vec3 dir, krl_bbox box) {
    Ray r = {to_v3(origin), to_v3(dir)};
    RayCollision c = GetRayCollisionBox(r, to_bbox(box));
    return (krl_ray_hit){c.hit, c.distance, from_v3(c.point), from_v3(c.normal)};
}

static krl_image *wrap_image(Image raw) {
    if (raw.data == NULL) return NULL;
    krl_image *img = (krl_image *)calloc(1, sizeof(krl_image));
    if (img == NULL) {
        UnloadImage(raw);
        return NULL;
    }
    img->raw = raw;
    return img;
}

krl_image *krl_img_gen_color(int32_t w, int32_t h, krl_color c) {
    return wrap_image(GenImageColor(w, h, to_col(c)));
}
krl_image *krl_img_gen_gradient_v(int32_t w, int32_t h, krl_color top, krl_color bottom) {
    return wrap_image(GenImageGradientLinear(w, h, 0, to_col(top), to_col(bottom)));
}
krl_image *krl_img_gen_checked(int32_t w, int32_t h, int32_t cx, int32_t cy, krl_color c1, krl_color c2) {
    return wrap_image(GenImageChecked(w, h, cx, cy, to_col(c1), to_col(c2)));
}
krl_image *krl_img_load(const char *path) { return wrap_image(LoadImage(path)); }
void krl_img_unload(krl_image *img) {
    if (img == NULL) return;
    UnloadImage(img->raw);
    free(img);
}
int32_t krl_img_width(krl_image *img) { return img ? img->raw.width : 0; }
int32_t krl_img_height(krl_image *img) { return img ? img->raw.height : 0; }
bool krl_img_export(krl_image *img, const char *path) { return img && ExportImage(img->raw, path); }
void krl_img_resize(krl_image *img, int32_t w, int32_t h) { if (img) ImageResize(&img->raw, w, h); }
void krl_img_crop(krl_image *img, krl_rect r) { if (img) ImageCrop(&img->raw, to_rect(r)); }
void krl_img_flip_v(krl_image *img) { if (img) ImageFlipVertical(&img->raw); }
void krl_img_flip_h(krl_image *img) { if (img) ImageFlipHorizontal(&img->raw); }
void krl_img_draw_rect(krl_image *img, int32_t x, int32_t y, int32_t w, int32_t h, krl_color c) {
    if (img) ImageDrawRectangle(&img->raw, x, y, w, h, to_col(c));
}
void krl_img_draw_circle(krl_image *img, int32_t cx, int32_t cy, int32_t r, krl_color c) {
    if (img) ImageDrawCircle(&img->raw, cx, cy, r, to_col(c));
}

uint8_t *krl_img_to_rgba(krl_image *img, size_t *out_len) {
    if (img == NULL || img->raw.width <= 0 || img->raw.height <= 0) return NULL;
    Color *cols = LoadImageColors(img->raw);
    if (cols == NULL) return NULL;
    size_t count = (size_t)img->raw.width * (size_t)img->raw.height;
    size_t total = count * 4;
    uint8_t *buf = (uint8_t *)malloc(total);
    if (buf == NULL) {
        UnloadImageColors(cols);
        return NULL;
    }
    for (size_t i = 0; i < count; i++) {
        buf[i * 4 + 0] = cols[i].r;
        buf[i * 4 + 1] = cols[i].g;
        buf[i * 4 + 2] = cols[i].b;
        buf[i * 4 + 3] = cols[i].a;
    }
    UnloadImageColors(cols);
    *out_len = total;
    return buf;
}

void krl_free_bytes(uint8_t *ptr) { if (ptr != NULL) free(ptr); }

krl_texture *krl_tex_from_image(krl_image *img) {
    if (img == NULL) return NULL;
    Texture2D t = LoadTextureFromImage(img->raw);
    if (t.id == 0) return NULL;
    krl_texture *out = (krl_texture *)calloc(1, sizeof(krl_texture));
    out->raw = t;
    return out;
}
krl_texture *krl_tex_load(const char *path) {
    Texture2D t = LoadTexture(path);
    if (t.id == 0) return NULL;
    krl_texture *out = (krl_texture *)calloc(1, sizeof(krl_texture));
    out->raw = t;
    return out;
}
void krl_tex_unload(krl_texture *tex) {
    if (tex == NULL) return;
    UnloadTexture(tex->raw);
    free(tex);
}
int32_t krl_tex_width(krl_texture *tex) { return tex ? tex->raw.width : 0; }
int32_t krl_tex_height(krl_texture *tex) { return tex ? tex->raw.height : 0; }
void krl_tex_draw(krl_texture *tex, int32_t x, int32_t y, krl_color tint) {
    if (tex) DrawTexture(tex->raw, x, y, to_col(tint));
}
void krl_tex_draw_pro(krl_texture *tex, krl_rect src, krl_rect dst, krl_vec2 origin, float rotation, krl_color tint) {
    if (tex) DrawTexturePro(tex->raw, to_rect(src), to_rect(dst), to_v2(origin), rotation, to_col(tint));
}

krl_render_texture *krl_rt_load(int32_t w, int32_t h) {
    RenderTexture2D rt = LoadRenderTexture(w, h);
    if (rt.id == 0) return NULL;
    krl_render_texture *out = (krl_render_texture *)calloc(1, sizeof(krl_render_texture));
    out->raw = rt;
    return out;
}
void krl_rt_unload(krl_render_texture *rt) {
    if (rt == NULL) return;
    UnloadRenderTexture(rt->raw);
    free(rt);
}
int32_t krl_rt_width(krl_render_texture *rt) { return rt ? rt->raw.texture.width : 0; }
int32_t krl_rt_height(krl_render_texture *rt) { return rt ? rt->raw.texture.height : 0; }
krl_image *krl_rt_read_image(krl_render_texture *rt) {
    if (rt == NULL) return NULL;
    Image img = LoadImageFromTexture(rt->raw.texture);
    /* OpenGL render textures are vertically flipped; flip back so row 0 is top. */
    ImageFlipVertical(&img);
    return wrap_image(img);
}

static krl_model *wrap_model(Model raw) {
    if (raw.meshCount <= 0) return NULL;
    krl_model *m = (krl_model *)calloc(1, sizeof(krl_model));
    m->raw = raw;
    return m;
}
krl_model *krl_model_cube(float w, float h, float l) { return wrap_model(LoadModelFromMesh(GenMeshCube(w, h, l))); }
krl_model *krl_model_sphere(float radius, int32_t rings, int32_t slices) {
    return wrap_model(LoadModelFromMesh(GenMeshSphere(radius, rings, slices)));
}
krl_model *krl_model_cylinder(float radius, float height, int32_t slices) {
    return wrap_model(LoadModelFromMesh(GenMeshCylinder(radius, height, slices)));
}
krl_model *krl_model_plane(float w, float l) { return wrap_model(LoadModelFromMesh(GenMeshPlane(w, l, 4, 4))); }
krl_model *krl_model_torus(float radius, float size, int32_t rad_seg, int32_t sides) {
    return wrap_model(LoadModelFromMesh(GenMeshTorus(radius, size, rad_seg, sides)));
}
krl_model *krl_model_load(const char *path) { return wrap_model(LoadModel(path)); }
void krl_model_unload(krl_model *m) {
    if (m == NULL) return;
    UnloadModel(m->raw);
    free(m);
}
krl_bbox krl_model_bbox(krl_model *m) {
    if (m == NULL) return (krl_bbox){{0, 0, 0}, {0, 0, 0}};
    return from_bbox(GetModelBoundingBox(m->raw));
}
int32_t krl_model_mesh_count(krl_model *m) { return m ? m->raw.meshCount : 0; }
void krl_model_draw(krl_model *m, krl_vec3 pos, float scale, krl_color tint) {
    if (m) DrawModel(m->raw, to_v3(pos), scale, to_col(tint));
}
void krl_model_draw_wires(krl_model *m, krl_vec3 pos, float scale, krl_color tint) {
    if (m) DrawModelWires(m->raw, to_v3(pos), scale, to_col(tint));
}
void krl_model_draw_ex(krl_model *m, krl_vec3 pos, krl_vec3 axis, float angle, krl_vec3 scale, krl_color tint) {
    if (m) DrawModelEx(m->raw, to_v3(pos), to_v3(axis), angle, to_v3(scale), to_col(tint));
}

krl_shader *krl_shader_from_memory(const char *vs_code, const char *fs_code) {
    const char *vs = (vs_code && vs_code[0] != '\0') ? vs_code : NULL;
    const char *fs = (fs_code && fs_code[0] != '\0') ? fs_code : NULL;
    Shader s = LoadShaderFromMemory(vs, fs);
    if (!IsShaderValid(s)) return NULL;
    krl_shader *out = (krl_shader *)calloc(1, sizeof(krl_shader));
    out->raw = s;
    return out;
}
krl_shader *krl_shader_load(const char *vs_path, const char *fs_path) {
    const char *vs = (vs_path && vs_path[0] != '\0') ? vs_path : NULL;
    const char *fs = (fs_path && fs_path[0] != '\0') ? fs_path : NULL;
    Shader s = LoadShader(vs, fs);
    if (!IsShaderValid(s)) return NULL;
    krl_shader *out = (krl_shader *)calloc(1, sizeof(krl_shader));
    out->raw = s;
    return out;
}
void krl_shader_unload(krl_shader *sh) {
    if (sh == NULL) return;
    UnloadShader(sh->raw);
    free(sh);
}
bool krl_shader_is_valid(krl_shader *sh) { return sh && IsShaderValid(sh->raw); }
int32_t krl_shader_loc(krl_shader *sh, const char *name) {
    return sh ? GetShaderLocation(sh->raw, name) : -1;
}
void krl_shader_set_float(krl_shader *sh, int32_t loc, float val) {
    if (sh && loc >= 0) SetShaderValue(sh->raw, loc, &val, SHADER_UNIFORM_FLOAT);
}
void krl_shader_set_int(krl_shader *sh, int32_t loc, int32_t val) {
    if (sh && loc >= 0) SetShaderValue(sh->raw, loc, &val, SHADER_UNIFORM_INT);
}
void krl_shader_set_vec2(krl_shader *sh, int32_t loc, krl_vec2 val) {
    if (sh && loc >= 0) SetShaderValue(sh->raw, loc, &val, SHADER_UNIFORM_VEC2);
}
void krl_shader_set_vec3(krl_shader *sh, int32_t loc, krl_vec3 val) {
    if (sh && loc >= 0) SetShaderValue(sh->raw, loc, &val, SHADER_UNIFORM_VEC3);
}
