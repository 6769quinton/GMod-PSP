#include <math.h>
#include "math.h"

void vec3_add(Vec3* out, const Vec3* a, const Vec3* b) {
    out->x = a->x + b->x;
    out->y = a->y + b->y;
    out->z = a->z + b->z;
}

void vec3_sub(Vec3* out, const Vec3* a, const Vec3* b) {
    out->x = a->x - b->x;
    out->y = a->y - b->y;
    out->z = a->z - b->z;
}

void vec3_scale(Vec3* out, const Vec3* a, float s) {
    out->x = a->x * s;
    out->y = a->y * s;
    out->z = a->z * s;
}

float vec3_dot(const Vec3* a, const Vec3* b) {
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

void vec3_cross(Vec3* out, const Vec3* a, const Vec3* b) {
    out->x = a->y * b->z - a->z * b->y;
    out->y = a->z * b->x - a->x * b->z;
    out->z = a->x * b->y - a->y * b->x;
}

float vec3_length(const Vec3* a) {
    return sqrtf(vec3_dot(a, a));
}

void vec3_normalize(Vec3* out, const Vec3* a) {
    float len = vec3_length(a);
    if (len > 0.0001f) {
        vec3_scale(out, a, 1.0f / len);
    } else {
        out->x = out->y = out->z = 0.0f;
    }
}

void vec3_lerp(Vec3* out, const Vec3* a, const Vec3* b, float t) {
    out->x = a->x + (b->x - a->x) * t;
    out->y = a->y + (b->y - a->y) * t;
    out->z = a->z + (b->z - a->z) * t;
}

void mat4_identity(Mat4* m) {
    m->m[0] = 1; m->m[1] = 0; m->m[2] = 0; m->m[3] = 0;
    m->m[4] = 0; m->m[5] = 1; m->m[6] = 0; m->m[7] = 0;
    m->m[8] = 0; m->m[9] = 0; m->m[10] = 1; m->m[11] = 0;
    m->m[12] = 0; m->m[13] = 0; m->m[14] = 0; m->m[15] = 1;
}

void mat4_translate(Mat4* m, float x, float y, float z) {
    m->m[12] = x;
    m->m[13] = y;
    m->m[14] = z;
}

void mat4_scale(Mat4* m, float x, float y, float z) {
    m->m[0] *= x; m->m[5] *= y; m->m[10] *= z;
}

void mat4_rotate_x(Mat4* m, float angle) {
    float c = cosf(angle);
    float s = sinf(angle);
    float m5 = m->m[5], m6 = m->m[6];
    float m9 = m->m[9], m10 = m->m[10];
    m->m[5] = c * m5 - s * m9;
    m->m[6] = c * m6 - s * m10;
    m->m[9] = s * m5 + c * m9;
    m->m[10] = s * m6 + c * m10;
}

void mat4_rotate_y(Mat4* m, float angle) {
    float c = cosf(angle);
    float s = sinf(angle);
    float m0 = m->m[0], m2 = m->m[2];
    float m8 = m->m[8], m10 = m->m[10];
    m->m[0] = c * m0 + s * m8;
    m->m[2] = -s * m0 + c * m8;
    m->m[8] = -s * m2 + c * m10;
    m->m[10] = c * m2 + s * m10;
}

void mat4_rotate_z(Mat4* m, float angle) {
    float c = cosf(angle);
    float s = sinf(angle);
    float m0 = m->m[0], m1 = m->m[1];
    float m4 = m->m[4], m5 = m->m[5];
    m->m[0] = c * m0 - s * m4;
    m->m[1] = c * m1 - s * m5;
    m->m[4] = s * m0 + c * m4;
    m->m[5] = s * m1 + c * m5;
}

void mat4_perspective(Mat4* m, float fov, float aspect, float near, float far) {
    float f = 1.0f / tanf(fov * 0.5f);
    mat4_identity(m);
    m->m[0] = f / aspect;
    m->m[5] = f;
    m->m[10] = (far + near) / (near - far);
    m->m[11] = -1.0f;
    m->m[14] = 2.0f * far * near / (near - far);
    m->m[15] = 0.0f;
}

void mat4_look_at(Mat4* m, const Vec3* eye, const Vec3* target, const Vec3* up) {
    Vec3 f, s, u;
    vec3_sub(&f, target, eye);
    vec3_normalize(&f, &f);
    vec3_cross(&s, &f, up);
    vec3_normalize(&s, &s);
    vec3_cross(&u, &s, &f);
    
    m->m[0] = s.x; m->m[1] = u.x; m->m[2] = -f.x; m->m[3] = 0;
    m->m[4] = s.y; m->m[5] = u.y; m->m[6] = -f.y; m->m[7] = 0;
    m->m[8] = s.z; m->m[9] = u.z; m->m[10] = -f.z; m->m[11] = 0;
    m->m[12] = -vec3_dot(&s, eye);
    m->m[13] = -vec3_dot(&u, eye);
    m->m[14] = vec3_dot(&f, eye);
    m->m[15] = 1;
}

void mat4_mul(Mat4* out, const Mat4* a, const Mat4* b) {
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            float sum = 0;
            for (int k = 0; k < 4; k++) {
                sum += a->m[i * 4 + k] * b->m[k * 4 + j];
            }
            out->m[i * 4 + j] = sum;
        }
    }
}
