# GMod-PSP TODO List

## Milestone 1: Core Engine & Renderer [IN PROGRESS]
- [ ] Set up pspdev toolchain (GitHub Actions workflow)
- [ ] Create project structure (src/, include/, assets/, build/)
- [ ] Write CMakeLists.txt for pspdev
- [ ] Minimal main.c - initialize PSP, create EBOOT.PBP
- [ ] Basic sceGu renderer setup (double-buffered, depth)
- [ ] First-person camera with nub/DPad controls
- [ ] Generated test scene (room + 5 boxes)
- [ ] FPS counter and debug overlay
- [ ] Test on PPSSPP, verify rendering

## Milestone 2: Physics & Interaction
- [ ] Simple rigid-body physics (custom or Box2D)
- [ ] Physgun-style object grabbing
- [ ] Basic tool system (spawn, delete, color)
- [ ] Object spawning menu (triangle button)
- [ ] Object manipulation (rotate, freeze, weld)

## Milestone 3: World & Content Loading
- [ ] Custom map format (simple BSP-like or OBJ-based)
- [ ] Model loader (simple OBJ or custom format)
- [ ] Texture loader with VRAM swizzling
- [ ] Memory pool allocators
- [ ] Asset converter (host-side Python/Blender script)

## Milestone 4: Gameplay Features
- [ ] Simple NPCs (state machine AI)
- [ ] Weapons (crowbar, pistol, SMG)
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
