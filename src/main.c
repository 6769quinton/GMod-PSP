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

// ============================================================
// GAME STATES
// ============================================================
typedef enum {
    STATE_MAIN_MENU,
    STATE_MAP_SELECTION,
    STATE_GAMEPLAY,
    STATE_PAUSE_MENU,
    STATE_CONTROLS_MENU,
    STATE_OPTIONS_MENU,
} GameState;

GameState current_state = STATE_MAIN_MENU;
GameState previous_state = STATE_MAIN_MENU;

// ============================================================
// CAMERA
// ============================================================
typedef struct {
    Vec3 pos;
    Vec3 rot;  // pitch, yaw, roll
    int noclip;
    int flying;
} Camera;

Camera camera = {
    .pos = {0.0f, 1.7f, -5.0f},
    .rot = {0.0f, 0.0f, 0.0f},
    .noclip = 0,
    .flying = 0
};

// ============================================================
// TOOL MODES
// ============================================================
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

// Tool Gun modes
typedef enum {
    TOOLGUN_WELD,
    TOOLGUN_UNWELD,
    TOOLGUN_FREEZE,
    TOOLGUN_UNFREEZE,
    TOOLGUN_REMOVER,
    TOOLGUN_MAX
} ToolGunMode;

const char* toolgun_mode_names[] = {
    "Weld",
    "Unweld",
    "Freeze",
    "Unfreeze",
    "Remover"
};

ToolMode current_tool = TOOL_PHYSGUN;
ToolGunMode current_toolgun_mode = TOOLGUN_WELD;

// ============================================================
// SPAWNABLE PROPS
// ============================================================
typedef struct {
    const char* name;
    Vec3 size;
    unsigned int color;
    float mass;
    const char* category;
} PropType;

PropType prop_types[] = {
    // PROPS category
    {"Cube", {1.0f, 1.0f, 1.0f}, 0xFFFF8000, 10.0f, "PROPS"},
    {"Tall Box", {0.5f, 2.0f, 0.5f}, 0xFF80FF00, 5.0f, "PROPS"},
    {"Wide Box", {2.0f, 0.5f, 2.0f}, 0xFF00FFFF, 20.0f, "PROPS"},
    {"Plank", {2.0f, 0.2f, 0.5f}, 0xFF804000, 2.0f, "PROPS"},
    {"Sphere (Box)", {0.8f, 0.8f, 0.8f}, 0xFFFF0080, 8.0f, "PROPS"},
    {"Small Cube", {0.5f, 0.5f, 0.5f}, 0xFFFF4000, 2.0f, "PROPS"},
    {"Large Cube", {2.0f, 2.0f, 2.0f}, 0xFF0080FF, 50.0f, "PROPS"},
    {"Thin Plank", {3.0f, 0.1f, 0.3f}, 0xFF806000, 1.0f, "PROPS"},
    {"Column", {0.5f, 3.0f, 0.5f}, 0xFFA0A0A0, 30.0f, "PROPS"},
    {"Barrel", {0.7f, 1.2f, 0.7f}, 0xFF8B4513, 15.0f, "PROPS"},
    {"Crate", {1.0f, 1.0f, 1.0f}, 0xFF8B7355, 20.0f, "PROPS"},
    {"Pipe", {0.3f, 2.0f, 0.3f}, 0xFF696969, 8.0f, "PROPS"},
    {"Sheet Metal", {2.0f, 2.0f, 0.1f}, 0xFF708090, 5.0f, "PROPS"},
    {"Concrete Block", {1.5f, 1.5f, 1.5f}, 0xFF808080, 100.0f, "PROPS"},
    {"Wooden Pallet", {1.2f, 0.15f, 1.0f}, 0xFFDEB887, 3.0f, "PROPS"},

    // NPCS category
    {"Dummy NPC", {0.6f, 1.8f, 0.6f}, 0xFF808080, 70.0f, "NPCS"},
    {"Friendly NPC", {0.6f, 1.8f, 0.6f}, 0xFF00FF00, 70.0f, "NPCS"},
    {"Hostile NPC", {0.6f, 1.8f, 0.6f}, 0xFFFF0000, 70.0f, "NPCS"},
    {"Zombie NPC", {0.6f, 1.8f, 0.6f}, 0xFF228B22, 80.0f, "NPCS"},
    {"Combine NPC", {0.6f, 1.8f, 0.6f}, 0xFF000080, 75.0f, "NPCS"},

    // WEAPONS category
    {"Crowbar", {0.1f, 0.8f, 0.1f}, 0xFFC0C0C0, 2.0f, "WEAPONS"},
    {"Pistol", {0.15f, 0.2f, 0.4f}, 0xFF303030, 1.0f, "WEAPONS"},
    {"SMG", {0.2f, 0.15f, 0.6f}, 0xFF202020, 3.0f, "WEAPONS"},
    {"Shotgun", {0.2f, 0.2f, 0.8f}, 0xFF402010, 4.0f, "WEAPONS"},
    {"RPG", {0.3f, 0.3f, 1.0f}, 0xFF503020, 10.0f, "WEAPONS"},
    {"Grenade", {0.15f, 0.15f, 0.15f}, 0xFF228B22, 0.5f, "WEAPONS"},

    // ENTITIES category
    {"Explosive Barrel", {0.6f, 1.0f, 0.6f}, 0xFF8B0000, 20.0f, "ENTITIES"},
    {"Health Kit", {0.3f, 0.4f, 0.3f}, 0xFFFF0000, 1.0f, "ENTITIES"},
    {"Ammo Box", {0.4f, 0.3f, 0.5f}, 0xFF8B4513, 5.0f, "ENTITIES"},
    {"Propane Tank", {0.4f, 0.8f, 0.4f}, 0xFFFFD700, 15.0f, "ENTITIES"},
    {"Radio", {0.3f, 0.4f, 0.2f}, 0xFF000000, 2.0f, "ENTITIES"},
    {"Camera", {0.2f, 0.3f, 0.3f}, 0xFF101010, 1.0f, "ENTITIES"},
    {"Button", {0.3f, 0.1f, 0.3f}, 0xFF0000FF, 0.5f, "ENTITIES"},
    {"Light", {0.2f, 0.2f, 0.2f}, 0xFFFFFF00, 0.2f, "ENTITIES"},
};

#define NUM_PROP_TYPES (sizeof(prop_types)/sizeof(prop_types[0]))

// Categories for spawn menu
const char* spawn_categories[] = {"PROPS", "NPCS", "WEAPONS", "ENTITIES"};
#define NUM_CATEGORIES 4

// ============================================================
// MAPS
// ============================================================
typedef struct {
    const char* name;
    const char* filename;
    const char* description;
} MapInfo;

MapInfo maps[] = {
    {"gm_construct", "gm_construct.bsp", "Classic sandbox map with open areas"},
    {"gm_flatgrass", "gm_flatgrass.bsp", "Infinite flat grass plane"},
    {"gm_test", "gm_test.bsp", "Simple test room with walls"},
};
#define NUM_MAPS (sizeof(maps)/sizeof(maps[0]))

int selected_map_index = 0;

// ============================================================
// NPCS
// ============================================================
typedef struct {
    Vec3 pos;
    Vec3 size;
    Vec3 vel;
    int type;  // 0=dummy, 1=friendly, 2=hostile, 3=zombie, 4=combine
    float health;
    float max_health;
    int active;
    int ai_state;
    float ai_timer;
} NPC;

#define MAX_NPCS 32
NPC npcs[MAX_NPCS];
int num_npcs = 0;

// ============================================================
// WEAPONS
// ============================================================
typedef struct {
    int ammo;
    int max_ammo;
    float fire_rate;
    float last_fire;
    float damage;
    float range;
    int automatic;
} Weapon;

Weapon weapons[TOOL_MAX] = {
    [TOOL_WEAPON_CROWBAR] = {.ammo = -1, .max_ammo = -1, .fire_rate = 0.5f, .damage = 25.0f, .range = 2.0f, .automatic = 0},
    [TOOL_WEAPON_PISTOL]  = {.ammo = 12, .max_ammo = 12, .fire_rate = 0.15f, .damage = 10.0f, .range = 100.0f, .automatic = 0},
    [TOOL_WEAPON_SMG]     = {.ammo = 45, .max_ammo = 45, .fire_rate = 0.07f, .damage = 5.0f, .range = 150.0f, .automatic = 1},
};

int reserve_ammo[TOOL_MAX] = {0, 60, 180};

// ============================================================
// UI MENU SYSTEM
// ============================================================
typedef struct {
    const char** items;
    int num_items;
    int selected;
    int scroll_offset;
    const char* title;
} Menu;

Menu main_menu = {
    .items = (const char*[]){"START GAME", "MAP SELECTION", "CONTROLS", "OPTIONS", "QUIT"},
    .num_items = 5,
    .selected = 0,
    .scroll_offset = 0,
    .title = "MAIN MENU"
};

Menu map_menu = {
    .items = (const char*[]){"gm_construct", "gm_flatgrass", "gm_test"},
    .num_items = 3,
    .selected = 0,
    .scroll_offset = 0,
    .title = "MAP SELECTION"
};

Menu pause_menu = {
    .items = (const char*[]){"RESUME", "SPAWN MENU", "CONTROLS", "OPTIONS", "DISCONNECT", "QUIT"},
    .num_items = 6,
    .selected = 0,
    .scroll_offset = 0,
    .title = "PAUSED"
};

Menu controls_menu = {
    .items = (const char*[]){"BACK"},
    .num_items = 1,
    .selected = 0,
    .scroll_offset = 0,
    .title = "CONTROLS"
};

Menu options_menu = {
    .items = (const char*[]){"BACK"},
    .num_items = 1,
    .selected = 0,
    .scroll_offset = 0,
    .title = "OPTIONS"
};

// Spawn menu state
typedef struct {
    int category;
    int item_index;
    int scroll_offset;
    int show;
} SpawnMenu;

SpawnMenu spawn_menu = {0, 0, 0, 0};

// ============================================================
// PHYSICS GUN
// ============================================================
RigidBody* grabbed_body = NULL;
Vec3 grab_offset = {0, 0, 0};
float grab_distance = 0.0f;

// ============================================================
// PLAYER
// ============================================================
typedef struct {
    float health;
    float max_health;
    int armor;
    int current_weapon;
} Player;

Player player = {.health = 100.0f, .max_health = 100.0f, .armor = 0, .current_weapon = TOOL_WEAPON_CROWBAR};

// ============================================================
// TIMING
// ============================================================
static uint64_t last_tick = 0;
static int frame_count = 0;
static float fps = 0.0f;
static float dt = 1.0f/60.0f;

// ============================================================
// INPUT STATE
// ============================================================
typedef struct {
    unsigned int buttons;
    unsigned int last_buttons;
    unsigned int pressed;
    unsigned int released;
    int lx, ly;
    int rx, ry;
} InputState;

InputState input = {0};

// ============================================================
// FORWARD DECLARATIONS
// ============================================================
void init_gu();
void init_game();
void handle_input();
void update_camera();
void update_gameplay();
void update_npcs();
void update_weapons();
void render_frame();
void draw_box(const Vec3* pos, const Vec3* size, unsigned int color);
void draw_crosshair();
void debug_print(const char* fmt, ...);
void spawn_prop(int type_index);
void spawn_npc(int type_index);
void physgun_update();
void toolgun_update();
void weapon_update();
void render_main_menu();
void render_map_menu();
void render_pause_menu();
void render_controls_menu();
void render_options_menu();
void render_spawn_menu();
void render_hud();
void menu_navigate(Menu* menu, int direction);
void menu_select(Menu* menu);
void load_map(int map_index);
void reset_game();
void physics_gun_raycast();

// ============================================================
// MAIN
// ============================================================
int main() {
    pspDebugScreenInit();
    init_gu();
    physics_init();
    init_game();

    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    last_tick = sceKernelGetSystemTimeWide();

    int running = 1;
    while (running) {
        SceCtrlData ctrl;
        sceCtrlReadBufferPositive(&ctrl, 1);

        input.last_buttons = input.buttons;
        input.buttons = ctrl.Buttons;
        input.pressed = input.buttons & ~input.last_buttons;
        input.released = input.last_buttons & ~input.buttons;
        input.lx = ctrl.Lx - 128;
        input.ly = ctrl.Ly - 128;
        input.rx = ctrl.Rx - 128;
        input.ry = ctrl.Ry - 128;

        uint64_t current_tick = sceKernelGetSystemTimeWide();
        dt = (current_tick - last_tick) / 1000000.0f;
        last_tick = current_tick;
        if (dt > 0.1f) dt = 0.1f;

        if (input.pressed & PSP_CTRL_START) {
            if (current_state == STATE_GAMEPLAY) {
                previous_state = STATE_GAMEPLAY;
                current_state = STATE_PAUSE_MENU;
                pause_menu.selected = 0;
            } else if (current_state == STATE_PAUSE_MENU) {
                current_state = STATE_GAMEPLAY;
            } else if (current_state == STATE_MAIN_MENU) {
                // Start game from main menu
                current_state = STATE_MAP_SELECTION;
                map_menu.selected = selected_map_index;
            }
        }

        handle_input();

        if (current_state == STATE_GAMEPLAY) {
            update_camera();
            update_gameplay();
            update_npcs();
            update_weapons();
            physics_step(dt);
        }

        render_frame();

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

// ============================================================
// INITIALIZATION
// ============================================================
void init_gu() {
    void* fbp0 = (void*)framebuffer[0];
    void* fbp1 = (void*)framebuffer[1];
    void* dbp = (void*)depthbuffer;

    sceGuInit();
    sceGuStart(GU_DIRECT, fbp0);
    sceGuDrawBuffer(GU_PSM_5650, fbp0, SCREEN_WIDTH);
    sceGuDispBuffer(SCREEN_WIDTH, SCREEN_HEIGHT, fbp1, SCREEN_WIDTH);
    sceGuDepthBuffer(dbp, SCREEN_WIDTH);

    sceGuOffset(2048 - (SCREEN_WIDTH / 2), 2048 - (SCREEN_HEIGHT / 2));
    sceGuViewport(2048, 2048, SCREEN_WIDTH, SCREEN_HEIGHT);

    sceGuDepthRange(65535, 0);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_CULL_FACE);
    sceGuFrontFace(GU_CW);

    sceGuScissor(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);

    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_5650, 0, 0, GU_FALSE);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_LINEAR, GU_LINEAR);
    sceGuTexScale(1.0f, 1.0f);
    sceGuTexOffset(0.0f, 0.0f);

    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_LIGHT0);
    sceGuDisable(GU_FOG);

    sceGuClearColor(0xFF001030);
    sceGuClearDepth(0);

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void init_game() {
    // Create default test map (gm_test equivalent)
    load_map(2); // gm_test by default
    reset_game();
}

void reset_game() {
    // Reset player
    player.health = 100.0f;
    player.armor = 0;
    player.current_weapon = TOOL_WEAPON_CROWBAR;

    // Reset weapons
    weapons[TOOL_WEAPON_PISTOL].ammo = weapons[TOOL_WEAPON_PISTOL].max_ammo;
    weapons[TOOL_WEAPON_SMG].ammo = weapons[TOOL_WEAPON_SMG].max_ammo;
    reserve_ammo[TOOL_WEAPON_PISTOL] = 60;
    reserve_ammo[TOOL_WEAPON_SMG] = 180;

    // Clear NPCs
    num_npcs = 0;
    for (int i = 0; i < MAX_NPCS; i++) npcs[i].active = 0;

    // Reset camera
    camera.pos = (Vec3){0.0f, 1.7f, -5.0f};
    camera.rot = (Vec3){0.0f, 0.0f, 0.0f};
    camera.noclip = 0;
    camera.flying = 0;

    // Reset tools
    current_tool = TOOL_PHYSGUN;
    current_toolgun_mode = TOOLGUN_WELD;
    grabbed_body = NULL;
    spawn_menu.show = 0;
}

// ============================================================
// MAP LOADING
// ============================================================
void load_map(int map_index) {
    if (map_index < 0 || map_index >= NUM_MAPS) map_index = 0;
    selected_map_index = map_index;

    // Clear physics bodies
    physics_init();

    // Create map-specific geometry
    // For now, all maps use the same test room
    // Floor
    physics_create_body((Vec3){0.0f, -0.25f, 0.0f}, (Vec3){50.0f, 0.5f, 50.0f}, 0.0f, 1);
    // Back wall
    physics_create_body((Vec3){0.0f, 12.0f, 25.0f}, (Vec3){50.0f, 25.0f, 0.5f}, 0.0f, 1);
    // Left wall
    physics_create_body((Vec3){-25.0f, 12.0f, 0.0f}, (Vec3){0.5f, 25.0f, 50.0f}, 0.0f, 1);
    // Right wall
    physics_create_body((Vec3){25.0f, 12.0f, 0.0f}, (Vec3){0.5f, 25.0f, 50.0f}, 0.0f, 1);
    // Front wall
    physics_create_body((Vec3){0.0f, 12.0f, -25.0f}, (Vec3){50.0f, 25.0f, 0.5f}, 0.0f, 1);
    // Ceiling
    physics_create_body((Vec3){0.0f, 24.5f, 0.0f}, (Vec3){50.0f, 0.5f, 50.0f}, 0.0f, 1);

    // Spawn some initial props
    physics_create_body((Vec3){-5.0f, 1.0f, 5.0f}, (Vec3){1.0f, 1.0f, 1.0f}, 10.0f, 0);
    physics_create_body((Vec3){5.0f, 1.0f, 5.0f}, (Vec3){0.5f, 2.0f, 0.5f}, 5.0f, 0);
    physics_create_body((Vec3){0.0f, 2.0f, -5.0f}, (Vec3){2.0f, 0.2f, 0.5f}, 2.0f, 0);
    physics_create_body((Vec3){-8.0f, 1.0f, -8.0f}, (Vec3){0.8f, 0.8f, 0.8f}, 8.0f, 0);
    physics_create_body((Vec3){8.0f, 1.0f, -8.0f}, (Vec3){2.0f, 0.5f, 2.0f}, 20.0f, 0);
}

// ============================================================
// INPUT HANDLING
// ============================================================
void menu_navigate(Menu* menu, int direction) {
    menu->selected += direction;
    if (menu->selected < 0) menu->selected = menu->num_items - 1;
    if (menu->selected >= menu->num_items) menu->selected = 0;

    // Scroll handling
    if (menu->selected < menu->scroll_offset) menu->scroll_offset = menu->selected;
    if (menu->selected >= menu->scroll_offset + 10) menu->scroll_offset = menu->selected - 9;
}

void menu_select(Menu* menu) {
    switch (current_state) {
        case STATE_MAIN_MENU:
            switch (menu->selected) {
                case 0: // START GAME
                    current_state = STATE_MAP_SELECTION;
                    map_menu.selected = selected_map_index;
                    break;
                case 1: // MAP SELECTION
                    current_state = STATE_MAP_SELECTION;
                    break;
                case 2: // CONTROLS
                    current_state = STATE_CONTROLS_MENU;
                    break;
                case 3: // OPTIONS
                    current_state = STATE_OPTIONS_MENU;
                    break;
                case 4: // QUIT
                    sceKernelExitGame();
                    break;
            }
            break;

        case STATE_MAP_SELECTION:
            load_map(menu->selected);
            current_state = STATE_GAMEPLAY;
            reset_game();
            break;

        case STATE_PAUSE_MENU:
            switch (menu->selected) {
                case 0: // RESUME
                    current_state = STATE_GAMEPLAY;
                    break;
                case 1: // SPAWN MENU
                    current_state = STATE_GAMEPLAY;
                    spawn_menu.show = 1;
                    spawn_menu.category = 0;
                    spawn_menu.item_index = 0;
                    spawn_menu.scroll_offset = 0;
                    break;
                case 2: // CONTROLS
                    current_state = STATE_CONTROLS_MENU;
                    break;
                case 3: // OPTIONS
                    current_state = STATE_OPTIONS_MENU;
                    break;
                case 4: // DISCONNECT
                    current_state = STATE_MAIN_MENU;
                    break;
                case 5: // QUIT
                    sceKernelExitGame();
                    break;
            }
            break;

        case STATE_CONTROLS_MENU:
        case STATE_OPTIONS_MENU:
            current_state = previous_state;
            break;
    }
}

void handle_input() {
    // Global: L+R together opens spawn menu in gameplay
    if (current_state == STATE_GAMEPLAY) {
        if ((input.buttons & PSP_CTRL_LTRIGGER) && (input.buttons & PSP_CTRL_RTRIGGER)) {
            if (!(input.last_buttons & PSP_CTRL_LTRIGGER) || !(input.last_buttons & PSP_CTRL_RTRIGGER)) {
                spawn_menu.show = !spawn_menu.show;
                if (spawn_menu.show) {
                    spawn_menu.category = 0;
                    spawn_menu.item_index = 0;
                    spawn_menu.scroll_offset = 0;
                }
            }
        }
    }

    switch (current_state) {
        case STATE_MAIN_MENU:
        case STATE_MAP_SELECTION:
        case STATE_PAUSE_MENU:
        case STATE_CONTROLS_MENU:
        case STATE_OPTIONS_MENU: {
            Menu* menu = NULL;
            if (current_state == STATE_MAIN_MENU) menu = &main_menu;
            else if (current_state == STATE_MAP_SELECTION) menu = &map_menu;
            else if (current_state == STATE_PAUSE_MENU) menu = &pause_menu;
            else if (current_state == STATE_CONTROLS_MENU) menu = &controls_menu;
            else if (current_state == STATE_OPTIONS_MENU) menu = &options_menu;

            if (menu) {
                if (input.pressed & PSP_CTRL_UP) menu_navigate(menu, -1);
                if (input.pressed & PSP_CTRL_DOWN) menu_navigate(menu, 1);
                if (input.pressed & PSP_CTRL_CROSS) menu_select(menu);
                if (input.pressed & PSP_CTRL_CIRCLE) {
                    if (current_state == STATE_MAP_SELECTION) current_state = STATE_MAIN_MENU;
                    else if (current_state == STATE_PAUSE_MENU) current_state = STATE_GAMEPLAY;
                    else if (current_state == STATE_CONTROLS_MENU || current_state == STATE_OPTIONS_MENU) current_state = previous_state;
                }
            }
            break;
        }

        case STATE_GAMEPLAY: {
            if (spawn_menu.show) {
                // Spawn menu navigation
                if (input.pressed & PSP_CTRL_LEFT) {
                    spawn_menu.category = (spawn_menu.category - 1 + NUM_CATEGORIES) % NUM_CATEGORIES;
                    spawn_menu.item_index = 0;
                    spawn_menu.scroll_offset = 0;
                }
                if (input.pressed & PSP_CTRL_RIGHT) {
                    spawn_menu.category = (spawn_menu.category + 1) % NUM_CATEGORIES;
                    spawn_menu.item_index = 0;
                    spawn_menu.scroll_offset = 0;
                }

                // Count items in current category
                int category_count = 0;
                int category_indices[NUM_PROP_TYPES];
                for (int i = 0; i < NUM_PROP_TYPES; i++) {
                    if (strcmp(prop_types[i].category, spawn_categories[spawn_menu.category]) == 0) {
                        category_indices[category_count++] = i;
                    }
                }

                if (input.pressed & PSP_CTRL_UP) {
                    spawn_menu.item_index = (spawn_menu.item_index - 1 + category_count) % category_count;
                    if (spawn_menu.item_index < spawn_menu.scroll_offset) spawn_menu.scroll_offset = spawn_menu.item_index;
                    if (spawn_menu.item_index >= spawn_menu.scroll_offset + 8) spawn_menu.scroll_offset = spawn_menu.item_index - 7;
                }
                if (input.pressed & PSP_CTRL_DOWN) {
                    spawn_menu.item_index = (spawn_menu.item_index + 1) % category_count;
                    if (spawn_menu.item_index < spawn_menu.scroll_offset) spawn_menu.scroll_offset = spawn_menu.item_index;
                    if (spawn_menu.item_index >= spawn_menu.scroll_offset + 8) spawn_menu.scroll_offset = spawn_menu.item_index - 7;
                }

                if (input.pressed & PSP_CTRL_CROSS && category_count > 0) {
                    int actual_index = category_indices[spawn_menu.item_index];
                    if (spawn_menu.category == 1) { // NPCS
                        spawn_npc(actual_index);
                    } else {
                        spawn_prop(actual_index);
                    }
                    spawn_menu.show = 0;
                }
                if (input.pressed & PSP_CTRL_CIRCLE || input.pressed & PSP_CTRL_TRIANGLE) {
                    spawn_menu.show = 0;
                }
            } else {
                // Normal gameplay controls

                // FACE BUTTONS = CAMERA LOOK
                float look_speed = 2.5f;
                if (input.buttons & PSP_CTRL_TRIANGLE) camera.rot.x -= look_speed * dt;  // Up
                if (input.buttons & PSP_CTRL_CROSS)   camera.rot.x += look_speed * dt;  // Down
                if (input.buttons & PSP_CTRL_SQUARE)  camera.rot.y -= look_speed * dt;  // Left
                if (input.buttons & PSP_CTRL_CIRCLE)  camera.rot.y += look_speed * dt;  // Right
                if (camera.rot.x < -1.5f) camera.rot.x = -1.5f;
                if (camera.rot.x > 1.5f) camera.rot.x = 1.5f;

                // D-PAD = ACTIONS
                // Up = Jump
                if (input.pressed & PSP_CTRL_UP) {
                    if (!camera.noclip) {
                        camera.pos.y += 0.5f; // Small hop, physics handles gravity
                        // Apply upward velocity
                        // Find player body or apply to camera directly
                        // For noclip, just move up
                    } else {
                        camera.pos.y += 5.0f * dt;
                    }
                }
                // Down = Crouch
                if (input.buttons & PSP_CTRL_DOWN) {
                    if (!camera.noclip) {
                        camera.pos.y = 0.8f; // Crouch height
                    } else {
                        camera.pos.y -= 5.0f * dt;
                    }
                }
                // Left = Toggle Noclip
                if (input.pressed & PSP_CTRL_LEFT) {
                    camera.noclip = !camera.noclip;
                    camera.flying = camera.noclip;
                }
                // Right = Choose Weapon
                if (input.pressed & PSP_CTRL_RIGHT) {
                    // Cycle through weapons
                    int next = (current_tool + 1) % TOOL_MAX;
                    while (next == TOOL_PHYSGUN || next == TOOL_TOOLGUN) {
                        next = (next + 1) % TOOL_MAX;
                    }
                    current_tool = next;
                    player.current_weapon = current_tool;
                    grabbed_body = NULL;
                }

                // SELECT = Switch Tool Gun Mode
                if (input.pressed & PSP_CTRL_SELECT) {
                    if (current_tool == TOOL_TOOLGUN) {
                        current_toolgun_mode = (current_toolgun_mode + 1) % TOOLGUN_MAX;
                    } else {
                        current_tool = TOOL_TOOLGUN;
                    }
                }

                // L TRIGGER = Aim (zoom/slight FOV change or hold to aim)
                // R TRIGGER = Shoot
                // These are handled in weapon_update

                // Analog stick for movement
                float move_speed = camera.noclip ? 10.0f : 3.0f;
                float deadzone = 20;

                if (input.lx > deadzone || input.lx < -deadzone) {
                    float strafe = input.lx / 128.0f * move_speed * dt;
                    if (camera.noclip) {
                        camera.pos.x += sinf(camera.rot.y) * strafe;
                        camera.pos.z += cosf(camera.rot.y) * strafe;
                    } else {
                        camera.pos.x += sinf(camera.rot.y) * strafe;
                        camera.pos.z += cosf(camera.rot.y) * strafe;
                    }
                }
                if (input.ly > deadzone || input.ly < -deadzone) {
                    float forward = -input.ly / 128.0f * move_speed * dt;
                    if (camera.noclip) {
                        camera.pos.x += sinf(camera.rot.y) * forward;
                        camera.pos.y += sinf(camera.rot.x) * forward;
                        camera.pos.z += cosf(camera.rot.y) * forward;
                    } else {
                        camera.pos.x += sinf(camera.rot.y) * forward;
                        camera.pos.z += cosf(camera.rot.y) * forward;
                    }
                }

                // Right analog for additional camera control (optional)
                if (input.rx > deadzone || input.rx < -deadzone) {
                    camera.rot.y += input.rx / 128.0f * 2.0f * dt;
                }
                if (input.ry > deadzone || input.ry < -deadzone) {
                    camera.rot.x += input.ry / 128.0f * 2.0f * dt;
                    if (camera.rot.x < -1.5f) camera.rot.x = -1.5f;
                    if (camera.rot.x > 1.5f) camera.rot.x = 1.5f;
                }

                // L trigger held for aim, R for shoot - handled in weapon_update
            }
            break;
        }
    }
}

// ============================================================
// CAMERA UPDATE
// ============================================================
void update_camera() {
    // Camera matrix is set in render_frame
}

// ============================================================
// GAMEPLAY UPDATE
// ============================================================
void update_gameplay() {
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
}

// ============================================================
// NPC UPDATE
// ============================================================
void update_npcs() {
    for (int i = 0; i < num_npcs; i++) {
        NPC* npc = &npcs[i];
        if (!npc->active) continue;

        npc->ai_timer += dt;

        // Simple AI based on type
        switch (npc->type) {
            case 0: // Dummy - do nothing
                break;
            case 1: // Friendly - follow player
                if (npc->ai_timer > 0.5f) {
                    Vec3 to_player = {camera.pos.x - npc->pos.x, 0, camera.pos.z - npc->pos.z};
                    float dist = sqrtf(to_player.x*to_player.x + to_player.z*to_player.z);
                    if (dist > 2.0f && dist < 20.0f) {
                        to_player.x /= dist;
                        to_player.z /= dist;
                        npc->vel.x = to_player.x * 2.0f;
                        npc->vel.z = to_player.z * 2.0f;
                    }
                    npc->ai_timer = 0;
                }
                break;
            case 2: // Hostile - chase and attack
            case 3: // Zombie
            case 4: // Combine
                if (npc->ai_timer > 0.3f) {
                    Vec3 to_player = {camera.pos.x - npc->pos.x, camera.pos.y - npc->pos.y, camera.pos.z - npc->pos.z};
                    float dist = sqrtf(to_player.x*to_player.x + to_player.y*to_player.y + to_player.z*to_player.z);
                    if (dist < 30.0f) {
                        to_player.x /= dist;
                        to_player.y /= dist;
                        to_player.z /= dist;
                        float speed = (npc->type == 3) ? 3.0f : 2.5f; // Zombies faster
                        npc->vel.x = to_player.x * speed;
                        npc->vel.y = to_player.y * speed;
                        npc->vel.z = to_player.z * speed;

                        // Attack if close
                        if (dist < 1.5f && npc->ai_timer > 1.0f) {
                            player.health -= 5.0f;
                            if (player.health < 0) player.health = 0;
                            npc->ai_timer = 0;
                        }
                    }
                    npc->ai_timer = 0;
                }
                break;
        }

        // Apply gravity
        npc->vel.y -= 9.81f * dt;
        npc->pos.x += npc->vel.x * dt;
        npc->pos.y += npc->vel.y * dt;
        npc->pos.z += npc->vel.z * dt;

        // Ground collision
        if (npc->pos.y < npc->size.y/2 + 0.25f) {
            npc->pos.y = npc->size.y/2 + 0.25f;
            npc->vel.y = 0;
        }

        // Death
        if (npc->health <= 0) {
            npc->active = 0;
            // Spawn some debris
            physics_create_body(npc->pos, (Vec3){0.3f, 0.3f, 0.3f}, 1.0f, 0);
        }
    }
}

void spawn_npc(int type_index) {
    if (num_npcs >= MAX_NPCS) return;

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

    NPC* npc = &npcs[num_npcs++];
    npc->pos = spawn_pos;
    npc->size = prop_types[type_index].size;
    npc->vel = (Vec3){0, 0, 0};
    npc->type = type_index - 15; // NPCS start at index 15
    npc->health = prop_types[type_index].mass;
    npc->max_health = npc->health;
    npc->active = 1;
    npc->ai_state = 0;
    npc->ai_timer = 0;
}

// ============================================================
// WEAPONS UPDATE
// ============================================================
void update_weapons() {
    // Weapon switching already handled in input
}

void weapon_update() {
    static float last_fire_time[TOOL_MAX] = {0};
    Weapon* w = &weapons[current_tool];

    // L Trigger = Aim (could add zoom/sway reduction)
    int aiming = (input.buttons & PSP_CTRL_LTRIGGER);

    // R Trigger = Shoot
    int shooting = (input.buttons & PSP_CTRL_RTRIGGER);

    if (shooting) {
        float current_time = sceKernelGetSystemTimeWide() / 1000000.0f;

        if (w->automatic || (current_time - last_fire_time[current_tool] > w->fire_rate)) {
            if (w->ammo != 0) {
                // Fire!
                Vec3 forward = {
                    sinf(camera.rot.y) * cosf(camera.rot.x),
                    sinf(camera.rot.x),
                    cosf(camera.rot.y) * cosf(camera.rot.x)
                };

                // Add slight spread when not aiming
                if (!aiming) {
                    forward.x += ((rand() % 100) - 50) * 0.005f;
                    forward.y += ((rand() % 100) - 50) * 0.005f;
                    forward.z += ((rand() % 100) - 50) * 0.005f;
                    float len = sqrtf(forward.x*forward.x + forward.y*forward.y + forward.z*forward.z);
                    forward.x /= len; forward.y /= len; forward.z /= len;
                }

                RaycastHit hit;
                if (physics_raycast(camera.pos, forward, w->range, &hit)) {
                    if (hit.body && !hit.body->is_static) {
                        // Apply impulse
                        hit.body->vel.x += forward.x * w->damage * 0.5f;
                        hit.body->vel.y += forward.y * w->damage * 0.5f;
                        hit.body->vel.z += forward.z * w->damage * 0.5f;
                    }
                    // Check NPC hit
                    for (int i = 0; i < num_npcs; i++) {
                        NPC* npc = &npcs[i];
                        if (!npc->active) continue;
                        Vec3 min = {npc->pos.x - npc->size.x/2, npc->pos.y - npc->size.y/2, npc->pos.z - npc->size.z/2};
                        Vec3 max = {npc->pos.x + npc->size.x/2, npc->pos.y + npc->size.y/2, npc->pos.z + npc->size.z/2};
                        if (hit.point.x >= min.x && hit.point.x <= max.x &&
                            hit.point.y >= min.y && hit.point.y <= max.y &&
                            hit.point.z >= min.z && hit.point.z <= max.z) {
                            npc->health -= w->damage;
                            break;
                        }
                    }
                }

                if (w->ammo > 0) w->ammo--;
                last_fire_time[current_tool] = current_time;

                // Muzzle flash effect (visual feedback)
                debug_print("FIRE! Ammo: %d", w->ammo);
            } else if (w->ammo == 0 && reserve_ammo[current_tool] > 0) {
                // Auto reload
                int needed = w->max_ammo - w->ammo;
                int taken = (reserve_ammo[current_tool] > needed) ? needed : reserve_ammo[current_tool];
                w->ammo += taken;
                reserve_ammo[current_tool] -= taken;
                debug_print("RELOAD! Ammo: %d, Reserve: %d", w->ammo, reserve_ammo[current_tool]);
            }
        }
    }

    // Cross = melee for crowbar
    if (input.pressed & PSP_CTRL_CROSS && current_tool == TOOL_WEAPON_CROWBAR) {
        Vec3 forward = {
            sinf(camera.rot.y) * cosf(camera.rot.x),
            sinf(camera.rot.x),
            cosf(camera.rot.y) * cosf(camera.rot.x)
        };
        RaycastHit hit;
        if (physics_raycast(camera.pos, forward, w->range, &hit)) {
            if (hit.body && !hit.body->is_static) {
                hit.body->vel.x += forward.x * w->damage * 0.5f;
                hit.body->vel.y += forward.y * w->damage * 0.5f;
                hit.body->vel.z += forward.z * w->damage * 0.5f;
            }
            for (int i = 0; i < num_npcs; i++) {
                NPC* npc = &npcs[i];
                if (!npc->active) continue;
                Vec3 min = {npc->pos.x - npc->size.x/2, npc->pos.y - npc->size.y/2, npc->pos.z - npc->size.z/2};
                Vec3 max = {npc->pos.x + npc->size.x/2, npc->pos.y + npc->size.y/2, npc->pos.z + npc->size.z/2};
                if (hit.point.x >= min.x && hit.point.x <= max.x &&
                    hit.point.y >= min.y && hit.point.y <= max.y &&
                    hit.point.z >= min.z && hit.point.z <= max.z) {
                    npc->health -= w->damage;
                    break;
                }
            }
        }
    }
}

// ============================================================
// PHYSGUN
// ============================================================
void physgun_update() {
    // R Trigger = Grab/hold (shoot button)
    // L Trigger = Rotate held object (aim button)
    // Cross = Punt (secondary fire)

    if (input.buttons & PSP_CTRL_RTRIGGER) {
        if (!grabbed_body) {
            // Try to grab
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
                    grab_offset.x = hit.point.x - hit.body->pos.x;
                    grab_offset.y = hit.point.y - hit.body->pos.y;
                    grab_offset.z = hit.point.z - hit.body->pos.z;
                    grabbed_body->vel = (Vec3){0, 0, 0};
                    grabbed_body->ang_vel = (Vec3){0, 0, 0};
                }
            }
        } else {
            // Hold object at fixed distance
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
            float spring_k = 80.0f;
            float damper = 15.0f;

            Vec3 diff = {
                target_pos.x - grabbed_body->pos.x,
                target_pos.y - grabbed_body->pos.y,
                target_pos.z - grabbed_body->pos.z
            };

            grabbed_body->vel.x = diff.x * spring_k - grabbed_body->vel.x * damper;
            grabbed_body->vel.y = diff.y * spring_k - grabbed_body->vel.y * damper;
            grabbed_body->vel.z = diff.z * spring_k - grabbed_body->vel.z * damper;

            // L Trigger = Rotate held object
            if (input.buttons & PSP_CTRL_LTRIGGER) {
                if (input.buttons & PSP_CTRL_TRIANGLE) grabbed_body->ang_vel.x += 10.0f * dt;
                if (input.buttons & PSP_CTRL_CROSS)   grabbed_body->ang_vel.x -= 10.0f * dt;
                if (input.buttons & PSP_CTRL_SQUARE)  grabbed_body->ang_vel.y += 10.0f * dt;
                if (input.buttons & PSP_CTRL_CIRCLE)  grabbed_body->ang_vel.y -= 10.0f * dt;
                if (input.buttons & PSP_CTRL_UP)      grabbed_body->ang_vel.z += 10.0f * dt;
                if (input.buttons & PSP_CTRL_DOWN)    grabbed_body->ang_vel.z -= 10.0f * dt;
            }

            // Scroll distance with D-pad left/right while holding
            if (input.buttons & PSP_CTRL_LEFT) grab_distance += 2.0f * dt;
            if (input.buttons & PSP_CTRL_RIGHT) grab_distance -= 2.0f * dt;
            if (grab_distance < 1.0f) grab_distance = 1.0f;
            if (grab_distance > 50.0f) grab_distance = 50.0f;
        }
    } else {
        // Release
        grabbed_body = NULL;
    }

    // Cross = Punt (while holding)
    if (input.pressed & PSP_CTRL_CROSS && grabbed_body) {
        Vec3 forward = {
            sinf(camera.rot.y) * cosf(camera.rot.x),
            sinf(camera.rot.x),
            cosf(camera.rot.y) * cosf(camera.rot.x)
        };
        grabbed_body->vel.x = forward.x * 40.0f;
        grabbed_body->vel.y = forward.y * 40.0f;
        grabbed_body->vel.z = forward.z * 40.0f;
        grabbed_body = NULL;
    }
}

// ============================================================
// TOOL GUN
// ============================================================
void toolgun_update() {
    // R Trigger = Primary fire (apply tool)
    // L Trigger = Secondary fire (context dependent)
    // Cross = Reload/Reset

    if (input.buttons & PSP_CTRL_RTRIGGER) {
        Vec3 forward = {
            sinf(camera.rot.y) * cosf(camera.rot.x),
            sinf(camera.rot.x),
            cosf(camera.rot.y) * cosf(camera.rot.x)
        };
        RaycastHit hit;
        if (physics_raycast(camera.pos, forward, 100.0f, &hit)) {
            if (hit.body && !hit.body->is_static) {
                switch (current_toolgun_mode) {
                    case TOOLGUN_WELD:
                        // Weld to world (make static)
                        hit.body->is_static = 1;
                        hit.body->vel = (Vec3){0,0,0};
                        debug_print("WELDED!");
                        break;
                    case TOOLGUN_UNWELD:
                        hit.body->is_static = 0;
                        hit.body->inv_mass = 1.0f / hit.body->mass;
                        debug_print("UNWELDED!");
                        break;
                    case TOOLGUN_FREEZE:
                        hit.body->vel = (Vec3){0,0,0};
                        hit.body->ang_vel = (Vec3){0,0,0};
                        debug_print("FROZEN!");
                        break;
                    case TOOLGUN_UNFREEZE:
                        debug_print("UNFROZEN!");
                        break;
                    case TOOLGUN_REMOVER:
                        hit.body->active = 0;
                        debug_print("REMOVED!");
                        break;
                }
            }
            // Also check NPCs
            for (int i = 0; i < num_npcs; i++) {
                NPC* npc = &npcs[i];
                if (!npc->active) continue;
                Vec3 min = {npc->pos.x - npc->size.x/2, npc->pos.y - npc->size.y/2, npc->pos.z - npc->size.z/2};
                Vec3 max = {npc->pos.x + npc->size.x/2, npc->pos.y + npc->size.y/2, npc->pos.z + npc->size.z/2};
                if (hit.point.x >= min.x && hit.point.x <= max.x &&
                    hit.point.y >= min.y && hit.point.y <= max.y &&
                    hit.point.z >= min.z && hit.point.z <= max.z) {
                    if (current_toolgun_mode == TOOLGUN_REMOVER) {
                        npc->active = 0;
                        debug_print("NPC REMOVED!");
                    }
                    break;
                }
            }
        }
    }

    if (input.pressed & PSP_CTRL_CROSS) {
        // Reload/reset tool
        debug_print("Tool: %s", toolgun_mode_names[current_toolgun_mode]);
    }
}

// ============================================================
// SPAWN PROP
// ============================================================
void spawn_prop(int type_index) {
    if (type_index < 0 || type_index >= NUM_PROP_TYPES) return;

    PropType* pt = &prop_types[type_index];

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

// ============================================================
// RENDERING
// ============================================================
void render_frame() {
    int fb_idx = frame_count % 2;
    sceGuStart(GU_DIRECT, framebuffer[fb_idx]);

    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

    // Projection
    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(75.0f, 480.0f / 272.0f, 0.1f, 500.0f);

    // View
    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();

    ScePspFVector3 rot = {camera.rot.x, camera.rot.y, 0.0f};
    sceGumRotateXYZ(&rot);
    ScePspFVector3 pos = {camera.pos.x, camera.pos.y, camera.pos.z};
    sceGumTranslate(&pos);

    // Model
    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();

    // Render based on state
    if (current_state == STATE_GAMEPLAY || current_state == STATE_PAUSE_MENU) {
        // Draw physics bodies
        for (int i = 0; i < physics_get_num_bodies(); i++) {
            RigidBody* body = physics_get_body(i);
            if (body && body->active) {
                unsigned int color = body->is_static ? 0xFF808080 : 0xFFFF8000;
                if (body == grabbed_body) color = 0xFF00FF00;

                sceGumMatrixMode(GU_MODEL);
                sceGumLoadIdentity();
                ScePspFVector3 bpos = {body->pos.x, body->pos.y, body->pos.z};
                sceGumTranslate(&bpos);
                ScePspFVector3 scale = {body->size.x, body->size.y, body->size.z};
                sceGumScale(&scale);
                draw_box(&body->pos, &body->size, color);
            }
        }

        // Draw NPCs
        for (int i = 0; i < num_npcs; i++) {
            NPC* npc = &npcs[i];
            if (!npc->active) continue;

            unsigned int color;
            switch (npc->type) {
                case 0: color = 0xFF808080; break; // Dummy
                case 1: color = 0xFF00FF00; break; // Friendly
                case 2: color = 0xFFFF0000; break; // Hostile
                case 3: color = 0xFF228B22; break; // Zombie
                case 4: color = 0xFF000080; break; // Combine
                default: color = 0xFFFFFFFF;
            }

            sceGumMatrixMode(GU_MODEL);
            sceGumLoadIdentity();
            ScePspFVector3 npos = {npc->pos.x, npc->pos.y, npc->pos.z};
            sceGumTranslate(&npos);
            ScePspFVector3 scale = {npc->size.x, npc->size.y, npc->size.z};
            sceGumScale(&scale);
            draw_box(&npc->pos, &npc->size, color);

            // Health bar above NPC
            if (npc->health < npc->max_health) {
                // Would draw health bar here
            }
        }

        // Draw crosshair
        draw_crosshair();

        // Draw HUD
        render_hud();

        // Draw spawn menu overlay
        if (spawn_menu.show) {
            render_spawn_menu();
        }
    }

    // Render menus on top
    switch (current_state) {
        case STATE_MAIN_MENU:
            render_main_menu();
            break;
        case STATE_MAP_SELECTION:
            render_map_menu();
            break;
        case STATE_PAUSE_MENU:
            render_pause_menu();
            break;
        case STATE_CONTROLS_MENU:
            render_controls_menu();
            break;
        case STATE_OPTIONS_MENU:
            render_options_menu();
            break;
    }

    sceGuFinish();
    sceGuSync(0, 0);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

// ============================================================
// DRAW BOX (36 vertices for cube)
// ============================================================
void draw_box(const Vec3* pos, const Vec3* size, unsigned int color) {
    sceGumMatrixMode(GU_MODEL);
    sceGumUpdateMatrix();

    Vertex vertices[36];
    int vi = 0;
    float s = 0.5f;

    unsigned int face_colors[6] = {
        color,
        color & 0xFFE0E0E0,
        color & 0xFFD0D0D0,
        color & 0xFFD0D0D0,
        color & 0xFFC0C0C0,
        color & 0xFFB0B0B0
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

    sceGuDrawArray(GU_TRIANGLES, GU_VERTEX_32BITF | GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_TRANSFORM_3D,
                   36, 0, vertices);
}

void draw_crosshair() {
    // Simple crosshair using debug screen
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

// ============================================================
// RENDER MENUS
// ============================================================
void render_menu(Menu* menu) {
    // Dark overlay
    pspDebugScreenSetXY(0, 0);
    for (int y = 0; y < 17; y++) {
        pspDebugScreenSetXY(0, y);
        pspDebugScreenPrintf("                                                                ");
    }

    // Title
    pspDebugScreenSetXY(20, 1);
    pspDebugScreenPrintf("%s", menu->title);
    pspDebugScreenSetXY(0, 2);
    pspDebugScreenPrintf("==================================================");

    // Items
    int max_visible = 10;
    for (int i = 0; i < max_visible && i < menu->num_items; i++) {
        int idx = menu->scroll_offset + i;
        if (idx >= menu->num_items) break;

        pspDebugScreenSetXY(2, 4 + i);
        if (idx == menu->selected) {
            pspDebugScreenPrintf("> %s", menu->items[idx]);
        } else {
            pspDebugScreenPrintf("  %s", menu->items[idx]);
        }
    }

    // Controls hint
    pspDebugScreenSetXY(0, 15);
    pspDebugScreenPrintf("UP/DOWN: Navigate  CROSS: Select  CIRCLE: Back");
}

void render_main_menu() {
    render_menu(&main_menu);

    // Version info
    pspDebugScreenSetXY(0, 16);
    pspDebugScreenPrintf("GMod-PSP v0.1.0  |  PSP-3000 Sandbox Engine");
}

void render_map_menu() {
    render_menu(&map_menu);

    // Map description
    pspDebugScreenSetXY(2, 15);
    pspDebugScreenPrintf("%s", maps[map_menu.selected].description);
}

void render_pause_menu() {
    // First render game world in background (already done)

    // Semi-transparent overlay via debug
    pspDebugScreenSetXY(0, 0);
    for (int y = 0; y < 17; y++) {
        pspDebugScreenSetXY(0, y);
        pspDebugScreenPrintf("                                                                ");
    }

    render_menu(&pause_menu);
}

void render_controls_menu() {
    pspDebugScreenSetXY(0, 0);
    for (int y = 0; y < 17; y++) {
        pspDebugScreenSetXY(0, y);
        pspDebugScreenPrintf("                                                                ");
    }

    pspDebugScreenSetXY(15, 1);
    pspDebugScreenPrintf("CONTROLS");
    pspDebugScreenSetXY(0, 2);
    pspDebugScreenPrintf("==================================================");

    const char* controls[] = {
        "FACE BUTTONS:",
        "  Triangle        - Camera Up",
        "  Cross           - Camera Down",
        "  Square          - Camera Left",
        "  Circle          - Camera Right",
        "",
        "D-PAD:",
        "  Up              - Jump",
        "  Down            - Crouch",
        "  Left            - Toggle Noclip",
        "  Right           - Choose Weapon",
        "",
        "TRIGGERS:",
        "  L Trigger       - Aim / Rotate (Physgun)",
        "  R Trigger       - Shoot / Grab (Physgun)",
        "  L + R Together  - Open Spawn Menu",
        "",
        "OTHER:",
        "  Select          - Tool Gun Mode",
        "  Start           - Pause Menu / Main Menu",
        "  Analog Stick    - Move / Strafe",
        "  Right Stick     - Additional Look",
    };

    for (int i = 0; i < sizeof(controls)/sizeof(controls[0]) && i < 14; i++) {
        pspDebugScreenSetXY(2, 4 + i);
        pspDebugScreenPrintf("%s", controls[i]);
    }

    pspDebugScreenSetXY(0, 16);
    pspDebugScreenPrintf("CIRCLE: Back");
}

void render_options_menu() {
    pspDebugScreenSetXY(0, 0);
    for (int y = 0; y < 17; y++) {
        pspDebugScreenSetXY(0, y);
        pspDebugScreenPrintf("                                                                ");
    }

    pspDebugScreenSetXY(18, 1);
    pspDebugScreenPrintf("OPTIONS");
    pspDebugScreenSetXY(0, 2);
    pspDebugScreenPrintf("==================================================");

    pspDebugScreenSetXY(2, 5);
    pspDebugScreenPrintf("No options available yet.");
    pspDebugScreenSetXY(2, 7);
    pspDebugScreenPrintf("CIRCLE: Back");
}

void render_spawn_menu() {
    // Category tabs
    pspDebugScreenSetXY(0, 0);
    for (int c = 0; c < NUM_CATEGORIES; c++) {
        pspDebugScreenSetXY(2 + c * 12, 0);
        if (c == spawn_menu.category) {
            pspDebugScreenPrintf("[%s]", spawn_categories[c]);
        } else {
            pspDebugScreenPrintf(" %s ", spawn_categories[c]);
        }
    }

    // Count items in current category
    int category_count = 0;
    int category_indices[NUM_PROP_TYPES];
    for (int i = 0; i < NUM_PROP_TYPES; i++) {
        if (strcmp(prop_types[i].category, spawn_categories[spawn_menu.category]) == 0) {
            category_indices[category_count++] = i;
        }
    }

    // Items
    pspDebugScreenSetXY(0, 1);
    pspDebugScreenPrintf("--------------------------------------------------");

    int max_visible = 8;
    for (int i = 0; i < max_visible && i < category_count; i++) {
        int idx = spawn_menu.scroll_offset + i;
        if (idx >= category_count) break;
        int actual = category_indices[idx];

        pspDebugScreenSetXY(2, 2 + i);
        if (idx == spawn_menu.item_index) {
            pspDebugScreenPrintf("> %s", prop_types[actual].name);
        } else {
            pspDebugScreenPrintf("  %s", prop_types[actual].name);
        }

        // Show mass
        pspDebugScreenSetXY(35, 2 + i);
        pspDebugScreenPrintf("%.0fkg", prop_types[actual].mass);
    }

    pspDebugScreenSetXY(0, 11);
    pspDebugScreenPrintf("--------------------------------------------------");
    pspDebugScreenSetXY(0, 12);
    pspDebugScreenPrintf("L/R: Categories  U/D: Navigate  X: Spawn  O: Close");
}

void render_hud() {
    // Top-left: Tool, Health, Ammo
    pspDebugScreenSetXY(0, 0);
    pspDebugScreenPrintf("TOOL: %s", tool_names[current_tool]);

    pspDebugScreenSetXY(0, 1);
    pspDebugScreenPrintf("HP: %.0f/%.0f  ARMOR: %d", player.health, player.max_health, player.armor);

    if (current_tool >= TOOL_WEAPON_CROWBAR && current_tool < TOOL_MAX) {
        Weapon* w = &weapons[current_tool];
        pspDebugScreenSetXY(0, 2);
        if (w->ammo >= 0) {
            pspDebugScreenPrintf("AMMO: %d/%d  RESERVE: %d", w->ammo, w->max_ammo, reserve_ammo[current_tool]);
        } else {
            pspDebugScreenPrintf("AMMO: INFINITE");
        }
    }

    // Noclip indicator
    if (camera.noclip) {
        pspDebugScreenSetXY(35, 0);
        pspDebugScreenPrintf("[NOCLIP]");
    }

    // Tool Gun mode
    if (current_tool == TOOL_TOOLGUN) {
        pspDebugScreenSetXY(35, 1);
        pspDebugScreenPrintf("MODE: %s", toolgun_mode_names[current_toolgun_mode]);
    }

    // Physgun grab info
    if (grabbed_body) {
        pspDebugScreenSetXY(35, 2);
        pspDebugScreenPrintf("GRABBED: %.1fm", grab_distance);
    }

    // FPS
    pspDebugScreenSetXY(40, 16);
    pspDebugScreenPrintf("FPS: %.1f", fps);

    // Spawn menu hint
    if (!spawn_menu.show) {
        pspDebugScreenSetXY(25, 16);
        pspDebugScreenPrintf("L+R: SpawnMenu");
    }
}