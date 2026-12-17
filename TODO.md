# GMod-PSP TODO List

## Milestone 1: Core Engine & Renderer [COMPLETED]
- [x] Set up pspdev toolchain (GitHub Actions workflow)
- [x] Create project structure (src/, include/, assets/, build/)
- [x] Write CMakeLists.txt for pspdev
- [x] Minimal main.c - initialize PSP, create EBOOT.PBP
- [x] Basic sceGu renderer setup (double-buffered, depth)
- [x] First-person camera with nub/DPad controls
- [x] Generated test scene (room + props)
- [x] FPS counter and debug overlay
- [x] Basic physics system (AABB collision, impulse resolution)
- [x] Tool system (Physgun, Tool Gun, Crowbar, Pistol, SMG)
- [x] Object spawning menu
- [x] Object manipulation (grab, throw, rotate)

## Milestone 2: Physics & Interaction Polish [IN PROGRESS]
- [ ] Improve physics stability (more solver iterations, better friction)
- [ ] Add welding/constraints between bodies
- [ ] Add freeze/unfreeze functionality
- [ ] Improve physgun (scroll distance, rotate with face buttons)
- [ ] Add tool gun modes (weld, color, material, remover)
- [ ] Add proper crosshair rendering via GU (not debug screen)

## Milestone 3: World & Content Loading
- [ ] Custom map format (simple BSP-like or OBJ-based)
- [ ] Model loader (simple OBJ or custom format)
- [ ] Texture loader with VRAM swizzling
- [ ] Memory pool allocators
- [ ] Asset converter (host-side Python/Blender script)

## Milestone 4: Gameplay Features
- [ ] Simple NPCs (state machine AI)
- [ ] Weapons with ammo, reload, spread
- [ ] Health/damage system
- [ ] Basic HUD (health, ammo, weapon name)
- [ ] Save/load system

## Milestone 5: Lua Scripting
- [ ] Embed Lua 5.1
- [ ] Engine API bindings (spawn, physics, UI)
- [ ] Sandbox environment
- [ ] Example Lua tools/weapons

## Ongoing
- [ ] Optimize for 60 FPS on PSP-3000
- [ ] Memory profiling and optimization
- [ ] Battery life considerations
- [ ] Documentation
