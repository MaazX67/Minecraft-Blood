# Minecraft Blood — Checkpoints & EXE Steps

## Current checkpoint: C2 (passing)
**Status:** `blood check` PASS | `blood test --engine vm` PASS (17 passed, 0 failed) | IR emit PASS (`dist/ir/`, 34 shards)

### C1 scope delivered
- Maazstudio loading/title flow (staged loading, no Mojang branding). 
- Panorama asset refs (`panorama_0..5` + overlay) for title background model.
- Title menu: Singleplayer, Multiplayer, Minecraft Realms, Options..., Quit Game, Language, Accessibility.
- Screens modeled: Loading, Title, Singleplayer, Create World (Game/World/More + Flat type), Multiplayer, Realms, Options root, Video/Music/Controls/Accessibility/Language/Skin/Chat/Resource Packs/Telemetry/Credits, InWorld, Pause.
- Pause menu: Back to Game, Advancements, Statistics, Options, Report Bugs, Give Feedback, Save and Quit to Title.
- Click sound event (`ui.button.click`) and menu music id (`music.menu`).
- Fake flat world generator (16x128x16): bedrock / dirt / grass top (no real noise worldgen).
- Player physics: spawn, jump, gravity tick, ground collision, bounded movement.
- Camera: F5 cycle `FirstPerson -> ThirdPersonBack -> ThirdPersonFront`.
- HUD/player GUI state: health, hunger, armor, XP, hotbar slot, held item, crosshair/hotbar/hand flags.
- Inventory hotbar (9 slots) + selected item name.
- Block place/break on fake chunk.
- Mobs: Cow/Sheep/Zombie spawn + hostile chase tick.
- World time/day-night tick.

### C2 scope delivered (this pass)
- GameSession wrapper (app + inventory + mobs + time + rules + world meta + hand + debug).
- Hand swing/cooldown state (`hand_swing`, `hand_tick`).
- F3 debug overlay toggle + debug line (FPS/biome/day/coords model).
- Hotbar slot select + scroll.
- Game rules model (peaceful/daylight/keepInventory/mobGriefing/mobSpawning).
- Flat world meta + save metadata (`make_save`).
- Player damage/respawn.
- Mob damage/death + mob tick culling.
- Chat line/command stub (`/help ...`).
- World list + server list placeholder models.
- Video/controls settings line lists.
- Session start/tick/swing/debug/select-slot helpers.

### Build / verify (works now)
```powershell
$env:Path = [Environment]::GetEnvironmentVariable('Path','User') + ';' + $env:Path
cd "C:\Users\MY HOME\Desktop\Minecraft Blood"
blood check
blood test --engine vm
blood build main.blood --emit ir -o .\dist\ir
```

## EXE build (native Windows) — BLOCKED on this machine right now
`blood build main.blood -o .\dist\MinecraftBlood.exe` fails with:
`could not start clang.exe` (Clang 16+ + Windows SDK/MSVC libs required).

### One-time toolchain install
```powershell
winget install LLVM.LLVM
winget install Microsoft.VisualStudio.2022.BuildTools --override "--quiet --wait --add Microsoft.VisualStudio.Workload.VCTools --includeRecommended"
# Open a NEW terminal after install so PATH updates.
```

### Build exe after toolchain is installed
```powershell
$env:Path = [Environment]::GetEnvironmentVariable('Path','User') + ';' + $env:Path
cd "C:\Users\MY HOME\Desktop\Minecraft Blood"
blood check
blood test --engine vm
blood build main.blood -o .\dist\MinecraftBlood.exe
.\dist\MinecraftBlood.exe
```

Expected smoke output:
- `Maazstudio - Minecraft Blood prototype`
- Loading/title menu lines
- Fake world loaded + HUD line

## Next checkpoints (A-Z roadmap)
- C2: real game loop/input mapping, block interaction rules, hotbar keys 1-9, inventory screen model, hand swing/use model.
- C3: chunk map (multi-chunk), collision AABB, meshing data, player movement/step.
- C4: mobs AI/combat/health/death/drops, player damage/respawn/hunger tick.
- C5: save/load (world+player+inventory), world select/create real data model.
- C6: Win32 window + DX11 renderer (panorama, menu UI, HUD, chunk render), texture/font loader from local MC jar/assets.
- C7: audio (click/menu music), settings persistence, resource-pack discovery from local assets.
- C8: debug/F3 overlay, chat/commands stub, profiler counters.
- C9: networking/protocol stub, packaging/release exe.
- C10: parity polish against Java 26.4.1 feel (menus/HUD/timings), screenshot diff harness.

## Horizon-style discipline
- Clean-room only: no Mojang code/assets/jars committed.
- Local MC 26.4.1 jar/assets may be used for reference/extraction only.
- Every checkpoint ends with: `blood check` + `blood test --engine vm` + build command recorded.
- Branding: Maazstudio only.
