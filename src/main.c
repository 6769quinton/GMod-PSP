#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include "math.h"
#include "physics.h"

PSP_MODULE_INFO("GModPSP", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(20480);

// Screen dimensions
#define SCREEN_WIDTH  480
#define SCREEN_HEIGHT 272

// Framebuffer
static unsigned int __attribute__((aligned(16))) framebuffer[2][SCREEN_WIDTH * SCREEN_HEIGHT];
static unsigned int __attribute__((aligned(16))) depthbuffer[SCREEN_WIDTH * SCREEN_HEIGHT];

// Vertex structure
typedef struct {
    float x, y, z;
    float u, v;
    unsigned int color;
} Vertex;

// Tool modes
typedef enum {
    TOOL_PHYSGUN,
    TOOL_TOOLGUN,
    TOOL_WEAPON_CROWBAR,
    TOOL_WEAPON_PISTOL,
    TOOL_WEAPON_SMG,
    TOOL_MAX
} ToolMode;

const char* tool_names[] = {
    "Physgun",
    "Tool Gun",
    "Crowbar",
    "Pistol",
    "SMG"
};

// Camera
typedef struct {
    Vec3 pos;
    Vec3 rot;  // pitch, yaw, roll
} Camera;

Camera camera = {
    .pos = {0.0f, 1.7f, -5.0f},
    .rot = {0.0f, 0.0f, 0.0f}
};

// Spawnable props
typedef struct {
    const char* name;
    Vec3 size;
    unsigned int color;
    float mass;
} PropType;

PropType prop_types[] = {
    {"Cube", {1.0f, 1.0f, 1.0f}, 0xFFFF8000, 10.0f},
    {"Tall Box", {0.5f, 2.0f, 0.5f}, 0xFF80FF00, 5.0f},
    {"Wide Box", {2.0f, 0.5f, 2.0f}, 0xFF00FFFF, 20.0f},
    {"Plank", {2.0f, 0.2f, 0.5f}, 0xFF804000, 2.0f},
    {"Sphere (Box)", {0.8f, 0.8f, 0.8f}, 0xFFFF0080, 8.0f},
};
#define NUM_PROP_TYPES (sizeof(prop_types)/sizeof(prop_types[0]))

// Game state
ToolMode current_tool = TOOL_PHYSGUN;
int show_spawn_menu = 0;
int spawn_menu_selection = 0;
RigidBody* grabbed_body = NULL;
Vec3 grab_offset = {0, 0, 0};
float grab_distance = 0.0f;

// Frame timing
static uint64_t last_tick = 0;
static int frame_count = 0;
static float fps = 0.0f;
static float dt = 1.0f/60.0f;

// Forward declarations
void init_gu();
void init_scene();
void handle_input(SceCtrlData* ctrl);
void update_camera();
void render_frame();
void draw_box(const Vec3* pos, const Vec3* size, unsigned int color);
void draw_crosshair();
void debug_print(const char* fmt, ...);
void spawn_prop(int type_index);
void physgun_update();
void toolgun_update();
void weapon_update();

int main() {
    // Initialize PSP
    pspDebugScreenInit();
    
    // Initialize GU (Graphics Unit)
    init_gu();
    
    // Initialize physics
    physics_init();
    
    // Initialize test scene
    init_scene();
    
    // Setup controls
    SceCtrlData ctrl;
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    
    last_tick = sceKernelGetSystemTimeWide();
    
    // Main loop
    int running = 1;
    while (running) {
        // Read controls
        sceCtrlReadBufferPositive(&ctrl, 1);
        
        // Calculate delta time
        uint64_t current_tick = sceKernelGetSystemTimeWide();
        dt = (current_tick - last_tick) / 1000000.0f;
        last_tick = current_tick;
        if (dt > 0.1f) dt = 0.1f; // Clamp
        
        // Check for exit
        if (ctrl.Buttons & PSP_CTRL_START) {
            running = 0;
        }
        
        handle_input(&ctrl);
        update_camera();
        
        // Tool-specific updates
        switch (current_tool) {
            case TOOL_PHYSGUN:
                physgun_update();
                break;
            case TOOL_TOOLGUN:
                toolgun_update();
                break;
            default:
                weapon_update();
                break;
        }
        
        // Step physics
        physics_step(dt);
        
        render_frame();
        
        // FPS calculation
        frame_count++;
        if (current_tick - last_tick >= 1000000) {
            fps = frame_count * 1000000.0f / (current_tick - last_tick);
            frame_count = 0;
        }
    }
    
    sceGuTerm();
    sceKernelExitGame();
    return 0;
}

void init_gu() {
    // Set up framebuffers
    void* fbp0 = (void*)framebuffer[0];
    void* fbp1 = (void*)framebuffer[1];
    void* dbp = (void*)depthbuffer;
    
    sceGuInit();
    
    // Double buffered rendering
    sceGuStart(GU_DIRECT, fbp0);
    sceGuDrawBuffer(GU_PSM_5650, fbp0, SCREEN_WIDTH);
    sceGuDispBuffer(SCREEN_WIDTH, SCREEN_HEIGHT, fbp1, SCREEN_WIDTH);
    sceGuDepthBuffer(dbp, SCREEN_WIDTH);
    
    // Viewport
    sceGuOffset(2048 - (SCREEN_WIDTH / 2), 2048 - (SCREEN_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);
    
    // Depth settings
    sceGuDepthRange(65535, 0);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CW);
    
    // Scissor test
    sceGuScissor(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);
    
    // Blending
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);
    
    // Texture settings (for later)
    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_5650, 0, 0, GU_FALSE);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);
    
    // Lighting (disabled for now)
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_LIGHT0);
    
    // Fog (disabled for now)
    sceGuDisable(GU_FOG);
    
    // Clear color (dark blue)
    sceGuClearColor(0xFF001030);
    sceGuClearDepth(0);
    
    sceGuFinish();
    sceGuSync(0, 0);
    
    // Wait for first vsync
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void init_scene() {
    // Create static world geometry (room)
    // Floor
    physics_create_body((Vec3){0.0f, -0.25f, 0.0f}, (Vec3){20.0f, 0.5f, 20.0f}, 0.0f, 1);
    // Back wall
    physics_create_body((Vec3){0.0f, 4.75f, 10.0f}, (Vec3){20.0f, 10.0f, 0.5f}, 0.0f, 1);
    // Left wall
    physics_create_body((Vec3){-10.0f, 4.75f, 0.0f}, (Vec3){0.5f, 10.0f, 20.0f}, 0.0f, 1);
    // Right wall
    physics_create_body((Vec3){10.0f, 4.75f, 0.0f}, (Vec3){0.5f, 10.0f, 20.0f}, 0.0f, 1);
    // Front wall (with gap for "door")
    physics_create_body((Vec3){-6.0f, 4.75f, -10.0f}, (Vec3){8.0f, 10.0f, 0.5f}, 0.0f, 1);
    physics_create_body((Vec3){6.0f, 4.75f, -10.0f}, (Vec3){8.0f, 10.0f, 0.5f}, 0.0f, 1);
    // Ceiling
    physics_create_body((Vec3){0.0f, 9.75f, 0.0f}, (Vec3){20.0f, 0.5f, 20.0f}, 0.0f, 1);
    
    // Spawn some initial props
    physics_create_body((Vec3){-2.0f, 1.0f, 2.0f}, (Vec3){1.0f, 1.0f, 1.0f}, 10.0f, 0);
    physics_create_body((Vec3){2.0f, 1.0f, 2.0f}, (Vec3){0.5f, 2.0f, 0.5f}, 5.0f, 0);
    physics_create_body((Vec3){0.0f, 2.0f, -2.0f}, (Vec3){2.0f, 0.2f, 0.5f}, 2.0f, 0);
    physics_create_body((Vec3){-3.0f, 1.0f, -3.0f}, (Vec3){0.8f, 0.8f, 0.8f}, 8.0f, 0);
    physics_create_body((Vec3){3.0f, 1.0f, -3.0f}, (Vec3){2.0f, 0.5f, 2.0f}, 20.0f, 0);
}

void handle_input(SceCtrlData* ctrl) {
    static unsigned int last_buttons = 0;
    unsigned int pressed = ctrl->Buttons & ~last_buttons;
    last_buttons = ctrl->Buttons;
    
    float move_speed = 3.0f;
    float turn_speed = 2.0f;
    
    // Analog nub for movement
    int lx = ctrl->Lx - 128;
    int ly = ctrl->Ly - 128;
    
    // Deadzone
    if (lx > 20 || lx < -20) {
        float strafe = lx / 128.0f * move_speed * dt;
        camera.pos.x += sinf(camera.rot.y) * strafe;
        camera.pos.z += cosf(camera.rot.y) * strafe;
    }
    if (ly > 20 || ly < -20) {
        float forward = -ly / 128.0f * move_speed * dt;
        camera.pos.x += sinf(camera.rot.y) * forward;
        camera.pos.z += cosf(camera.rot.y) * forward;
    }
    
    // D-Pad for looking
    if (ctrl->Buttons & PSP_CTRL_LEFT) {
        camera.rot.y -= turn_speed * dt;
    }
    if (ctrl->Buttons & PSP_CTRL_RIGHT) {
        camera.rot.y += turn_speed * dt;
    }
    if (ctrl->Buttons & PSP_CTRL_UP) {
        camera.rot.x -= turn_speed * dt;
        if (camera.rot.x < -1.5f) camera.rot.x = -1.5f;
    }
    if (ctrl->Buttons & PSP_CTRL_DOWN) {
        camera.rot.x += turn_speed * dt;
        if (camera.rot.x > 1.5f) camera.rot.x = 1.5f;
    }
    
    // Cross = jump
    if (ctrl->Buttons & PSP_CTRL_CROSS) {
        camera.pos.y += 5.0f * dt;
    }
    
    // Circle = crouch
    if (ctrl->Buttons & PSP_CTRL_CIRCLE) {
        camera.pos.y -= 3.0f * dt;
        if (camera.pos.y < 0.5f) camera.pos.y = 0.5f;
    }
    
    // L/R triggers for up/down (noclip style)
    if (ctrl->Buttons & PSP_CTRL_LTRIGGER) {
        camera.pos.y += 3.0f * dt;
    }
    if (ctrl->Buttons & PSP_CTRL_RTRIGGER) {
        camera.pos.y -= 3.0f * dt;
        if (camera.pos.y < 0.5f) camera.pos.y = 0.5f;
    }
    
    // Tool selection - D-Pad diagonals or face buttons
    if (pressed & PSP_CTRL_TRIANGLE) {
        show_spawn_menu = !show_spawn_menu;
    }
    
    if (pressed & PSP_CTRL_SQUARE) {
        // Cycle tools
        current_tool = (current_tool + 1) % TOOL_MAX;
        // Release grabbed object when switching tools
        grabbed_body = NULL;
    }
    
    // Select tool directly
    if (pressed & PSP_CTRL_SELECT) {
        current_tool = TOOL_PHYSGUN;
        grabbed_body = NULL;
    }
    
    // Spawn menu navigation
    if (show_spawn_menu) {
        if (pressed & PSP_CTRL_UP) {
            spawn_menu_selection = (spawn_menu_selection - 1 + NUM_PROP_TYPES) % NUM_PROP_TYPES;
        }
        if (pressed & PSP_CTRL_DOWN) {
            spawn_menu_selection = (spawn_menu_selection + 1) % NUM_PROP_TYPES;
        }
        if (pressed & PSP_CTRL_CROSS) {
            spawn_prop(spawn_menu_selection);
            show_spawn_menu = 0;
        }
        if (pressed & PSP_CTRL_CIRCLE || pressed & PSP_CTRL_TRIANGLE) {
            show_spawn_menu = 0;
        }
    }
    
    // Fire/Use - Cross (when not in spawn menu)
    if (pressed & PSP_CTRL_CROSS && !show_spawn_menu) {
        // Tool primary fire
        switch (current_tool) {
            case TOOL_WEAPON_CROWBAR:
            case TOOL_WEAPON_PISTOL:
            case TOOL_WEAPON_SMG:
                weapon_update();
                break;
        }
    }
}

void update_camera() {
    // Camera matrix is set in render_frame
}

void physgun_update() {
    SceCtrlData ctrl;
    sceCtrlReadBufferPositive(&ctrl, 1);
    
    // Primary fire (Cross) - grab object
    if (ctrl.Buttons & PSP_CTRL_CROSS) {
        if (!grabbed_body) {
            // Raycast from camera
            Vec3 forward = {
                sinf(camera.rot.y) * cosf(camera.rot.x),
                sinf(camera.rot.x),
                cosf(camera.rot.y) * cosf(camera.rot.x)
            };
            
            RaycastHit hit;
            if (physics_raycast(camera.pos, forward, 100.0f, &hit)) {
                if (hit.body && !hit.body->is_static) {
                    grabbed_body = hit.body;
                    grab_distance = hit.distance;
                    // Calculate offset from body center to grab point
                    grab_offset.x = hit.point.x - hit.body->pos.x;
                    grab_offset.y = hit.point.y - hit.body->pos.y;
                    grab_offset.z = hit.point.z - hit.body->pos.z;
                    // Zero velocity when grabbed
                    grabbed_body->vel = (Vec3){0, 0, 0};
                    grabbed_body->ang_vel = (Vec3){0, 0, 0};
                }
            }
        } else {
            // Hold object at fixed distance in front of camera
            Vec3 forward = {
                sinf(camera.rot.y) * cosf(camera.rot.x),
                sinf(camera.rot.x),
                cosf(camera.rot.y) * cosf(camera.rot.x)
            };
            
            Vec3 target_pos = {
                camera.pos.x + forward.x * grab_distance,
                camera.pos.y + forward.y * grab_distance,
                camera.pos.z + forward.z * grab_distance
            };
            
            // Spring towards target
            float spring_k = 50.0f;
            float damper = 10.0f;
            
            Vec3 diff = {
                target_pos.x - grabbed_body->pos.x,
                target_pos.y - grabbed_body->pos.y,
                target_pos.z - grabbed_body->pos.z
            };
            
            grabbed_body->vel.x = diff.x * spring_k - grabbed_body->vel.x * damper;
            grabbed_body->vel.y = diff.y * spring_k - grabbed_body->vel.y * damper;
            grabbed_body->vel.z = diff.z * spring_k - grabbed_body->vel.z * damper;
            
            // Rotate with camera (optional - scroll wheel would be better but no mouse)
            if (ctrl.Buttons & PSP_CTRL_LEFT) {
                grabbed_body->ang_vel.y += 5.0f;
            }
            if (ctrl->Buttons & PSP_CTRL_RIGHT) {
                grabbed_body->ang_vel.y -= 5.0f;
            }
            if (ctrl->Buttons & PSP_CTRL_UP) {
                grabbed_body->ang_vel.x += 5.0f;
            }
            if (ctrl->Buttons & PSP_CTRL_DOWN) {
                grabbed_body->ang_vel.x -= 5.0f;
            }
        }
    } else {
        // Release
        grabbed_body = NULL;
    }
    
    // Secondary fire (Square) - punt/throw
    static int last_square = 0;
    int square_pressed = (ctrl.Buttons & PSP_CTRL_SQUARE) && !last_square;
    last_square = ctrl.Buttons & PSP_CTRL_SQUARE;
    
    if (square_pressed && grabbed_body) {
        Vec3 forward = {
            sinf(camera.rot.y) * cosf(camera.rot.x),
            sinf(camera.rot.x),
            cosf(camera.rot.y) * cosf(camera.rot.x)
        };
        grabbed_body->vel.x = forward.x * 30.0f;
        grabbed_body->vel.y = forward.y * 30.0f;
        grabbed_body->vel.z = forward.z * 30.0f;
        grabbed_body = NULL;
    }
}

void toolgun_update() {
    // Tool gun - secondary fire opens context menu (simplified)
    // For now, just show spawn menu on Triangle
}

void weapon_update() {
    // Simple raycast weapons
    SceCtrlData ctrl;
    sceCtrlReadBufferPositive(&ctrl, 1);
    
    if (ctrl.Buttons & PSP_CTRL_CROSS) {
        Vec3 forward = {
            sinf(camera.rot.y) * cosf(camera.rot.x),
            sinf(camera.rot.x),
            cosf(camera.rot.y) * cosf(camera.rot.x)
        };
        
        RaycastHit hit;
        float range = (current_tool == TOOL_WEAPON_CROWBAR) ? 2.0f : 100.0f;
        float damage = (current_tool == TOOL_WEAPON_CROWBAR) ? 25.0f : 
                       (current_tool == TOOL_WEAPON_PISTOL) ? 10.0f : 5.0f;
        
        if (physics_raycast(camera.pos, forward, range, &hit)) {
            if (hit.body && !hit.body->is_static) {
                // Apply impulse
                hit.body->vel.x += forward.x * damage * 0.5f;
                hit.body->vel.y += forward.y * damage * 0.5f;
                hit.body->vel.z += forward.z * damage * 0.5f;
            }
        }
    }
}

void spawn_prop(int type_index) {
    if (type_index < 0 || type_index >= NUM_PROP_TYPES) return;
    
    PropType* pt = &prop_types[type_index];
    
    // Spawn in front of camera
    Vec3 forward = {
        sinf(camera.rot.y) * cosf(camera.rot.x),
        sinf(camera.rot.x),
        cosf(camera.rot.y) * cosf(camera.rot.x)
    };
    
    Vec3 spawn_pos = {
        camera.pos.x + forward.x * 3.0f,
        camera.pos.y + forward.y * 3.0f + 1.0f,
        camera.pos.z + forward.z * 3.0f
    };
    
    physics_create_body(spawn_pos, pt->size, pt->mass, 0);
}

void render_frame() {
    int fb_idx = frame_count % 2;
    sceGuStart(GU_DIRECT, framebuffer[fb_idx]);
    
    // Clear screen
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    
    // Set up projection matrix
    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(75.0f, 480.0f / 272.0f, 0.1f, 200.0f);
    
    // Set up view matrix
    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();
    
    // Camera rotation (pitch, yaw)
    ScePspFVector3 rot = {camera.rot.x, camera.rot.y, 0.0f};
    sceGumRotateXYZ(&rot);
    
    // Camera translation
    ScePspFVector3 pos = {camera.pos.x, camera.pos.y, camera.pos.z};
    sceGumTranslate(&pos);
    
    // Set model matrix
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
    
    // Draw all physics bodies
    for (int i = 0; i < physics_get_num_bodies(); i++) {
        RigidBody* body = physics_get_body(i);
        if (body && body->active) {
            unsigned int color = 0xFF808080; // Default gray for static
            if (!body->is_static) {
                color = 0xFFFF8000; // Orange for dynamic
                if (body == grabbed_body) {
                    color = 0xFF00FF00; // Green when grabbed
                }
            }
            
            // Draw box at body position
            sceGumMatrixMode(GU_MODEL);
            sceGumLoadIdentity();
            
            ScePspFVector3 bpos = {body->pos.x, body->pos.y, body->pos.z};
            sceGumTranslate(&bpos);
            
            ScePspFVector3 scale = {body->size.x, body->size.y, body->size.z};
            sceGumScale(&scale);
            
            draw_box(&body->pos, &body->size, color);
        }
    }
    
    // Draw crosshair
    draw_crosshair();
    
    // Draw spawn menu if open
    if (show_spawn_menu) {
        // Draw menu background (simple overlay via debug screen)
        pspDebugScreenSetXY(30, 2);
        pspDebugScreenPrintf("=== SPAWN MENU (Up/Down, Cross=Select, Circle=Cancel) ===");
        for (int i = 0; i < NUM_PROP_TYPES; i++) {
            pspDebugScreenSetXY(32, 4 + i);
            if (i == spawn_menu_selection) {
                pspDebugScreenPrintf("> %s", prop_types[i].name);
            } else {
                pspDebugScreenPrintf("  %s", prop_types[i].name);
            }
        }
    }
    
    // Debug overlay
    pspDebugScreenSetXY(0, 0);
    pspDebugScreenPrintf("FPS: %.1f  Tool: %s  Bodies: %d", fps, tool_names[current_tool], physics_get_num_bodies());
    pspDebugScreenSetXY(0, 1);
    pspDebugScreenPrintf("Pos: %.1f %.1f %.1f  Rot: %.2f %.2f", camera.pos.x, camera.pos.y, camera.pos.z, camera.rot.x, camera.rot.y);
    if (grabbed_body) {
        pspDebugScreenSetXY(0, 2);
        pspDebugScreenPrintf("GRABBED: Dist=%.1f", grab_distance);
    }
    
    sceGuFinish();
    sceGuSync(0, 0);
    
    // Swap buffers
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

void draw_box(const Vec3* pos, const Vec3* size, unsigned int color) {
    // Tell GU about the matrix
    sceGumMatrixMode(GU_MODEL);
    sceGumUpdateMatrix();
    
    // Draw cube - 6 faces, 2 triangles each = 12 triangles = 36 vertices
    Vertex vertices[36];
    int vi = 0;
    
    float s = 0.5f;  // half-size (model matrix scales)
    
    // Colors for each face
    unsigned int face_colors[6] = {
        color,                  // front
        color & 0xFFE0E0E0,     // back (slightly darker)
        color & 0xFFD0D0D0,     // left
        color & 0xFFD0D0D0,     // right
        color & 0xFFC0C0C0,     // top
        color & 0xFFB0B0B0      // bottom
    };
    
    // Front face (z = +s)
    vertices[vi++] = (Vertex){-s, -s,  s, 0, 1, face_colors[0]};
    vertices[vi++] = (Vertex){ s, -s,  s, 1, 1, face_colors[0]};
    vertices[vi++] = (Vertex){ s,  s,  s, 1, 0, face_colors[0]};
    vertices[vi++] = (Vertex){ s,  s,  s, 1, 0, face_colors[0]};
    vertices[vi++] = (Vertex){-s,  s,  s, 0, 0, face_colors[0]};
    vertices[vi++] = (Vertex){-s, -s,  s, 0, 1, face_colors[0]};
    
    // Back face (z = -s)
    vertices[vi++] = (Vertex){ s, -s, -s, 0, 1, face_colors[1]};
    vertices[vi++] = (Vertex){-s, -s, -s, 1, 1, face_colors[1]};
    vertices[vi++] = (Vertex){-s,  s, -s, 1, 0, face_colors[1]};
    vertices[vi++] = (Vertex){-s,  s, -s, 1, 0, face_colors[1]};
    vertices[vi++] = (Vertex){ s,  s, -s, 0, 0, face_colors[1]};
    vertices[vi++] = (Vertex){ s, -s, -s, 0, 1, face_colors[1]};
    
    // Left face (x = -s)
    vertices[vi++] = (Vertex){-s, -s, -s, 0, 1, face_colors[2]};
    vertices[vi++] = (Vertex){-s, -s,  s, 1, 1, face_colors[2]};
    vertices[vi++] = (Vertex){-s,  s,  s, 1, 0, face_colors[2]};
    vertices[vi++] = (Vertex){-s,  s,  s, 1, 0, face_colors[2]};
    vertices[vi++] = (Vertex){-s,  s, -s, 0, 0, face_colors[2]};
    vertices[vi++] = (Vertex){-s, -s, -s, 0, 1, face_colors[2]};
    
    // Right face (x = +s)
    vertices[vi++] = (Vertex){ s, -s,  s, 0, 1, face_colors[3]};
    vertices[vi++] = (Vertex){ s, -s, -s, 1, 1, face_colors[3]};
    vertices[vi++] = (Vertex){ s,  s, -s, 1, 0, face_colors[3]};
    vertices[vi++] = (Vertex){ s,  s, -s, 1, 0, face_colors[3]};
    vertices[vi++] = (Vertex){ s,  s,  s, 0, 0, face_colors[3]};
    vertices[vi++] = (Vertex){ s, -s,  s, 0, 1, face_colors[3]};
    
    // Top face (y = +s)
    vertices[vi++] = (Vertex){-s,  s,  s, 0, 1, face_colors[4]};
    vertices[vi++] = (Vertex){ s,  s,  s, 1, 1, face_colors[4]};
    vertices[vi++] = (Vertex){ s,  s, -s, 1, 0, face_colors[4]};
    vertices[vi++] = (Vertex){ s,  s, -s, 1, 0, face_colors[4]};
    vertices[vi++] = (Vertex){-s,  s, -s, 0, 0, face_colors[4]};
    vertices[vi++] = (Vertex){-s,  s,  s, 0, 1, face_colors[4]};
    
    // Bottom face (y = -s)
    vertices[vi++] = (Vertex){-s, -s, -s, 0, 1, face_colors[5]};
    vertices[vi++] = (Vertex){ s, -s, -s, 1, 1, face_colors[5]};
    vertices[vi++] = (Vertex){ s, -s,  s, 1, 0, face_colors[5]};
    vertices[vi++] = (Vertex){ s, -s,  s, 1, 0, face_colors[5]};
    vertices[vi++] = (Vertex){-s, -s,  s, 0, 0, face_colors[5]};
    vertices[vi++] = (Vertex){-s, -s, -s, 0, 1, face_colors[5]};
    
    // Submit to GU
    sceGuDrawArray(GU_TRIANGLES, GU_VERTEX_32BITF | GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_TRANSFORM_3D, 
                   36, 0, vertices);
}

void draw_crosshair() {
    // Simple crosshair using 2D drawing (we'll use debug screen for simplicity)
    // In a real implementation, this would use sceGuDrawArray with 2D vertices
    pspDebugScreenSetXY(28, 13);
    pspDebugScreenPrintf("+");
}

void debug_print(const char* fmt, ...) {
    char buffer[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    pspDebugScreenSetXY(0, 20 + (frame_count % 10));
    pspDebugScreenPrintf("%s\n", buffer);
}
