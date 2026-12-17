#include <stdlib.h>
#include <math.h>
#include "physics.h"

#define MAX_BODIES 128
#define MAX_CONTACTS 256

static RigidBody bodies[MAX_BODIES];
static int num_bodies = 0;

static Contact contacts[MAX_CONTACTS];
static int num_contacts = 0;

void physics_init() {
    num_bodies = 0;
    num_contacts = 0;
    for (int i = 0; i < MAX_BODIES; i++) {
        bodies[i].active = 0;
    }
}

RigidBody* physics_create_body(Vec3 pos, Vec3 size, float mass, int is_static) {
    if (num_bodies >= MAX_BODIES) return NULL;
    
    RigidBody* body = &bodies[num_bodies++];
    body->pos = pos;
    body->size = size;
    body->vel = (Vec3){0, 0, 0};
    body->ang_vel = (Vec3){0, 0, 0};
    body->mass = mass;
    body->inv_mass = (mass > 0) ? 1.0f / mass : 0.0f;
    body->is_static = is_static;
    body->active = 1;
    body->friction = 0.6f;
    body->restitution = 0.2f;
    body->user_data = NULL;
    
    // Inertia tensor for box (simplified - diagonal only)
    float w = size.x, h = size.y, d = size.z;
    body->inertia = (Vec3){
        mass * (h*h + d*d) / 12.0f,
        mass * (w*w + d*d) / 12.0f,
        mass * (w*w + h*h) / 12.0f
    };
    body->inv_inertia = (Vec3){
        body->inertia.x > 0 ? 1.0f / body->inertia.x : 0,
        body->inertia.y > 0 ? 1.0f / body->inertia.y : 0,
        body->inertia.z > 0 ? 1.0f / body->inertia.z : 0
    };
    
    return body;
}

void physics_step(float dt) {
    // Clear contacts
    num_contacts = 0;
    
    // Broad phase - simple O(n^2) for now (MAX_BODIES is small)
    for (int i = 0; i < num_bodies; i++) {
        RigidBody* a = &bodies[i];
        if (!a->active) continue;
        
        // Apply gravity
        if (!a->is_static) {
            a->vel.y -= 9.81f * dt;
        }
        
        // Integrate position
        a->pos.x += a->vel.x * dt;
        a->pos.y += a->vel.y * dt;
        a->pos.z += a->vel.z * dt;
        
        // Simple angular integration (Euler)
        a->ang_vel.x *= 0.99f;
        a->ang_vel.y *= 0.99f;
        a->ang_vel.z *= 0.99f;
    }
    
    // Narrow phase - AABB collision detection
    for (int i = 0; i < num_bodies; i++) {
        RigidBody* a = &bodies[i];
        if (!a->active) continue;
        
        for (int j = i + 1; j < num_bodies; j++) {
            RigidBody* b = &bodies[j];
            if (!b->active) continue;
            
            // AABB test
            Vec3 amin = {a->pos.x - a->size.x/2, a->pos.y - a->size.y/2, a->pos.z - a->size.z/2};
            Vec3 amax = {a->pos.x + a->size.x/2, a->pos.y + a->size.y/2, a->pos.z + a->size.z/2};
            Vec3 bmin = {b->pos.x - b->size.x/2, b->pos.y - b->size.y/2, b->pos.z - b->size.z/2};
            Vec3 bmax = {b->pos.x + b->size.x/2, b->pos.y + b->size.y/2, b->pos.z + b->size.z/2};
            
            if (amax.x < bmin.x || amin.x > bmax.x ||
                amax.y < bmin.y || amin.y > bmax.y ||
                amax.z < bmin.z || amin.z > bmax.z) {
                continue; // No overlap
            }
            
            // Collision detected - create contact
            if (num_contacts >= MAX_CONTACTS) continue;
            
            Contact* c = &contacts[num_contacts++];
            c->a = a;
            c->b = b;
            
            // Simple penetration resolution - find minimum separation axis
            float overlap_x = fminf(amax.x - bmin.x, bmax.x - amin.x);
            float overlap_y = fminf(amax.y - bmin.y, bmax.y - amin.y);
            float overlap_z = fminf(amax.z - bmin.z, bmax.z - amin.z);
            
            if (overlap_x < overlap_y && overlap_x < overlap_z) {
                c->normal = (Vec3){amin.x < bmin.x ? -1 : 1, 0, 0};
                c->penetration = overlap_x;
            } else if (overlap_y < overlap_z) {
                c->normal = (Vec3){0, amin.y < bmin.y ? -1 : 1, 0};
                c->penetration = overlap_y;
            } else {
                c->normal = (Vec3){0, 0, amin.z < bmin.z ? -1 : 1};
                c->penetration = overlap_z;
            }
            
            // Contact point (approximate center of overlap)
            c->point.x = (fmaxf(amin.x, bmin.x) + fminf(amax.x, bmax.x)) * 0.5f;
            c->point.y = (fmaxf(amin.y, bmin.y) + fminf(amax.y, bmax.y)) * 0.5f;
            c->point.z = (fmaxf(amin.z, bmin.z) + fminf(amax.z, bmax.z)) * 0.5f;
        }
    }
    
    // Resolve contacts (simple impulse-based)
    for (int iter = 0; iter < 4; iter++) {
        for (int i = 0; i < num_contacts; i++) {
            Contact* c = &contacts[i];
            RigidBody* a = c->a;
            RigidBody* b = c->b;
            
            // Relative velocity at contact point
            Vec3 rv = {b->vel.x - a->vel.x, b->vel.y - a->vel.y, b->vel.z - a->vel.z};
            
            // Velocity along normal
            float vel_along_normal = rv.x * c->normal.x + rv.y * c->normal.y + rv.z * c->normal.z;
            
            // Don't resolve if separating
            if (vel_along_normal > 0) continue;
            
            // Restitution
            float e = fminf(a->restitution, b->restitution);
            
            // Impulse scalar
            float j = -(1 + e) * vel_along_normal;
            j /= a->inv_mass + b->inv_mass;
            
            // Apply impulse
            Vec3 impulse = {j * c->normal.x, j * c->normal.y, j * c->normal.z};
            
            if (!a->is_static) {
                a->vel.x -= impulse.x * a->inv_mass;
                a->vel.y -= impulse.y * a->inv_mass;
                a->vel.z -= impulse.z * a->inv_mass;
            }
            if (!b->is_static) {
                b->vel.x += impulse.x * b->inv_mass;
                b->vel.y += impulse.y * b->inv_mass;
                b->vel.z += impulse.z * b->inv_mass;
            }
            
            // Position correction (penetration resolution)
            float percent = 0.2f; // Baumgarte
            float slop = 0.01f;
            float correction = fmaxf(c->penetration - slop, 0) / (a->inv_mass + b->inv_mass) * percent;
            
            Vec3 corr = {correction * c->normal.x, correction * c->normal.y, correction * c->normal.z};
            
            if (!a->is_static) {
                a->pos.x -= corr.x * a->inv_mass;
                a->pos.y -= corr.y * a->inv_mass;
                a->pos.z -= corr.z * a->inv_mass;
            }
            if (!b->is_static) {
                b->pos.x += corr.x * b->inv_mass;
                b->pos.y += corr.y * b->inv_mass;
                b->pos.z += corr.z * b->inv_mass;
            }
        }
    }
}

// Raycast for physgun
int physics_raycast(Vec3 origin, Vec3 dir, float max_dist, RaycastHit* hit) {
    float closest = max_dist;
    int hit_any = 0;
    
    for (int i = 0; i < num_bodies; i++) {
        RigidBody* b = &bodies[i];
        if (!b->active) continue;
        
        // AABB raycast (slab method)
        Vec3 min = {b->pos.x - b->size.x/2, b->pos.y - b->size.y/2, b->pos.z - b->size.z/2};
        Vec3 max = {b->pos.x + b->size.x/2, b->pos.y + b->size.y/2, b->pos.z + b->size.z/2};
        
        float tmin = -1e30f, tmax = 1e30f;
        
        for (int axis = 0; axis < 3; axis++) {
            float o = (&origin.x)[axis];
            float d = (&dir.x)[axis];
            float mn = (&min.x)[axis];
            float mx = (&max.x)[axis];
            
            if (fabsf(d) < 0.0001f) {
                if (o < mn || o > mx) { tmin = 1; tmax = 0; break; }
            } else {
                float t1 = (mn - o) / d;
                float t2 = (mx - o) / d;
                if (t1 > t2) { float tmp = t1; t1 = t2; t2 = tmp; }
                if (t1 > tmin) tmin = t1;
                if (t2 < tmax) tmax = t2;
                if (tmin > tmax) break;
            }
        }
        
        if (tmin <= tmax && tmin >= 0 && tmin < closest) {
            closest = tmin;
            hit_any = 1;
        }
    }
    
    if (hit_any && hit) {
        hit->distance = closest;
        hit->point.x = origin.x + dir.x * closest;
        hit->point.y = origin.y + dir.y * closest;
        hit->point.z = origin.z + dir.z * closest;
        // Find which body was hit (simplified - would need to re-check)
        for (int i = 0; i < num_bodies; i++) {
            RigidBody* b = &bodies[i];
            if (!b->active) continue;
            Vec3 min = {b->pos.x - b->size.x/2, b->pos.y - b->size.y/2, b->pos.z - b->size.z/2};
            Vec3 max = {b->pos.x + b->size.x/2, b->pos.y + b->size.y/2, b->pos.z + b->size.z/2};
            if (hit->point.x >= min.x && hit->point.x <= max.x &&
                hit->point.y >= min.y && hit->point.y <= max.y &&
                hit->point.z >= min.z && hit->point.z <= max.z) {
                hit->body = b;
                break;
            }
        }
    }
    
    return hit_any;
}

RigidBody* physics_get_body(int index) {
    if (index >= 0 && index < num_bodies && bodies[index].active) {
        return &bodies[index];
    }
    return NULL;
}

int physics_get_num_bodies() {
    return num_bodies;
}
