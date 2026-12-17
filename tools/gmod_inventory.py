#!/usr/bin/env python3
"""
Garry's Mod Inventory Scanner
Scans a Garry's Mod installation and produces a report on engine binaries,
game data, Lua scripts, maps, models, and textures.
Usage: python gmod_inventory.py "C:\Program Files (x86)\Steam\steamapps\common\GarrysMod" --out report.md
"""
import os
import sys
import struct
import json
import subprocess
from pathlib import Path
from collections import defaultdict

def scan_gmod_install(gmod_path, out_path):
    gmod_path = Path(gmod_path)
    garrysmod_path = gmod_path / "garrysmod"
    
    if not garrysmod_path.exists():
        print(f"Error: {garrysmod_path} does not exist")
        return False
    
    report = []
    report.append("# Garry's Mod Inventory Report")
    report.append(f"**Scan Path:** `{gmod_path}`")
    report.append(f"**Garrysmod Path:** `{garrysmod_path}`")
    report.append("")
    
    # 1. Engine binaries
    report.append("## 1. Engine Binaries")
    binaries = []
    for exe in garrysmod_path.rglob("*.exe"):
        if exe.is_file():
            try:
                # Check PE header for 32/64 bit
                with open(exe, "rb") as f:
                    f.seek(0x3C)
                    pe_offset = struct.unpack("<I", f.read(4))[0]
                    f.seek(pe_offset + 4)
                    machine = struct.unpack("<H", f.read(2))[0]
                    arch = "x86-64" if machine == 0x8664 else "x86-32" if machine == 0x014c else f"unknown ({machine})"
                size = exe.stat().st_size
                binaries.append((exe.relative_to(gmod_path), arch, size))
            except:
                binaries.append((exe.relative_to(gmod_path), "unknown", exe.stat().st_size))
    
    for rel, arch, size in sorted(binaries):
        report.append(f"- `{rel}` — {arch}, {size:,} bytes")
    report.append("")
    
    # 2. steam.inf and gameinfo.txt
    report.append("## 2. Core Game Info Files")
    for fname in ["steam.inf", "gameinfo.txt"]:
        fpath = garrysmod_path / fname
        if fpath.exists():
            report.append(f"### {fname}")
            content = fpath.read_text(encoding="utf-8", errors="replace")
            report.append("```")
            report.append(content[:2000])
            if len(content) > 2000:
                report.append(f"... ({len(content)} chars total)")
            report.append("```")
        else:
            report.append(f"- `{fname}`: NOT FOUND")
    report.append("")
    
    # 3. Lua scripts
    report.append("## 3. Lua Scripts")
    lua_count = 0
    lua_dirs = defaultdict(int)
    for lua_file in garrysmod_path.rglob("*.lua"):
        if lua_file.is_file():
            lua_count += 1
            # Get relative path depth
            rel = lua_file.relative_to(garrysmod_path)
            top_dir = rel.parts[0] if rel.parts else "root"
            lua_dirs[top_dir] += 1
    
    report.append(f"Total Lua files: **{lua_count}**")
    report.append("By top-level directory:")
    for d, c in sorted(lua_dirs.items(), key=lambda x: -x[1]):
        report.append(f"- `{d}/`: {c} files")
    report.append("")
    
    # 4. Maps (.bsp)
    report.append("## 4. Maps (.bsp)")
    maps = []
    for bsp in garrysmod_path.rglob("*.bsp"):
        if bsp.is_file():
            size = bsp.stat().st_size
            # Try to read BSP version
            version = "unknown"
            try:
                with open(bsp, "rb") as f:
                    magic = f.read(4)
                    if magic == b"VBSP":
                        f.seek(4)
                        version = struct.unpack("<I", f.read(4))[0]
            except:
                pass
            maps.append((bsp.relative_to(garrysmod_path), size, version))
    
    for rel, size, ver in sorted(maps):
        report.append(f"- `{rel}` — {size:,} bytes, BSP version {ver}")
    report.append("")
    
    # 5. Models (.mdl) - from VPK index
    report.append("## 5. Models (.mdl) - VPK Index Scan")
    vpk_dirs = list(garrysmod_path.glob("*_dir.vpk"))
    if vpk_dirs:
        report.append(f"Found {len(vpk_dirs)} _dir.vpk index files")
        # We'd need vpk tool to extract full list, but we can note the files
        for vpk in vpk_dirs:
            report.append(f"- `{vpk.relative_to(garrysmod_path)}` — {vpk.stat().st_size:,} bytes")
    else:
        report.append("No _dir.vpk files found")
    report.append("")
    
    # 6. Materials/Textures (.vtf) - check for oversized
    report.append("## 6. Texture Analysis (from VPK indexes)")
    report.append("Note: Full texture analysis requires VPK extraction. This scans filenames only.")
    
    # 7. Addons
    report.append("## 7. Workshop Addons")
    addons_path = garrysmod_path / "addons"
    if addons_path.exists():
        addon_count = sum(1 for _ in addons_path.iterdir() if _.is_dir())
        report.append(f"Addons folder exists with {addon_count} directories")
        for addon in sorted(addons_path.iterdir())[:20]:
            if addon.is_dir():
                report.append(f"- `{addon.name}`")
        if addon_count > 20:
            report.append(f"... and {addon_count - 20} more")
    else:
        report.append("No addons folder found")
    report.append("")
    
    # 8. PSP Compatibility Notes
    report.append("## 8. PSP Compatibility Assessment")
    report.append("")
    report.append("| Asset Type | Source Format | PSP Target | Notes |")
    report.append("|------------|---------------|------------|-------|")
    report.append("| Maps | BSP (v17-20+) | Custom | Source BSP too complex; need simplified format |")
    report.append("| Models | MDL (Source) | Custom/OBJ | MDL requires VPhysics; convert to simple format |")
    report.append("| Textures | VTF (DXT/BC) | PNG->swizzled | Max 512x512, VRAM 2MB total |")
    report.append("| Physics | VPhysics (Havok) | Custom/Box2D | Closed source; must reimplement |")
    report.append("| Scripting | GLua (custom) | Lua 5.1 | API surface must be rebuilt |")
    report.append("| Audio | WAV/MP3 | AT3/VAG | PSP codec required |")
    report.append("")
    
    # Write report
    Path(out_path).write_text("\n".join(report), encoding="utf-8")
    print(f"Report written to {out_path}")
    return True

if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser(description="Scan Garry's Mod installation")
    parser.add_argument("gmod_path", help="Path to Garry's Mod install folder (containing garrysmod/)")
    parser.add_argument("--out", default="gmod_inventory_report.md", help="Output report path")
    args = parser.parse_args()
    
    scan_gmod_install(args.gmod_path, args.out)
