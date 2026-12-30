#ifndef KRAKEN_RAYLIB_SHIM_H
#define KRAKEN_RAYLIB_SHIM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct krl_image krl_image;
typedef struct krl_texture krl_texture;
typedef struct krl_render_texture krl_render_texture;
typedef struct krl_model krl_model;
typedef struct krl_shader krl_shader;

typedef struct {
    float x;
    float y;
} krl_vec2;

typedef struct {
    float x;
    float y;
    float z;
} krl_vec3;

typedef struct {
    float x;
    float y;
    float width;
    float height;
} krl_rect;

typedef struct {
    uint8_t r;
    uint8_t g;
    uint8_t b;
    uint8_t a;
} krl_color;

typedef struct {
    krl_vec3 min;
    krl_vec3 max;
} krl_bbox;

typedef struct {
    bool hit;
    float distance;
    krl_vec3 point;
    krl_vec3 normal;
} krl_ray_hit;

/* Window & core */
const char *krl_version(void);
void krl_set_log_level(int32_t level);
void krl_set_config_flags(uint32_t flags);
void krl_init_window(int32_t width, int32_t height, const char *title);
void krl_close_window(void);
bool krl_window_should_close(void);
bool krl_is_window_ready(void);
int32_t krl_screen_width(void);
int32_t krl_screen_height(void);
void krl_set_window_title(const char *title);
void krl_set_window_size(int32_t w, int32_t h);
void krl_set_target_fps(int32_t fps);
int32_t krl_get_fps(void);
float krl_get_frame_time(void);
double krl_get_time(void);
void krl_take_screenshot(const char *path);

/* Frame / Mode / Camera */
void krl_begin_drawing(void);
void krl_end_drawing(void);
void krl_clear_background(krl_color c);
void krl_begin_mode_2d(krl_vec2 offset, krl_vec2 target, float rotation, float zoom);
void krl_end_mode_2d(void);
void krl_begin_mode_3d(krl_vec3 pos, krl_vec3 target, krl_vec3 up, float fovy, int32_t projection);
void krl_end_mode_3d(void);
void krl_begin_texture_mode(krl_render_texture *rt);
void krl_end_texture_mode(void);
void krl_begin_shader_mode(krl_shader *sh);
void krl_end_shader_mode(void);

/* 2D drawing */
void krl_draw_rect(float x, float y, float w, float h, krl_color c);
void krl_draw_rect_lines(float x, float y, float w, float h, float thick, krl_color c);
void krl_draw_rect_rounded(float x, float y, float w, float h, float roundness, int32_t segments, krl_color c);
void krl_draw_circle(float cx, float cy, float radius, krl_color c);
void krl_draw_circle_lines(float cx, float cy, float radius, krl_color c);
void krl_draw_line(float x1, float y1, float x2, float y2, float thick, krl_color c);
void krl_draw_triangle(krl_vec2 v1, krl_vec2 v2, krl_vec2 v3, krl_color c);
void krl_draw_poly(krl_vec2 center, int32_t sides, float radius, float rotation, krl_color c);
void krl_draw_text(const char *text, int32_t x, int32_t y, int32_t font_size, krl_color c);
int32_t krl_measure_text(const char *text, int32_t font_size);
void krl_draw_fps(int32_t x, int32_t y);

/* 3D drawing */
void krl_draw_grid(int32_t slices, float spacing);
void krl_draw_cube(krl_vec3 pos, float w, float h, float l, krl_color c);
void krl_draw_cube_wires(krl_vec3 pos, float w, float h, float l, krl_color c);
void krl_draw_sphere(krl_vec3 center, float radius, krl_color c);
void krl_draw_sphere_wires(krl_vec3 center, float radius, int32_t rings, int32_t slices, krl_color c);
void krl_draw_cylinder(krl_vec3 pos, float r_top, float r_bot, float height, int32_t slices, krl_color c);
void krl_draw_cylinder_wires(krl_vec3 pos, float r_top, float r_bot, float height, int32_t slices, krl_color c);
void krl_draw_plane(krl_vec3 center, krl_vec2 size, krl_color c);
void krl_draw_line_3d(krl_vec3 start, krl_vec3 end, krl_color c);
void krl_draw_point_3d(krl_vec3 pos, krl_color c);
void krl_draw_bounding_box(krl_bbox box, krl_color c);

/* Input */
bool krl_is_key_down(int32_t key);
bool krl_is_key_pressed(int32_t key);
bool krl_is_key_released(int32_t key);
bool krl_is_mouse_down(int32_t btn);
bool krl_is_mouse_pressed(int32_t btn);
krl_vec2 krl_mouse_position(void);
krl_vec2 krl_mouse_delta(void);
float krl_mouse_wheel(void);
bool krl_is_gamepad_available(int32_t gamepad);

/* Collisions (work with or without a window) */
bool krl_check_recs(krl_rect a, krl_rect b);
bool krl_check_circles(krl_vec2 c1, float r1, krl_vec2 c2, float r2);
bool krl_check_circle_rec(krl_vec2 center, float radius, krl_rect rec);
bool krl_check_point_rec(krl_vec2 pt, krl_rect rec);
bool krl_check_point_circle(krl_vec2 pt, krl_vec2 center, float radius);
bool krl_check_spheres(krl_vec3 c1, float r1, krl_vec3 c2, float r2);
bool krl_check_boxes(krl_bbox b1, krl_bbox b2);
bool krl_check_box_sphere(krl_bbox box, krl_vec3 center, float radius);
krl_ray_hit krl_ray_sphere(krl_vec3 origin, krl_vec3 dir, krl_vec3 center, float radius);
krl_ray_hit krl_ray_box(krl_vec3 origin, krl_vec3 dir, krl_bbox box);

/* CPU Image (works headless without any window!) */
krl_image *krl_img_gen_color(int32_t w, int32_t h, krl_color c);
krl_image *krl_img_gen_gradient_v(int32_t w, int32_t h, krl_color top, krl_color bottom);
krl_image *krl_img_gen_checked(int32_t w, int32_t h, int32_t cx, int32_t cy, krl_color c1, krl_color c2);
krl_image *krl_img_load(const char *path);
void krl_img_unload(krl_image *img);
int32_t krl_img_width(krl_image *img);
int32_t krl_img_height(krl_image *img);
bool krl_img_export(krl_image *img, const char *path);
void krl_img_resize(krl_image *img, int32_t w, int32_t h);
void krl_img_crop(krl_image *img, krl_rect r);
void krl_img_flip_v(krl_image *img);
void krl_img_flip_h(krl_image *img);
void krl_img_draw_rect(krl_image *img, int32_t x, int32_t y, int32_t w, int32_t h, krl_color c);
void krl_img_draw_circle(krl_image *img, int32_t cx, int32_t cy, int32_t r, krl_color c);
uint8_t *krl_img_to_rgba(krl_image *img, size_t *out_len);
void krl_free_bytes(uint8_t *ptr);

/* GPU Texture, RenderTexture, Model, Shader */
krl_texture *krl_tex_from_image(krl_image *img);
krl_texture *krl_tex_load(const char *path);
void krl_tex_unload(krl_texture *tex);
int32_t krl_tex_width(krl_texture *tex);
int32_t krl_tex_height(krl_texture *tex);
void krl_tex_draw(krl_texture *tex, int32_t x, int32_t y, krl_color tint);
void krl_tex_draw_pro(krl_texture *tex, krl_rect src, krl_rect dst, krl_vec2 origin, float rotation, krl_color tint);

krl_render_texture *krl_rt_load(int32_t w, int32_t h);
void krl_rt_unload(krl_render_texture *rt);
int32_t krl_rt_width(krl_render_texture *rt);
int32_t krl_rt_height(krl_render_texture *rt);
krl_image *krl_rt_read_image(krl_render_texture *rt);

krl_model *krl_model_cube(float w, float h, float l);
krl_model *krl_model_sphere(float radius, int32_t rings, int32_t slices);
krl_model *krl_model_cylinder(float radius, float height, int32_t slices);
krl_model *krl_model_plane(float w, float l);
krl_model *krl_model_torus(float radius, float size, int32_t rad_seg, int32_t sides);
krl_model *krl_model_load(const char *path);
void krl_model_unload(krl_model *m);
krl_bbox krl_model_bbox(krl_model *m);
int32_t krl_model_mesh_count(krl_model *m);
void krl_model_draw(krl_model *m, krl_vec3 pos, float scale, krl_color tint);
void krl_model_draw_wires(krl_model *m, krl_vec3 pos, float scale, krl_color tint);
void krl_model_draw_ex(krl_model *m, krl_vec3 pos, krl_vec3 axis, float angle, krl_vec3 scale, krl_color tint);

krl_shader *krl_shader_from_memory(const char *vs_code, const char *fs_code);
krl_shader *krl_shader_load(const char *vs_path, const char *fs_path);
void krl_shader_unload(krl_shader *sh);
bool krl_shader_is_valid(krl_shader *sh);
int32_t krl_shader_loc(krl_shader *sh, const char *name);
void krl_shader_set_float(krl_shader *sh, int32_t loc, float val);
void krl_shader_set_int(krl_shader *sh, int32_t loc, int32_t val);
void krl_shader_set_vec2(krl_shader *sh, int32_t loc, krl_vec2 val);
void krl_shader_set_vec3(krl_shader *sh, int32_t loc, krl_vec3 val);

#endif
