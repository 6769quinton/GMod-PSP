#ifndef GMOD_PSP_MATH_H
#define GMOD_PSP_MATH_H

typedef struct {
    float x, y, z;
} Vec3;

typedef struct {
    float m[16];
} Mat4;

void vec3_add(Vec3* out, const Vec3* a, const Vec3* b);
void vec3_sub(Vec3* out, const Vec3* a, const Vec3* b);
void vec3_scale(Vec3* out, const Vec3* a, float s);
float vec3_dot(const Vec3* a, const Vec3* b);
void vec3_cross(Vec3* out, const Vec3* a, const Vec3* b);
float vec3_length(const Vec3* a);
void vec3_normalize(Vec3* out, const Vec3* a);
void vec3_lerp(Vec3* out, const Vec3* a, const Vec3* b, float t);

void mat4_identity(Mat4* m);
void mat4_translate(Mat4* m, float x, float y, float z);
void mat4_scale(Mat4* m, float x, float y, float z);
void mat4_rotate_x(Mat4* m, float angle);
void mat4_rotate_y(Mat4* m, float angle);
void mat4_rotate_z(Mat4* m, float angle);
void mat4_perspective(Mat4* m, float fov, float aspect, float near, float far);
void mat4_look_at(Mat4* m, const Vec3* eye, const Vec3* target, const Vec3* up);
void mat4_mul(Mat4* out, const Mat4* a, const Mat4* b);

#endif
