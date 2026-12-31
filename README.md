<div align="center">

# Minecraft Blood

**A clean-room Minecraft Java 26.4.1-feel replica prototype, written in [Blood](https://blood-lang.org).**  
*Maazstudio build. No Mojang code. No Mojang assets.*

[![Build](https://img.shields.io/badge/build-GitHub_Actions-2ea44f?logo=githubactions&logoColor=white)](.github/workflows/release.yml)
[![Blood](https://img.shields.io/badge/language-Blood-b1002e)](https://blood-lang.org)
[![Target](https://img.shields.io/badge/target-Minecraft_Java_26.4.1-3C8527)](docs/JAVA_2641_MENU_BOOK.md)
[![Tests](https://img.shields.io/badge/tests-32_passed_(VM)-1f6feb)](docs/STATUS_FULL_AZ.txt)
[![License](https://img.shields.io/badge/license-MIT-black)](LICENSE)

</div>

---

## What this is

**Minecraft Blood** is a clean-room systems replica prototype targeting the feel of **Minecraft Java Edition 26.4.1**.  
It is built in **Blood** (native language) with Horizon-style parity discipline: behavior is treated as spec, systems are deterministic/tested, and local Mojang files are used only as private reference/oracle input (never committed).

> Status: **A-Z systems prototype (C8)** â€” menus, settings, fake flat world, HUD/player, mobs/combat/PvP, inventory/crafting model, portals, and Ender Dragon progression are implemented and VM-tested. Native Win32/DX11 renderer is the next layer.

## Highlights

- **Maazstudio boot flow** (no Mojang branding)
- **26.4.1-style menus**: Title, Welcome popup, Singleplayer, Create World (Flat), Multiplayer, Realms, Pause, Death/Credits flow
- **Settings screens**: Video, Music & Sounds, Controls, Accessibility, Language, Skin, Chat, Resource Packs, Telemetry, Credits, Mouse, Keybinds
- **Fake flat world**: 16x128x16 chunk (bedrock / dirt / grass)
- **Player systems**: movement, jump, gravity, collision bounds, sprint/sneak, air/saturation, hunger/eat, damage/respawn, XP
- **HUD/GUI model**: health, hunger, armor, XP, hotbar, held item, crosshair, hand, debug overlay
- **Camera**: F5 cycle (first-person / third-person back / third-person front)
- **Mobs**: Cow, Sheep, Pig, Chicken, Villager, Zombie, Skeleton, Creeper, Spider, Enderman, Blaze, Ender Dragon
- **Combat/PvP**: attack cooldown, weapon damage, armor reduction, PvP hit resolution
- **Progression**: Nether portal -> 12 Eyes of Ender -> End portal -> Ender Dragon fight -> Credits
- **End-to-end VM test**: menu to Ender Dragon defeat/credits passes

## Run (Windows)

- **MCBlood.exe** (DX10, 1:1 26.4.1 title/menu UI) - built by GitHub Actions (dist/MCBlood.exe / dist/BloodLauncher.exe)
- Runtime assets are loaded from your local %APPDATA%\Migurinth\meta\versions\26.4.1\26.4.1.jar (fallback .minecraft).
- Smoke test: MCBlood.exe --smoke-test

## Play now (Web)

**GitHub Pages (auto-updated on every push to `main`):** https://maazx67.github.io/Minecraft-Blood/

- Runs in browser (854x480, 60 FPS render / 20 TPS tick).
- Procedural Minecraft-palette textures by default.
- For real 26.4.1 textures: click **Load 26.4.1.jar** (or drag-drop your local `26.4.1.jar`). Textures are decoded locally in your browser; no Mojang assets are committed to this repo.

## Quick start (Windows)

### Prerequisites
- [Blood](https://blood-lang.org) compiler (`blood 0.0.28`)
- For native `.exe` linking: **LLVM/Clang 16+** + **Visual Studio Build Tools (C++ workload) + Windows SDK**

Install Blood (Windows, PowerShell):
```powershell
$installer = "$env:TEMP\blood-install.ps1"
Invoke-WebRequest -Uri "https://raw.githubusercontent.com/anomalyco/blood/v0.0.28/tools/install/install.ps1" -OutFile $installer
pwsh -NoProfile -ExecutionPolicy Bypass -File $installer -Version 0.0.28
# open a new terminal, then:
blood --version
```

### Check + test
```powershell
blood check
blood test --engine vm
```

### Build native EXE (when toolchain is installed)
```powershell
.\build_exe.ps1
# output: .\dist\MinecraftBlood.exe
```

Manual build:
```powershell
New-Item -ItemType Directory -Force -Path .\dist | Out-Null
blood build main.blood -o .\dist\MinecraftBlood.exe
```

## Release build (GitHub Actions)

This repo includes a Windows release workflow: [`.github/workflows/release.yml`](.github/workflows/release.yml)

- Runs `blood check`
- Runs `blood test --engine vm`
- Builds `MinecraftBlood.exe`
- Publishes release assets on tag push (`v*`)

Create the v0.1 release:
```bash
git tag v0.1
git push origin v0.1
```

## Project layout

```text
.
â”œâ”€â”€ main.blood                  # Smoke/demo entrypoint
â”œâ”€â”€ lib.blood                   # Core game systems prototype
â”œâ”€â”€ package.blood               # Blood package manifest
â”œâ”€â”€ build_exe.ps1               # Local Windows build script
â”œâ”€â”€ docs/
â”‚   â”œâ”€â”€ CHECKPOINTS.md
â”‚   â”œâ”€â”€ JAVA_2641_MENU_BOOK.md
â”‚   â”œâ”€â”€ STATUS_FULL_AZ.txt
â”‚   â””â”€â”€ STATUS_C4.txt
â”œâ”€â”€ .github/workflows/release.yml
â””â”€â”€ tools/blood/                # Bundled Blood compiler + licenses (for CI)
```

## Architecture / parity discipline

See:
- [ARCHITECTURE.md](ARCHITECTURE.md)
- [parity.md](parity.md)
- [docs/JAVA_2641_MENU_BOOK.md](docs/JAVA_2641_MENU_BOOK.md)

Principles:
- Clean-room implementation only
- No Mojang assets/jars committed
- Deterministic systems + tests
- Subsystem boundaries (core/UI/render/audio/world/net)
- Checkpointed progress (`check` + `test` + build artifact)

## Current status

- [x] C1: menus + fake flat world + HUD/player/camera basics
- [x] C2: session systems (hand/debug/hotbar/save meta/chat/world lists)
- [x] C3: registries/settings/menu completeness
- [x] C4: combat/stats/crafting/block-item helpers
- [x] C5-C8: mobs/PvP/food/xp/weather/portals/dragon progression/end-to-end flow
- [ ] C6: Win32 + DX11 renderer/window/input loop
- [ ] C7: Audio + texture/font atlas loading from local MC assets
- [ ] C8+: Save/load, networking, real meshing, full visual parity

## Legal

This project is a **clean-room fan prototype** for research/engineering.  
It is **not affiliated with Mojang or Microsoft**.  
Do not commit or redistribute Mojang/Minecraft proprietary assets, jars, or decompiled source.

## Credits

- **Maazstudio** â€” project direction / build
- **Blood** â€” language/toolchain
- Minecraft is a trademark of Mojang Synergies AB.

