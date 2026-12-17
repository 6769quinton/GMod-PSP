# GMod-PSP Build Log

## 2026-12-16 - Initial Build Attempt

### Project Status
- Source files created: main.c, math.c, physics.c
- Headers: math.h, physics.h
- Build system: CMakeLists.txt, GitHub Actions workflow
- Assets: icon0.png, pic1.png, snd0.at3

### Build Environment
- Local: No pspdev installed (Windows/Git Bash environment)
- CI: GitHub Actions with pspdev/pspdev-action@v1

### Next Steps
1. Push to GitHub repository
2. Trigger GitHub Actions build
3. Download EBOOT.PBP artifact
4. Test on PPSSPP

### Known Issues to Fix After First Build
- [ ] Verify camera controls feel correct
- [ ] Check physics stability (tunneling, jitter)
- [ ] Optimize vertex submission (use VBOs/vertex arrays)
- [ ] Add proper crosshair rendering via GU
- [ ] Fix spawn menu rendering (debug screen overlay flickers)
- [ ] Add audio system
- [ ] Add texture loading
# Build trigger Wed Dec 16 20:02:45 PST 2026
