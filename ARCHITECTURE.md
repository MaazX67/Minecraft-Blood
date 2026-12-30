# Architecture (Minecraft Blood)

## Reference method (Horizon-style parity discipline, clean-room)
- Treat vanilla behavior as spec; prove behavior with harnesses that compare same inputs/outputs.
- Never ship/copy Mojang assets/code. If user provides their own MC 26.4.1 install, extract data (block states/models/loot tables) locally with a preparer tool; keep generated data out of git.
- Build subsystem-by-subsystem with deterministic tests: core math/noise/RNG -> chunks/world -> rendering -> gameplay.

## What Horizon used to get "same replica" feel (discipline we copy)
- **Clean-room reimplementation**, not decompiled code shipped: reads same worlds, aims for same rules/terrain/output.
- **Own copy of game data**: preparer imports user's own official client/server jars, verifies checksums, runs vanilla data generators/exporters, extracts assets/data locally. No Mojang files committed.
- **Oracle/harness parity**: automated harnesses feed same inputs to Horizon and real vanilla, compare outputs.
- **Deterministic core**: Java Random-compatible RNG, fixed-point/bit-identical math where needed, vanilla generation stages mirrored.
- **Subsystem split**: core primitives/math/noise/paletted storage; world/chunk/region/nbt/worldgen; protocol; client render; server logic.

## v0.1 (this turn) - done
- Maazstudio boot/loading flow model (staged progress, no Mojang branding).
- Title menu model (Singleplayer/Multiplayer/Options/Quit), settings model, world-create model.
- Resource locator model (local jar/assets path + builtin fallback).
- Chunk core (16x256x16 flat `u16` blocks), coords/indexing, get/set, flat terrain generator.
- `blood check` + `blood test --engine vm` passing.

## Next phases

### Phase 2 - Window + renderer (DX11 first)
- Win32 window + input via FFI.
- D3D11 device/swapchain/shaders via C FFI.
- Actual loading screen render: panorama blur/background, progress bar, Maazstudio wordmark.
- Main menu render: panorama cube, buttons/widgets, splash, version text.
- Chunk mesher (greedy meshing), texture atlas, camera, frustum culling.

### Phase 3 - Worldgen + lighting
- Noise terrain, biomes, caves/rivers/structures (data-driven).
- Skylight/blocklight propagation, chunk rebuild queue.

### Phase 4 - Gameplay parity
- Player physics + AABB collision.
- Inventory, crafting, block breaking/placing, drops.
- Entities/mobs/AI basics.
- Save/load (Anvil-compatible reader/writer) and networking later.

## Module map (target)
- `src/core/` - math, pos, rng, direction
- `src/world/` - block, chunk, section, world, gen
- `src/render/` - mesh, camera, backend trait
- `src/game/` - player, physics, inventory
- `src/platform/` - win32/dx11 ffi

## Local parity assets
- Place/point to your own Minecraft Java 26.4.1 `.jar` and assets locally.
- Never commit `.jar`, extracted assets, or decompiled output (`.local/` gitignored).
