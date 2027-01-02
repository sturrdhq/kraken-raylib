#if defined(__linux__) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE
#endif
#include "raylib_shim.h"

#include <fcntl.h>
#include <pthread.h>
#include <raylib.h>
#define RAYMATH_STATIC_INLINE
#include <raymath.h>
#include <rlgl.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#if defined(__linux__)
#include <sys/syscall.h>
#endif

/* raylib works with `int` and doesn't check for overflow. With these limits, no size in bytes is over 1 GB. */
#define MOST_SIDE 65536
#define MOST_PIXELS (1 << 28)
/* Every graphics card that can do OpenGL 3.3 takes textures of this size. Larger ones stay black without an error. */
#define MOST_TEXTURE 16384
/* Where things are drawn. Beyond it, a float can't tell one pixel from the next. */
#define MOST_PLACE 16000000

static inline Vector2 to_v2(krl_vec2 v) { return (Vector2){v.x, v.y}; }
static inline krl_vec2 from_v2(Vector2 v) { return (krl_vec2){v.x, v.y}; }
static inline Vector3 to_v3(krl_vec3 v) { return (Vector3){v.x, v.y, v.z}; }
static inline krl_vec3 from_v3(Vector3 v) { return (krl_vec3){v.x, v.y, v.z}; }
static inline Rectangle to_rect(krl_rect r) { return (Rectangle){r.x, r.y, r.width, r.height}; }
static inline Color to_col(krl_color c) { return (Color){c.r, c.g, c.b, c.a}; }
static inline BoundingBox to_bbox(krl_bbox b) { return (BoundingBox){to_v3(b.min), to_v3(b.max)}; }
static inline krl_bbox from_bbox(BoundingBox b) { return (krl_bbox){from_v3(b.min), from_v3(b.max)}; }

static inline int between(int64_t n, int least, int most) { return n < least ? least : n > most ? most : (int)n; }
static inline int place(int64_t n) { return between(n, -MOST_PLACE, MOST_PLACE); }

/* ---- Why something failed. raylib only writes it to its log, so the log is read here. ---- */

static _Thread_local char g_reason[2048];
static _Thread_local size_t g_reason_len;
static atomic_bool g_is_quiet;

static void forget_reason(void) {
    g_reason_len = 0;
    g_reason[0] = '\0';
}

static void add_reason(const char *text) {
    size_t room = sizeof(g_reason) - 1 - g_reason_len, len = strlen(text);
    if (g_reason_len > 0 && room > 2) {
        memcpy(g_reason + g_reason_len, "; ", 2);
        g_reason_len += 2;
        room -= 2;
    }
    if (len > room) {
        len = room;
        while (len > 0 && ((unsigned char)text[len] & 0xC0) == 0x80) len--; /* Not in the middle of a letter. */
    }
    memcpy(g_reason + g_reason_len, text, len);
    g_reason_len += len;
    while (g_reason_len > 0 && g_reason[g_reason_len - 1] == '\n') g_reason_len--;
    g_reason[g_reason_len] = '\0';
}

static void *nothing(const char *why) {
    forget_reason();
    add_reason(why);
    return NULL;
}

static bool refuse(const char *why) { return nothing(why) != NULL; }

__attribute__((format(printf, 2, 0))) static void on_log(int level, const char *format, va_list args) {
    if (level < LOG_WARNING) return;
    char line[1536];
    vsnprintf(line, sizeof line, format, args);
    add_reason(line);
    if (!atomic_load_explicit(&g_is_quiet, memory_order_relaxed)) fprintf(stderr, "raylib: %s\n", line);
    if (level == LOG_FATAL) exit(EXIT_FAILURE); /* raylib can't go on after this. */
}

/* Before main, so that nothing of raylib's log lands in the output of the program. */
__attribute__((constructor)) static void read_the_log(void) {
    SetTraceLogLevel(LOG_WARNING);
    SetTraceLogCallback(on_log);
}

const char *krl_version(void) { return RAYLIB_VERSION; }
const char *krl_reason(void) { return g_reason; }
void krl_set_quiet(bool quiet) { atomic_store_explicit(&g_is_quiet, quiet, memory_order_relaxed); }

/* ---- The window. There is one, and only the main thread may use it: macOS wants that, and OpenGL belongs to one thread. ---- */

static bool on_main_thread(void) {
#if defined(__APPLE__)
    return pthread_main_np() == 1;
#elif defined(__linux__)
    static _Thread_local int answer = -1;
    if (answer < 0) answer = syscall(SYS_gettid) == getpid();
    return answer == 1;
#else
    return true;
#endif
}

/* What lives on the graphics card. CloseWindow takes that away, so the window knows all of it and frees it first. */
typedef struct gpu_part {
    struct gpu_part *next, *before;
    void (*free_it)(struct gpu_part *part);
    bool is_there;
} gpu_part;

struct krl_image { Image raw; };
struct krl_texture { gpu_part part; Texture2D raw; };
struct krl_render_texture { gpu_part part; RenderTexture2D raw; };
struct krl_model { gpu_part part; Model raw; bool has_own_textures; };
struct krl_shader { gpu_part part; Shader raw; };

struct krl_window { int unused; };
static krl_window g_window;
static gpu_part *g_parts;
static krl_camera_2d g_camera;
static krl_shader *g_shader;
static bool g_is_3d, g_is_texture;
/* raylib keeps the pointer to the title. */
static char *g_title;

static bool can_draw(void) {
    if (!on_main_thread()) return refuse("only the main task can use the window");
    if (!IsWindowReady()) return refuse("there is no window, and this needs one: open it first");
    return true;
}

static void add_part(gpu_part *part, void (*free_it)(gpu_part *)) {
    part->free_it = free_it;
    part->is_there = true;
    part->next = g_parts;
    if (g_parts != NULL) g_parts->before = part;
    g_parts = part;
}

/* Frees it on the graphics card. The handle stays. */
static void drop_part(gpu_part *part) {
    if (!part->is_there) return;
    rlDrawRenderBatchActive(); /* raylib collects what is drawn. Without this, a texture could be gone before it is used. */
    part->free_it(part);
    part->is_there = false;
    if (part->before != NULL) part->before->next = part->next;
    else g_parts = part->next;
    if (part->next != NULL) part->next->before = part->before;
}

static bool is_window_size(int64_t w, int64_t h) {
    if (w >= 1 && h >= 1 && w <= MOST_TEXTURE && h <= MOST_TEXTURE) return true;
    return refuse("the width and the height have to be between 1 and 16384");
}

static bool set_title_copy(const char *title) {
    char *copy = strdup(title);
    if (copy == NULL) return refuse("no memory left");
    if (IsWindowReady()) SetWindowTitle(copy);
    free(g_title);
    g_title = copy;
    return true;
}

krl_window *krl_open_window(int64_t width, int64_t height, const char *title, uint32_t flags) {
    /* raylib keeps the flags of an earlier window. These can be taken back once the window is there. */
    const uint32_t can_clear = FLAG_VSYNC_HINT | FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_UNDECORATED | FLAG_WINDOW_HIDDEN
        | FLAG_WINDOW_TOPMOST | FLAG_WINDOW_UNFOCUSED | FLAG_WINDOW_ALWAYS_RUN;
    if (!on_main_thread()) return nothing("only the main task can open a window");
    if (IsWindowReady()) return nothing("there is a window already, and raylib can only have one");
    if (!is_window_size(width, height) || !set_title_copy(title)) return NULL;
    forget_reason();
    SetConfigFlags(flags);
    InitWindow((int)width, (int)height, g_title);
    if (!IsWindowReady()) {
        if (strstr(g_reason, "primary monitor") != NULL) add_reason("is the screen off, or is there none?");
        return NULL;
    }
    for (uint32_t flag = 1; flag != 0; flag <<= 1) {
        if ((can_clear & flag) && !(flags & flag) && IsWindowState(flag)) ClearWindowState(flag);
    }
    g_camera.on = g_is_3d = g_is_texture = false;
    g_shader = NULL;
    SetTargetFPS(60);
    return &g_window;
}

/* A body that ended with a panic didn't get to the end of what it began. */
static void end_all_modes(void) {
    if (g_is_3d) EndMode3D();
    if (g_camera.on) EndMode2D();
    if (g_shader != NULL) EndShaderMode();
    if (g_is_texture) EndTextureMode();
    g_camera.on = g_is_3d = g_is_texture = false;
    g_shader = NULL;
}

void krl_close_window(krl_window *win) {
    (void)win;
    if (!on_main_thread() || !IsWindowReady()) return;
    end_all_modes();
    while (g_parts != NULL) drop_part(g_parts);
    CloseWindow();
}

bool krl_window_should_close(void) { return WindowShouldClose(); }
int32_t krl_screen_width(void) { return GetScreenWidth(); }
int32_t krl_screen_height(void) { return GetScreenHeight(); }
void krl_set_window_title(const char *title) { set_title_copy(title); }
bool krl_set_window_size(int64_t w, int64_t h) {
    if (!is_window_size(w, h)) return false;
    SetWindowSize((int)w, (int)h);
    return true;
}
void krl_set_target_fps(int64_t fps) { SetTargetFPS(between(fps, 0, 1000000)); }
int32_t krl_get_fps(void) { return GetFPS(); }
float krl_get_frame_time(void) { return GetFrameTime(); }
double krl_get_time(void) { return GetTime(); }

/* TakeScreenshot says nothing when it fails, and refuses names with a '. */
bool krl_take_screenshot(const char *path) {
    forget_reason();
    Image shot = LoadImageFromScreen();
    bool is_saved = shot.data != NULL && ExportImage(shot, path);
    UnloadImage(shot);
    return is_saved;
}

/* ---- Drawing. All of this is only reached with an open window, in the main thread. ---- */

void krl_begin_drawing(void) {
    end_all_modes();
    BeginDrawing();
}
void krl_end_drawing(void) { EndDrawing(); }
void krl_clear_background(krl_color c) { ClearBackground(to_col(c)); }

static void use_camera(krl_camera_2d camera) {
    g_camera = camera;
    if (camera.on) BeginMode2D((Camera2D){to_v2(camera.offset), to_v2(camera.target), camera.rotation, camera.zoom});
}

krl_camera_2d krl_begin_mode_2d(krl_camera_2d next) {
    krl_camera_2d before = g_camera;
    use_camera(next);
    return before;
}
void krl_end_mode_2d(krl_camera_2d before) {
    EndMode2D();
    use_camera(before);
}

void krl_begin_mode_3d(krl_vec3 pos, krl_vec3 target, krl_vec3 up, float fovy, int32_t projection) {
    BeginMode3D((Camera3D){to_v3(pos), to_v3(target), to_v3(up), fovy, projection});
    g_is_3d = true;
}
void krl_end_mode_3d(void) {
    EndMode3D();
    g_is_3d = false;
    use_camera(g_camera); /* EndMode3D forgets the 2D camera around it. */
}

bool krl_begin_texture_mode(krl_render_texture *rt) {
    end_all_modes();
    if (!rt->part.is_there) return refuse("the window this texture was made for is closed");
    BeginTextureMode(rt->raw);
    g_is_texture = true;
    return true;
}
void krl_end_texture_mode(void) {
    EndTextureMode();
    g_is_texture = false;
}

static void use_shader(krl_shader *shader) {
    g_shader = shader != NULL && shader->part.is_there ? shader : NULL;
    if (g_shader != NULL) BeginShaderMode(g_shader->raw);
    else EndShaderMode();
}

krl_shader *krl_begin_shader_mode(krl_shader *next) {
    krl_shader *before = g_shader;
    use_shader(next);
    return before;
}
void krl_end_shader_mode(krl_shader *before) { use_shader(before); }

void krl_draw_rect(float x, float y, float w, float h, krl_color c) {
    DrawRectangleRec((Rectangle){x, y, w, h}, to_col(c));
}
void krl_draw_rect_lines(float x, float y, float w, float h, float thick, krl_color c) {
    DrawRectangleLinesEx((Rectangle){x, y, w, h}, thick, to_col(c));
}
void krl_draw_rect_rounded(float x, float y, float w, float h, float roundness, krl_color c) {
    DrawRectangleRounded((Rectangle){x, y, w, h}, roundness, 8, to_col(c));
}
void krl_draw_circle(float cx, float cy, float radius, krl_color c) { DrawCircleV((Vector2){cx, cy}, radius, to_col(c)); }
void krl_draw_circle_lines(float cx, float cy, float radius, krl_color c) {
    DrawCircleLinesV((Vector2){cx, cy}, radius, to_col(c));
}
void krl_draw_line(float x1, float y1, float x2, float y2, float thick, krl_color c) {
    DrawLineEx((Vector2){x1, y1}, (Vector2){x2, y2}, thick, to_col(c));
}
void krl_draw_triangle(krl_vec2 v1, krl_vec2 v2, krl_vec2 v3, krl_color c) {
    DrawTriangle(to_v2(v1), to_v2(v2), to_v2(v3), to_col(c));
}
/* With more sides than these, nobody sees a difference, but the program would seem to hang. */
void krl_draw_poly(krl_vec2 center, int64_t sides, float radius, float rotation, krl_color c) {
    DrawPoly(to_v2(center), between(sides, 3, 10000), radius, rotation, to_col(c));
}
void krl_draw_text(const char *text, int64_t x, int64_t y, int64_t font_size, krl_color c) {
    DrawText(text, place(x), place(y), place(font_size), to_col(c));
}
int32_t krl_measure_text(const char *text, int64_t font_size) {
    return can_draw() ? MeasureText(text, place(font_size)) : 0;
}
void krl_draw_fps(int64_t x, int64_t y) { DrawFPS(place(x), place(y)); }

void krl_draw_grid(int64_t slices, float spacing) { DrawGrid(between(slices, 0, 10000), spacing); }
void krl_draw_cube(krl_vec3 pos, float w, float h, float l, krl_color c) { DrawCube(to_v3(pos), w, h, l, to_col(c)); }
void krl_draw_cube_wires(krl_vec3 pos, float w, float h, float l, krl_color c) {
    DrawCubeWires(to_v3(pos), w, h, l, to_col(c));
}
void krl_draw_sphere(krl_vec3 center, float radius, krl_color c) { DrawSphere(to_v3(center), radius, to_col(c)); }
void krl_draw_sphere_wires(krl_vec3 center, float radius, int64_t rings, int64_t slices, krl_color c) {
    DrawSphereWires(to_v3(center), radius, between(rings, 1, 1000), between(slices, 1, 1000), to_col(c));
}
void krl_draw_cylinder(krl_vec3 pos, float r_top, float r_bot, float height, int64_t slices, krl_color c) {
    DrawCylinder(to_v3(pos), r_top, r_bot, height, between(slices, 3, 10000), to_col(c));
}
void krl_draw_cylinder_wires(krl_vec3 pos, float r_top, float r_bot, float height, int64_t slices, krl_color c) {
    DrawCylinderWires(to_v3(pos), r_top, r_bot, height, between(slices, 3, 10000), to_col(c));
}
void krl_draw_plane(krl_vec3 center, krl_vec2 size, krl_color c) { DrawPlane(to_v3(center), to_v2(size), to_col(c)); }
void krl_draw_line_3d(krl_vec3 start, krl_vec3 end, krl_color c) { DrawLine3D(to_v3(start), to_v3(end), to_col(c)); }
void krl_draw_point_3d(krl_vec3 pos, krl_color c) { DrawPoint3D(to_v3(pos), to_col(c)); }
void krl_draw_bounding_box(krl_bbox box, krl_color c) { DrawBoundingBox(to_bbox(box), to_col(c)); }

/* ---- Keys and the mouse. Without a window, nothing is pressed. ---- */

static inline bool has_input(void) { return on_main_thread() && IsWindowReady(); }
bool krl_is_key_down(int64_t key) { return has_input() && IsKeyDown(between(key, 0, 65535)); }
bool krl_is_key_pressed(int64_t key) { return has_input() && IsKeyPressed(between(key, 0, 65535)); }
bool krl_is_key_released(int64_t key) { return has_input() && IsKeyReleased(between(key, 0, 65535)); }
/* Older versions of raylib read past the end of their list for a button that doesn't exist. */
static inline bool is_button(int64_t btn) { return btn >= 0 && btn <= MOUSE_BUTTON_BACK && has_input(); }
bool krl_is_mouse_down(int64_t btn) { return is_button(btn) && IsMouseButtonDown((int)btn); }
bool krl_is_mouse_pressed(int64_t btn) { return is_button(btn) && IsMouseButtonPressed((int)btn); }
krl_vec2 krl_mouse_position(void) { return has_input() ? from_v2(GetMousePosition()) : (krl_vec2){0, 0}; }
krl_vec2 krl_mouse_delta(void) { return has_input() ? from_v2(GetMouseDelta()) : (krl_vec2){0, 0}; }
float krl_mouse_wheel(void) { return has_input() ? GetMouseWheelMove() : 0; }
bool krl_is_gamepad_available(int64_t gamepad) {
    return gamepad >= 0 && gamepad < 4 && has_input() && IsGamepadAvailable((int)gamepad);
}

/* ---- Collisions: only numbers, in any task. ---- */

bool krl_check_recs(krl_rect a, krl_rect b) { return CheckCollisionRecs(to_rect(a), to_rect(b)); }
bool krl_check_circles(krl_vec2 c1, float r1, krl_vec2 c2, float r2) {
    return CheckCollisionCircles(to_v2(c1), r1, to_v2(c2), r2);
}
bool krl_check_circle_rec(krl_vec2 center, float radius, krl_rect rec) {
    return CheckCollisionCircleRec(to_v2(center), radius, to_rect(rec));
}
bool krl_check_point_rec(krl_vec2 pt, krl_rect rec) { return CheckCollisionPointRec(to_v2(pt), to_rect(rec)); }
bool krl_check_point_circle(krl_vec2 pt, krl_vec2 center, float radius) {
    return CheckCollisionPointCircle(to_v2(pt), to_v2(center), radius);
}
bool krl_check_spheres(krl_vec3 c1, float r1, krl_vec3 c2, float r2) {
    return CheckCollisionSpheres(to_v3(c1), r1, to_v3(c2), r2);
}
bool krl_check_boxes(krl_bbox b1, krl_bbox b2) { return CheckCollisionBoxes(to_bbox(b1), to_bbox(b2)); }
bool krl_check_box_sphere(krl_bbox box, krl_vec3 center, float radius) {
    return CheckCollisionBoxSphere(to_bbox(box), to_v3(center), radius);
}
static inline krl_ray_hit from_hit(RayCollision c) {
    return (krl_ray_hit){c.hit, c.distance, from_v3(c.point), from_v3(c.normal)};
}
krl_ray_hit krl_ray_sphere(krl_vec3 origin, krl_vec3 dir, krl_vec3 center, float radius) {
    return from_hit(GetRayCollisionSphere((Ray){to_v3(origin), to_v3(dir)}, to_v3(center), radius));
}
krl_ray_hit krl_ray_box(krl_vec3 origin, krl_vec3 dir, krl_bbox box) {
    return from_hit(GetRayCollisionBox((Ray){to_v3(origin), to_v3(dir)}, to_bbox(box)));
}

/* ---- Images in normal memory. ---- */

static bool is_image_size(int64_t w, int64_t h) {
    if (w >= 1 && h >= 1 && w <= MOST_SIDE && h <= MOST_SIDE && w * h <= MOST_PIXELS) return true;
    return refuse("an image has 1 to 65536 pixels on each side, and at most 268 million in all");
}

static krl_image *wrap_image(Image raw) {
    if (raw.data == NULL) {
        if (g_reason_len == 0) add_reason("no memory left");
        return NULL;
    }
    if (raw.format >= PIXELFORMAT_COMPRESSED_DXT1_RGB) {
        UnloadImage(raw);
        return nothing("its pixels are packed for a graphics card, load it as a texture");
    }
    krl_image *img = is_image_size(raw.width, raw.height) ? calloc(1, sizeof *img) : NULL;
    if (img == NULL) {
        if (g_reason_len == 0) add_reason("no memory left");
        UnloadImage(raw);
        return NULL;
    }
    raw.mipmaps = 1; /* Smaller copies behind the image would be wrong after the first change. */
    img->raw = raw;
    return img;
}

/* raylib doesn't look whether there was memory, so this asks first. */
static bool has_room(int64_t w, int64_t h) {
    void *room = malloc((size_t)w * (size_t)h * 4);
    free(room);
    return room != NULL || refuse("no memory left");
}

krl_image *krl_img_gen_color(int64_t w, int64_t h, krl_color c) {
    forget_reason();
    return is_image_size(w, h) ? wrap_image(GenImageColor((int)w, (int)h, to_col(c))) : NULL;
}
krl_image *krl_img_gen_gradient_v(int64_t w, int64_t h, krl_color top, krl_color bottom) {
    forget_reason();
    if (!is_image_size(w, h) || !has_room(w, h)) return NULL;
    return wrap_image(GenImageGradientLinear((int)w, (int)h, 0, to_col(top), to_col(bottom)));
}
krl_image *krl_img_gen_checked(int64_t w, int64_t h, int64_t cx, int64_t cy, krl_color c1, krl_color c2) {
    forget_reason();
    if (cx < 1 || cy < 1) return nothing("the checks have to be at least 1 pixel wide and high");
    if (!is_image_size(w, h) || !has_room(w, h)) return NULL;
    return wrap_image(GenImageChecked((int)w, (int)h, between(cx, 1, MOST_SIDE), between(cy, 1, MOST_SIDE), to_col(c1), to_col(c2)));
}
static uint32_t u32_at(const unsigned char *p) { return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }

/* How many bytes a level of a DDS file needs. */
static int64_t level_bytes(int64_t w, int64_t h, int block, int bits) {
    return block > 0 ? (w + 3) / 4 * ((h + 3) / 4) * block : w * h * bits / 8;
}

#define DDS_HEAD 128

/* raylib believes every number in the head of a DDS file, and reads and writes behind its memory if they are wrong. So they
 * are looked at here first, and the levels that raylib has no room for are left out. */
static Image load_dds(const char *path) {
    Image none = {0};
    unsigned char head[DDS_HEAD];
    FILE *file = fopen(path, "rb");
    if (file == NULL) return nothing("the file can't be opened"), none;
    unsigned char *data = NULL;
    Image image = none;
    const char *why = "this is no DDS file, or its head is wrong";
    if (fread(head, 1, DDS_HEAD, file) != DDS_HEAD || memcmp(head, "DDS ", 4) != 0) goto done;
    uint32_t h = u32_at(head + 12), w = u32_at(head + 16), levels = u32_at(head + 28);
    uint32_t flags = u32_at(head + 80), code = u32_at(head + 84), bits = u32_at(head + 88), alpha = u32_at(head + 104);
    /* The same questions in the same order as in raylib. */
    int block = 0;
    bool is_known = true;
    if (bits == 16) is_known = flags == 0x40 || (flags == 0x41 && (alpha == 0x8000 || alpha == 0xf000));
    else if (!(flags == 0x40 && bits == 24) && !(flags == 0x41 && bits == 32)) {
        bool is_dxt = memcmp(head + 84, "DXT", 3) == 0 && (flags == 0x04 || flags == 0x05);
        block = code >> 24 == '1' ? 8 : 16;
        is_known = is_dxt && (code >> 24 == '1' || code >> 24 == '3' || code >> 24 == '5');
    }
    /* With 32 bits and smaller levels, raylib writes up to 3 bytes too far when it turns the colours round. */
    if (block == 0 && bits == 32) levels = 1;
    why = "raylib doesn't know this kind of DDS file";
    if (!is_known) goto done;
    why = NULL;
    if (!is_image_size(w, h)) goto done;
    int64_t first = level_bytes(w, h, block, (int)bits);
    why = "the file ends before its last pixel";
    if (first > INT32_MAX / 2 || fseek(file, 0, SEEK_END) != 0) goto done;
    int64_t there = (int64_t)ftell(file) - DDS_HEAD;
    if (there < first || fseek(file, DDS_HEAD, SEEK_SET) != 0) goto done;
    why = "no memory left";
    /* raylib takes up to twice the first level. What the file doesn't have is 0 then. */
    int64_t room = DDS_HEAD + first * 2;
    if ((data = calloc(1, (size_t)room)) == NULL) goto done;
    why = "the file can't be read";
    size_t wanted = (size_t)(there < first * 2 ? there : first * 2);
    if (fread(data + DDS_HEAD, 1, wanted, file) != wanted) goto done;
    memcpy(data, head, DDS_HEAD);
    /* The size of the first level, which some programs leave at 0. */
    for (int i = 0; i < 4 && block > 0; i++) data[20 + i] = (unsigned char)(first >> (8 * i));
    int64_t most = first + first / 3, used = first, lw = w, lh = h;
    int fits = 1;
    while (fits < (int64_t)levels && (lw > 1 || lh > 1)) {
        lw = lw > 1 ? lw / 2 : 1;
        lh = lh > 1 ? lh / 2 : 1;
        int64_t size = level_bytes(lw, lh, block, (int)bits);
        if (used + size > most || used + size > there) break;
        used += size;
        fits++;
    }
    for (int i = 0; i < 4; i++) data[28 + i] = (unsigned char)((uint32_t)(levels > 1 ? 2 : 1) >> (8 * i));
    why = NULL;
    image = LoadImageFromMemory(".dds", data, (int)room);
    if (image.data != NULL) image.mipmaps = fits;
done:
    if (why != NULL) nothing(why);
    free(data);
    fclose(file);
    return image;
}

static Image load_image(const char *path) {
    size_t n = strlen(path);
    return n > 4 && strcasecmp(path + n - 4, ".dds") == 0 ? load_dds(path) : LoadImage(path);
}

krl_image *krl_img_load(const char *path) {
    forget_reason();
    return wrap_image(load_image(path));
}
void krl_img_unload(krl_image *img) {
    UnloadImage(img->raw);
    free(img);
}
int32_t krl_img_width(const krl_image *img) { return img->raw.width; }
int32_t krl_img_height(const krl_image *img) { return img->raw.height; }
bool krl_img_export(const krl_image *img, const char *path) {
    forget_reason();
    return ExportImage(img->raw, path);
}
bool krl_img_resize(krl_image *img, int64_t w, int64_t h) {
    forget_reason();
    if (!is_image_size(w, h) || !has_room(w, h)) return false;
    ImageResize(&img->raw, (int)w, (int)h);
    return true;
}

/* ImageCrop makes broken images out of a part that is empty, outside, or not a number. */
bool krl_img_crop(krl_image *img, krl_rect r) {
    Image *raw = &img->raw;
    float left = r.x > 0 ? r.x : 0, top = r.y > 0 ? r.y : 0;
    float right = r.x + r.width, bottom = r.y + r.height;
    if (right > (float)raw->width) right = (float)raw->width;
    if (bottom > (float)raw->height) bottom = (float)raw->height;
    /* Written so that it is also true if one of them is not a number. */
    if (!(left < right && top < bottom)) return refuse("nothing of that part is inside of the image");
    int x = (int)left, y = (int)top, w = (int)right - x, h = (int)bottom - y;
    if (w < 1 || h < 1) return refuse("nothing of that part is inside of the image");
    size_t pixel = (size_t)GetPixelDataSize(1, 1, raw->format), line = (size_t)w * pixel, old_line = (size_t)raw->width * pixel;
    uint8_t *data = raw->data, *from = data + (size_t)y * old_line + (size_t)x * pixel;
    /* The part moves to the front, so this needs no second image. */
    for (int i = 0; i < h; i++) memmove(data + (size_t)i * line, from + (size_t)i * old_line, line);
    void *less = realloc(data, (size_t)h * line);
    raw->data = less != NULL ? less : data;
    raw->width = w;
    raw->height = h;
    return true;
}

/* In place. raylib makes a second image for it. */
static void flip_v(Image *raw) {
    size_t line = (size_t)raw->width * (size_t)GetPixelDataSize(1, 1, raw->format);
    uint8_t *top = raw->data, *bottom = top + ((size_t)raw->height - 1) * line, kept[4096];
    for (; top < bottom; top += line, bottom -= line) {
        for (size_t at = 0; at < line; at += sizeof kept) {
            size_t n = line - at < sizeof kept ? line - at : sizeof kept;
            memcpy(kept, top + at, n);
            memcpy(top + at, bottom + at, n);
            memcpy(bottom + at, kept, n);
        }
    }
}
void krl_img_flip_v(krl_image *img) { flip_v(&img->raw); }
void krl_img_flip_h(krl_image *img) {
    if (img->raw.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8) {
        ImageFlipHorizontal(&img->raw);
        return;
    }
    /* raylib copies each byte on its own into a second image. This takes whole pixels, in place. */
    size_t width = (size_t)img->raw.width;
    for (size_t y = 0; y < (size_t)img->raw.height; y++) {
        Color *line = (Color *)img->raw.data + y * width;
        for (size_t i = 0; i < width / 2; i++) {
            Color left = line[i];
            line[i] = line[width - 1 - i];
            line[width - 1 - i] = left;
        }
    }
}

void krl_img_draw_rect(krl_image *img, int64_t x, int64_t y, int64_t w, int64_t h, krl_color c) {
    int64_t width = img->raw.width, height = img->raw.height;
    if (w <= 0 || h <= 0 || x >= width || y >= height) return;
    int64_t right, bottom;
    if (__builtin_add_overflow(x, w, &right) || right > width) right = width;
    if (__builtin_add_overflow(y, h, &bottom) || bottom > height) bottom = height;
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (right > x && bottom > y) ImageDrawRectangle(&img->raw, (int)x, (int)y, (int)(right - x), (int)(bottom - y), to_col(c));
}
void krl_img_draw_circle(krl_image *img, int64_t cx, int64_t cy, int64_t r, krl_color c) {
    const int64_t far = 1000000;
    if (r < 0 || r > far || cx < -far || cx > far || cy < -far || cy > far) return;
    ImageDrawCircle(&img->raw, (int)cx, (int)cy, (int)r, to_col(c));
}

const uint8_t *krl_img_rgba(const krl_image *img, size_t *len, bool *is_new) {
    forget_reason();
    *len = (size_t)img->raw.width * (size_t)img->raw.height * 4;
    *is_new = img->raw.format != PIXELFORMAT_UNCOMPRESSED_R8G8B8A8;
    if (!*is_new) return img->raw.data;
    if (!has_room(img->raw.width, img->raw.height)) return NULL;
    return (const uint8_t *)LoadImageColors(img->raw);
}
void krl_free_rgba(const uint8_t *pixels) { UnloadImageColors((Color *)(uintptr_t)pixels); }

/* ---- On the graphics card. ---- */

static bool is_texture_size(int64_t w, int64_t h) {
    if (w >= 1 && h >= 1 && w <= MOST_TEXTURE && h <= MOST_TEXTURE) return true;
    return refuse("a texture has 1 to 16384 pixels on each side");
}

static void free_texture(gpu_part *part) { UnloadTexture(((krl_texture *)part)->raw); }
static void free_render_texture(gpu_part *part) { UnloadRenderTexture(((krl_render_texture *)part)->raw); }
static void free_shader(gpu_part *part) { UnloadShader(((krl_shader *)part)->raw); }
static void free_model(gpu_part *part) {
    krl_model *m = (krl_model *)part;
    /* UnloadModel leaves the textures that came with the file on the graphics card. */
    for (int i = 0; m->has_own_textures && i < m->raw.materialCount; i++) {
        for (int k = 0; m->raw.materials[i].maps != NULL && k < 12; k++) {
            unsigned int id = m->raw.materials[i].maps[k].texture.id;
            if (id > 0 && id != rlGetTextureIdDefault()) rlUnloadTexture(id);
        }
    }
    UnloadModel(m->raw);
}

/* Closes a handle. After the window, only its memory is left. In another thread it waits for the window to close. */
static void close_part(gpu_part *part) {
    if (!on_main_thread()) return;
    drop_part(part);
    free(part);
}

static krl_texture *wrap_texture(Texture2D raw) {
    if (raw.id == 0) {
        if (g_reason_len == 0) add_reason("the graphics card didn't take it");
        return NULL;
    }
    krl_texture *tex = calloc(1, sizeof *tex);
    if (tex == NULL) {
        UnloadTexture(raw);
        return nothing("no memory left");
    }
    tex->raw = raw;
    add_part(&tex->part, free_texture);
    return tex;
}

krl_texture *krl_tex_from_image(const krl_image *img) {
    forget_reason();
    if (!can_draw() || !is_texture_size(img->raw.width, img->raw.height)) return NULL;
    return wrap_texture(LoadTextureFromImage(img->raw));
}
krl_texture *krl_tex_load(const char *path) {
    forget_reason();
    if (!can_draw()) return NULL;
    Image image = load_image(path);
    if (image.data == NULL) return NULL;
    Texture2D raw = {0};
    if (is_texture_size(image.width, image.height)) raw = LoadTextureFromImage(image);
    UnloadImage(image);
    return wrap_texture(raw);
}
void krl_tex_unload(krl_texture *tex) { close_part(&tex->part); }
int32_t krl_tex_width(const krl_texture *tex) { return tex->raw.width; }
int32_t krl_tex_height(const krl_texture *tex) { return tex->raw.height; }
void krl_tex_draw(const krl_texture *tex, int64_t x, int64_t y, krl_color tint) {
    if (tex->part.is_there) DrawTexture(tex->raw, place(x), place(y), to_col(tint));
}
void krl_tex_draw_pro(const krl_texture *tex, krl_rect src, krl_rect dst, krl_vec2 origin, float rotation, krl_color tint) {
    if (tex->part.is_there) DrawTexturePro(tex->raw, to_rect(src), to_rect(dst), to_v2(origin), rotation, to_col(tint));
}

krl_render_texture *krl_rt_load(int64_t w, int64_t h) {
    forget_reason();
    if (!can_draw() || !is_texture_size(w, h)) return NULL;
    krl_render_texture *rt = calloc(1, sizeof *rt);
    if (rt == NULL) return nothing("no memory left");
    rt->raw = LoadRenderTexture((int)w, (int)h);
    if (rt->raw.id == 0 || rt->raw.texture.id == 0) {
        if (g_reason_len == 0) add_reason("the graphics card didn't take it");
        if (rt->raw.id != 0) UnloadRenderTexture(rt->raw);
        free(rt);
        return NULL;
    }
    add_part(&rt->part, free_render_texture);
    return rt;
}
void krl_rt_unload(krl_render_texture *rt) { close_part(&rt->part); }
int32_t krl_rt_width(const krl_render_texture *rt) { return rt->raw.texture.width; }
int32_t krl_rt_height(const krl_render_texture *rt) { return rt->raw.texture.height; }
krl_image *krl_rt_read_image(const krl_render_texture *rt) {
    forget_reason();
    if (!rt->part.is_there) return nothing("the window this texture was made for is closed");
    Image img = LoadImageFromTexture(rt->raw.texture);
    if (img.data != NULL) flip_v(&img); /* OpenGL has the last line first. */
    return wrap_image(img);
}
void krl_rt_draw(const krl_render_texture *rt, int64_t x, int64_t y, krl_color tint) {
    if (!rt->part.is_there) return;
    /* A negative height turns it round, because OpenGL has the last line first. */
    Rectangle all = {0, 0, (float)rt->raw.texture.width, -(float)rt->raw.texture.height};
    DrawTextureRec(rt->raw.texture, all, (Vector2){(float)place(x), (float)place(y)}, to_col(tint));
}

static krl_model *wrap_model(Model raw, bool has_own_textures) {
    krl_model *m = raw.meshCount > 0 && raw.meshes != NULL ? calloc(1, sizeof *m) : NULL;
    krl_model left = {.raw = raw, .has_own_textures = has_own_textures};
    if (m == NULL) {
        if (g_reason_len == 0) add_reason("no memory left");
        free_model(&left.part);
        return NULL;
    }
    *m = left;
    add_part(&m->part, free_model);
    return m;
}

/* raylib counts the corners of a shape with 16 bits. With more of them, the shape is wrong. */
static bool can_build(int64_t rings, int64_t slices) {
    forget_reason();
    if (!can_draw()) return false;
    if (rings >= 3 && slices >= 3 && rings <= 65535 && slices <= 65535 && (rings + 1) * (slices + 1) <= 65535) return true;
    return refuse("a round shape needs at least 3 rings and 3 slices, and (rings + 1) * (slices + 1) can't be over 65535");
}

krl_model *krl_model_cube(float w, float h, float l) {
    return can_build(3, 3) ? wrap_model(LoadModelFromMesh(GenMeshCube(w, h, l)), false) : NULL;
}
krl_model *krl_model_sphere(float radius, int64_t rings, int64_t slices) {
    return can_build(rings, slices) ? wrap_model(LoadModelFromMesh(GenMeshSphere(radius, (int)rings, (int)slices)), false) : NULL;
}
krl_model *krl_model_cylinder(float radius, float height, int64_t slices) {
    /* 8 rings for the side and two for the ends. */
    return can_build(12, slices) ? wrap_model(LoadModelFromMesh(GenMeshCylinder(radius, height, (int)slices)), false) : NULL;
}
krl_model *krl_model_plane(float w, float l) {
    return can_build(3, 3) ? wrap_model(LoadModelFromMesh(GenMeshPlane(w, l, 4, 4)), false) : NULL;
}
krl_model *krl_model_torus(float radius, float size, int64_t rad_seg, int64_t sides) {
    return can_build(rad_seg, sides) ? wrap_model(LoadModelFromMesh(GenMeshTorus(radius, size, (int)rad_seg, (int)sides)), false) : NULL;
}
krl_model *krl_model_load(const char *path) {
    forget_reason();
    if (!can_draw()) return NULL;
    /* raylib changes the folder of the program for an .obj file, and doesn't always change it back after an error. */
    int folder = open(".", O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    Model model = LoadModel(path);
    if (folder >= 0) {
        if (fchdir(folder) != 0) add_reason("raylib has changed the folder of the program");
        close(folder);
    }
    return wrap_model(model, true);
}
void krl_model_unload(krl_model *m) { close_part(&m->part); }
krl_bbox krl_model_bbox(const krl_model *m) {
    BoundingBox all = {0};
    if (!m->part.is_there) return from_bbox(all);
    /* raylib's own function reads the first corner of a mesh that has none. */
    bool is_first = true;
    for (int i = 0; i < m->raw.meshCount; i++) {
        if (m->raw.meshes[i].vertexCount < 1 || m->raw.meshes[i].vertices == NULL) continue;
        BoundingBox one = GetMeshBoundingBox(m->raw.meshes[i]);
        all.min = is_first ? one.min : Vector3Min(all.min, one.min);
        all.max = is_first ? one.max : Vector3Max(all.max, one.max);
        is_first = false;
    }
    all.min = Vector3Transform(all.min, m->raw.transform);
    all.max = Vector3Transform(all.max, m->raw.transform);
    return from_bbox(all);
}
int32_t krl_model_mesh_count(const krl_model *m) { return m->raw.meshCount; }
void krl_model_draw(const krl_model *m, krl_vec3 pos, float scale, krl_color tint) {
    if (m->part.is_there) DrawModel(m->raw, to_v3(pos), scale, to_col(tint));
}
void krl_model_draw_wires(const krl_model *m, krl_vec3 pos, float scale, krl_color tint) {
    if (m->part.is_there) DrawModelWires(m->raw, to_v3(pos), scale, to_col(tint));
}
void krl_model_draw_ex(const krl_model *m, krl_vec3 pos, krl_vec3 axis, float angle, krl_vec3 scale, krl_color tint) {
    if (m->part.is_there) DrawModelEx(m->raw, to_v3(pos), to_v3(axis), angle, to_v3(scale), to_col(tint));
}

krl_shader *krl_shader_from_memory(const char *vs_code, const char *fs_code) {
    const char *vs = vs_code[0] != '\0' ? vs_code : NULL, *fs = fs_code[0] != '\0' ? fs_code : NULL;
    forget_reason();
    if (!can_draw()) return NULL;
    if (vs == NULL && fs == NULL) return nothing("both texts are empty, a shader needs at least one");
    krl_shader *sh = calloc(1, sizeof *sh);
    if (sh == NULL) return nothing("no memory left");
    sh->raw = LoadShaderFromMemory(vs, fs);
    /* If it doesn't work, raylib gives its own shader and only writes that to the log. */
    if (sh->raw.id == 0 || sh->raw.id == rlGetShaderIdDefault()) {
        if (g_reason_len == 0) add_reason("the graphics card didn't take it");
        if (sh->raw.id == 0) free(sh->raw.locs);
        free(sh);
        return NULL;
    }
    add_part(&sh->part, free_shader);
    return sh;
}
void krl_shader_unload(krl_shader *sh) {
    if (g_shader == sh && on_main_thread()) use_shader(NULL);
    close_part(&sh->part);
}
bool krl_shader_is_valid(const krl_shader *sh) { return sh->part.is_there; }
int32_t krl_shader_loc(const krl_shader *sh, const char *name) {
    return sh->part.is_there ? GetShaderLocation(sh->raw, name) : -1;
}
static void set_value(krl_shader *sh, int64_t loc, const void *value, int type) {
    if (sh->part.is_there && loc >= 0 && loc <= INT32_MAX) SetShaderValue(sh->raw, (int)loc, value, type);
}
void krl_shader_set_float(krl_shader *sh, int64_t loc, float val) { set_value(sh, loc, &val, SHADER_UNIFORM_FLOAT); }
void krl_shader_set_int(krl_shader *sh, int64_t loc, int64_t val) {
    int32_t small = (int32_t)(val < INT32_MIN ? INT32_MIN : val > INT32_MAX ? INT32_MAX : val);
    set_value(sh, loc, &small, SHADER_UNIFORM_INT);
}
void krl_shader_set_vec2(krl_shader *sh, int64_t loc, krl_vec2 val) { set_value(sh, loc, &val, SHADER_UNIFORM_VEC2); }
void krl_shader_set_vec3(krl_shader *sh, int64_t loc, krl_vec3 val) { set_value(sh, loc, &val, SHADER_UNIFORM_VEC3); }
