#include <pspkernel.h>
#include <stdarg.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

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

// Simple 3D vector
typedef struct {
    float x, y, z;
} Vec3;

// Camera
typedef struct {
    Vec3 pos;
    Vec3 rot;  // pitch, yaw, roll
} Camera;

Camera camera = {
    .pos = {0.0f, 0.0f, -5.0f},
    .rot = {0.0f, 0.0f, 0.0f}
};

// Box for test scene
typedef struct {
    Vec3 pos;
    Vec3 size;
    unsigned int color;
} Box;

#define MAX_BOXES 10
Box boxes[MAX_BOXES];
int num_boxes = 0;

// Frame timing
static uint64_t last_tick = 0;
static int frame_count = 0;
static float fps = 0.0f;

// Forward declarations
void init_gu();
void init_scene();
void handle_input();
void update_camera();
void render_frame();
void draw_box(const Box* box);
void draw_floor();
void debug_print(const char* fmt, ...);

int main() {
    // Initialize PSP
    pspDebugScreenInit();
    
    // Initialize GU (Graphics Unit)
    init_gu();
    
    // Initialize test scene
    init_scene();
    
    // Setup controls
    SceCtrlData ctrl;
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    
    // Main loop
    int running = 1;
    while (running) {
        // Read controls
        sceCtrlReadBufferPositive(&ctrl, 1);
        
        // Check for exit
        if (ctrl.Buttons & PSP_CTRL_START) {
            running = 0;
        }
        
        handle_input(&ctrl);
        update_camera();
        render_frame();
        
        // FPS calculation
        frame_count++;
        uint64_t current_tick = sceKernelGetSystemTimeWide();
        if (current_tick - last_tick >= 1000000) {
            fps = frame_count * 1000000.0f / (current_tick - last_tick);
            frame_count = 0;
            last_tick = current_tick;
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
    // Create test boxes (5 boxes like a room with props)
    num_boxes = 5;
    
    // Floor (large flat box)
    boxes[0] = (Box){
        .pos = {0.0f, -2.5f, 0.0f},
        .size = {10.0f, 0.5f, 10.0f},
        .color = 0xFF404040
    };
    
    // Back wall
    boxes[1] = (Box){
        .pos = {0.0f, 2.5f, 10.0f},
        .size = {10.0f, 5.0f, 0.5f},
        .color = 0xFF303050
    };
    
    // Left wall
    boxes[2] = (Box){
        .pos = {-10.0f, 2.5f, 0.0f},
        .size = {0.5f, 5.0f, 10.0f},
        .color = 0xFF503030
    };
    
    // Right wall
    boxes[3] = (Box){
        .pos = {10.0f, 2.5f, 0.0f},
        .size = {0.5f, 5.0f, 10.0f},
        .color = 0xFF305030
    };
    
    // A prop box in the middle
    boxes[4] = (Box){
        .pos = {0.0f, -1.5f, 2.0f},
        .size = {1.0f, 1.0f, 1.0f},
        .color = 0xFFFF8000
    };
}

void handle_input(SceCtrlData* ctrl) {
    float move_speed = 0.1f;
    float turn_speed = 0.03f;
    
    // Analog nub for movement
    int lx = ctrl->Lx - 128;
    int ly = ctrl->Ly - 128;
    
    // Deadzone
    if (lx > 20 || lx < -20) {
        float strafe = lx / 128.0f * move_speed;
        // Strafe left/right relative to camera yaw
        camera.pos.x += sinf(camera.rot.y) * strafe;
        camera.pos.z += cosf(camera.rot.y) * strafe;
    }
    if (ly > 20 || ly < -20) {
        float forward = -ly / 128.0f * move_speed;
        // Move forward/back relative to camera yaw
        camera.pos.x += sinf(camera.rot.y) * forward;
        camera.pos.z += cosf(camera.rot.y) * forward;
    }
    
    // D-Pad for looking
    if (ctrl->Buttons & PSP_CTRL_LEFT) {
        camera.rot.y -= turn_speed;
    }
    if (ctrl->Buttons & PSP_CTRL_RIGHT) {
        camera.rot.y += turn_speed;
    }
    if (ctrl->Buttons & PSP_CTRL_UP) {
        camera.rot.x -= turn_speed;
        if (camera.rot.x < -1.5f) camera.rot.x = -1.5f;
    }
    if (ctrl->Buttons & PSP_CTRL_DOWN) {
        camera.rot.x += turn_speed;
        if (camera.rot.x > 1.5f) camera.rot.x = 1.5f;
    }
    
    // Cross = jump (simple)
    if (ctrl->Buttons & PSP_CTRL_CROSS) {
        camera.pos.y += 0.2f;
    }
    
    // Circle = crouch
    if (ctrl->Buttons & PSP_CTRL_CIRCLE) {
        camera.pos.y -= 0.1f;
        if (camera.pos.y < -1.5f) camera.pos.y = -1.5f;
    }
    
    // L/R triggers for up/down
    if (ctrl->Buttons & PSP_CTRL_LTRIGGER) {
        camera.pos.y += 0.1f;
    }
    if (ctrl->Buttons & PSP_CTRL_RTRIGGER) {
        camera.pos.y -= 0.1f;
        if (camera.pos.y < -1.5f) camera.pos.y = -1.5f;
    }
}

void update_camera() {
    // Camera matrix is set in render_frame
}

void render_frame() {
    sceGuStart(GU_DIRECT, framebuffer[frame_count % 2]);
    
    // Clear screen
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);
    
    // Set up projection matrix
    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(75.0f, 480.0f / 272.0f, 0.1f, 100.0f);
    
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
    
    // Draw all boxes
    for (int i = 0; i < num_boxes; i++) {
        draw_box(&boxes[i]);
    }
    
    // Draw debug info
    debug_print("FPS: %.1f", fps);
    debug_print("Pos: %.1f %.1f %.1f", camera.pos.x, camera.pos.y, camera.pos.z);
    debug_print("Rot: %.2f %.2f", camera.rot.x, camera.rot.y);
    debug_print("Boxes: %d", num_boxes);
    debug_print("Controls: Nub=Move, DPad=Look, Cross=Jump, Circle=Crouch, L/R=Up/Down, START=Exit");
    
    sceGuFinish();
    sceGuSync(0, 0);
    
    // Swap buffers
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

void draw_box(const Box* box) {
    // Set model matrix for this box
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();
    
    ScePspFVector3 pos = {box->pos.x, box->pos.y, box->pos.z};
    sceGumTranslate(&pos);
    
    ScePspFVector3 scale = {box->size.x, box->size.y, box->size.z};
    sceGumScale(&scale);
    
    // Tell GU about the matrix
    sceGumMatrixMode(GU_MODEL);
    sceGumUpdateMatrix();
    
    // Draw cube - 6 faces, 2 triangles each = 12 triangles = 36 vertices
    // Using immediate mode for simplicity
    Vertex vertices[36];
    int vi = 0;
    
    float s = 0.5f;  // half-size (model matrix scales)
    
    // Colors for each face
    unsigned int face_colors[6] = {
        box->color,           // front
        box->color & 0xFFE0E0E0,  // back (slightly darker)
        box->color & 0xFFD0D0D0,  // left
        box->color & 0xFFD0D0D0,  // right
        box->color & 0xFFC0C0C0,  // top
        box->color & 0xFFB0B0B0   // bottom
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

void debug_print(const char* fmt, ...) {
    char buffer[256];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    pspDebugScreenSetXY(0, frame_count % 30);
    pspDebugScreenPrintf("%s\n", buffer);
}
