# GMod-PSP Research Document

## PSP Hardware Constraints
- CPU: MIPS Allegrex @ 333 MHz (max), typically 222 MHz
- RAM: 64 MB main RAM
- VRAM: 2 MB embedded DRAM (for framebuffer, textures, depth buffer)
- GPU: Fixed-function, no pixel shaders, 512x512 max texture size
- Storage: Memory Stick PRO Duo
- Display: 480x272 pixels

## Legal & Technical Reality Check

### What we CANNOT use from Garry's Mod:
- Source Engine binaries (proprietary, x86 only)
- VPhysics library (closed source, Havok-based)
- GLua implementation (Facepunch's custom Lua, closed source)
- Game assets (models, maps, textures - proprietary Valve/Facepunch IP)
- Engine source code (not publicly available)

### What we CAN legally use:
- Open-source engines designed for PSP
- Public domain / CC0 / MIT-licensed 3D assets
- Our own code written from scratch
- Open-source physics libraries (Box2D, Bullet - if they fit)
- Lua 5.1 (MIT license) - compiles for PSP
- PSP homebrew SDK (pspdev)

## Existing PSP Homebrew Engines/Ports to Research

1. **OpenStrike** - Clean-room Rust engine, ~12 MB RAM, 60 FPS, bakes lightmaps to vertex colors
2. **Xash3D FWGS PSP** - GoldSrc (Half-Life 1) port, different engine branch
3. **Cube 2: Sauerbraten PSP** - Open-source FPS engine
4. **Doom/Quake PSP ports** - Software rendering engines
5. **PSPGL / pspgu** - Homebrew graphics libraries

## Recommended Architecture

### Phase 1: Core Engine (Milestone 1)
- PSP toolchain setup (pspdev via GitHub Actions or local)
- Basic 3D renderer using sceGu (PSP's GPU API)
- First-person camera with nub/DPad controls
- Simple collision (AABB/OBB)
- Generated test geometry (room + boxes)

### Phase 2: Physics & Interaction (Milestone 2)
- Simple rigid-body physics (Box2D port or custom)
- Physgun-style object grabbing
- Basic tool system (spawn, delete, weld, color)
- Object spawning menu

### Phase 3: World & Content (Milestone 3)
- BSP map loader (simplified, or custom format)
- Model loader (OBJ/MDL simple format)
- Texture loader (PNG/TGA -> swizzled VRAM)
- Memory management (pool allocators, 64 MB budget)

### Phase 4: Gameplay (Milestone 4)
- Simple NPCs (state machines, pathfinding on navmesh)
- Weapons (crowbar, pistol, SMG)
- Health/damage system
- Save/load

### Phase 5: Lua Scripting (Milestone 5)
- Lua 5.1 embedded
- Expose engine API to Lua (spawn, physics, UI)
- Sandbox environment for user scripts

## Asset Pipeline (Host-side)
- Blender -> custom PSP format converter
- Source BSP -> custom format (if legally usable maps)
- Texture atlas generation (512x512 limit)
- Lightmap baking to vertex colors

## Memory Budget (64 MB)
- Framebuffer (2x 480x272x16bit): ~0.5 MB
- Depth buffer: ~0.25 MB
- Texture VRAM: ~1.5 MB (swizzled)
- Main RAM: ~56 MB for engine, physics, Lua, assets
- Audio: ~2 MB
- Safety margin: ~4 MB

## Controls Mapping
- Analog nub: Move/strafe
- D-Pad: Look (or face buttons for look)
- L/R triggers: Tool modes / weapon select
- Cross/Start: Jump / Pause
- Square: Use/Interact
- Triangle: Spawn menu
- Circle: Physgun/Tool

## Next Steps
1. Set up pspdev toolchain
2. Create minimal EBOOT.PBP that draws a triangle
3. Build out renderer, camera, input
4. Test on PPSSPP emulator
