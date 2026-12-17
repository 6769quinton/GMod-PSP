#ifndef GMOD_PSP_PHYSICS_H
#define GMOD_PSP_PHYSICS_H

#include "math.h"

typedef struct RigidBody RigidBody;
typedef struct Contact Contact;
typedef struct RaycastHit RaycastHit;

struct RigidBody {
    Vec3 pos;
    Vec3 size;
    Vec3 vel;
    Vec3 ang_vel;
    float mass;
    float inv_mass;
    int is_static;
    int active;
    float friction;
    float restitution;
    Vec3 inertia;
    Vec3 inv_inertia;
    void* user_data;
};

struct Contact {
    RigidBody* a;
    RigidBody* b;
    Vec3 normal;
    Vec3 point;
    float penetration;
};

struct RaycastHit {
    float distance;
    Vec3 point;
    RigidBody* body;
};

void physics_init();
RigidBody* physics_create_body(Vec3 pos, Vec3 size, float mass, int is_static);
void physics_step(float dt);
int physics_raycast(Vec3 origin, Vec3 dir, float max_dist, RaycastHit* hit);
RigidBody* physics_get_body(int index);
int physics_get_num_bodies();

#endif
