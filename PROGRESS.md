# GMod-PSP Progress Log

## 2026-12-16 - Project Initialization

### Completed:
- [x] Created project directory structure (src/, include/, assets/, build/, tools/)
- [x] Created RESEARCH.md with feasibility analysis
- [x] Created TODO.md with milestone breakdown
- [x] Created CMakeLists.txt for PSP toolchain
- [x] Created GitHub Actions workflow (.github/workflows/build.yml)
- [x] Created main.c with basic PSP renderer (sceGu)
- [x] Created build.sh script
- [x] Created minimal PNG assets (icon0.png, pic1.png, snd0.at3)

### In Progress:
- [ ] Set up pspdev toolchain (via GitHub Actions)
- [ ] Build and test EBOOT.PBP

### Blockers:
- No local pspdev installation - will use GitHub Actions
- Need to push to GitHub to trigger build

### Next Steps:
1. Initialize git repository
2. Push to GitHub
3. Trigger GitHub Actions build
4. Download EBOOT.PBP artifact
5. Test on PPSSPP emulator

---

## Technical Notes

### Renderer Architecture:
- Double-buffered 16-bit color (5650 format)
- Depth buffer (16-bit)
- ~1.2 MB VRAM free for textures
- Fixed-function pipeline via sceGu

### Test Scene:
- 5 boxes forming a room + 1 prop
- Camera: FPS-style with analog nub movement, D-Pad look
- Debug overlay: FPS, position, rotation, box count

### Controls:
- Analog nub: Move/strafe
- D-Pad: Look (pitch/yaw)
- Cross: Jump
- Circle: Crouch
- L/R Triggers: Up/Down
- START: Exit

### Memory Layout:
- Framebuffers: 2 × 480 × 272 × 2 bytes = ~512 KB
- Depth buffer: 480 × 272 × 2 bytes = ~256 KB
- Remaining VRAM: ~1.2 MB for textures
- Main RAM: 64 MB (20 MB heap reserved)
