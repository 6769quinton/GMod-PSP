# GMod-PSP Progress Log

## 2026-12-16 - Project Initialization & Milestone 1 Complete

### Completed:
- [x] Created project directory structure (src/, include/, assets/, build/, tools/)
- [x] Created RESEARCH.md with feasibility analysis
- [x] Created TODO.md with milestone breakdown
- [x] Created CMakeLists.txt for PSP toolchain
- [x] Created GitHub Actions workflow (.github/workflows/build.yml)
- [x] Created main.c with basic PSP renderer (sceGu)
- [x] Created math library (vec3, mat4 operations)
- [x] Created physics system (AABB collision, impulse resolution, raycasting)
- [x] Created tool system (Physgun, Tool Gun, Crowbar, Pistol, SMG)
- [x] Created spawn menu with 5 prop types
- [x] Created build.sh script
- [x] Created minimal PNG assets (icon0.png, pic1.png, snd0.at3)
- [x] Initialized git repository
- [x] Created BUILD_LOG.md

### In Progress:
- [ ] Set up pspdev toolchain (via GitHub Actions)
- [ ] Build and test EBOOT.PBP
- [ ] Physics stability improvements
- [ ] Better crosshair rendering

### Blockers:
- No local pspdev installation - will use GitHub Actions
- Need to push to GitHub to trigger build

### Next Steps:
1. Push to GitHub repository
2. Trigger GitHub Actions build
3. Download EBOOT.PBP artifact
4. Test on PPSSPP emulator

---

## Technical Notes

### Renderer Architecture:
- Double-buffered 16-bit color (5650 format)
- Depth buffer (16-bit)
- ~1.2 MB VRAM free for textures
- Fixed-function pipeline via sceGu
- Immediate mode vertex submission (36 verts per box)

### Physics System:
- Simple rigid body with AABB collision
- Impulse-based collision response
- 4 solver iterations per frame
- Position correction (Baumgarte stabilization)
- Raycasting for physgun/weapons
- Max 128 bodies, 256 contacts

### Test Scene:
- Room: 6 static bodies (floor, 4 walls, ceiling)
- 5 dynamic props spawned initially
- Camera: FPS-style with analog nub movement, D-Pad look
- Debug overlay: FPS, position, rotation, body count, tool

### Controls:
- Analog nub: Move/strafe
- D-Pad: Look (pitch/yaw)
- Cross: Jump / Primary fire (context-sensitive)
- Circle: Crouch / Cancel menu
- Triangle: Toggle spawn menu
- Square: Cycle tools / Secondary fire (punt)
- L/R Triggers: Up/Down (noclip)
- Select: Reset to Physgun
- Start: Exit

### Tools:
1. **Physgun** - Grab, move, rotate, throw objects (Cross=grab, Square=throw)
2. **Tool Gun** - Spawn menu (Triangle), future: weld, color, remover
3. **Crowbar** - Melee, 25 damage, 2m range
4. **Pistol** - Hitscan, 10 damage, 100m range
5. **SMG** - Hitscan, 5 damage, 100m range, rapid fire

### Spawnable Props:
- Cube (1x1x1, 10kg)
- Tall Box (0.5x2x0.5, 5kg)
- Wide Box (2x0.5x2, 20kg)
- Plank (2x0.2x0.5, 2kg)
- Sphere-approx (0.8x0.8x0.8, 8kg)

### Memory Layout:
- Framebuffers: 2 × 480 × 272 × 2 bytes = ~512 KB
- Depth buffer: 480 × 272 × 2 bytes = ~256 KB
- Remaining VRAM: ~1.2 MB for textures
- Main RAM: 64 MB (20 MB heap reserved)
- Physics: ~128 bodies × ~200 bytes = ~25 KB
