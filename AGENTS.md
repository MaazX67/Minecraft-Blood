# Minecraft Blood

Clean-room Minecraft Java Edition 26.4.1-feel voxel game in Blood. No Mojang code/assets/data copied.

## Hard rules
- Read `.opencode/skills/blood/SKILL.md` before writing/modifying any `.blood` file. Never guess syntax from Rust/C/Java.
- After every `.blood` edit: run `blood check`. Run `blood test` before concluding a turn. Run `blood build` when producing binaries.
- Use native Windows Blood toolchain (`blood 0.0.28`) installed at `%LOCALAPPDATA%\Programs\Blood\bin\blood.exe`.
- No decompiling/copying proprietary Minecraft `.jar` files or copyrighted assets. Implement mechanics/data structures/shaders from first principles and open specs.
- User may supply their own legally owned Minecraft 26.4.1 files for local data extraction/oracle comparison; extracted outputs stay local and uncommitted.

## Goal
- Full gameplay-feel parity target: chunks, 64-bit seed terrain, biomes, block/item registries, inventory, crafting, physics/AABB collision, lighting, entities/AI, UI, save/load, multiplayer protocol later.
- Performance-first: flat/bit-packed chunk arrays, greedy meshing, frustum/occlusion culling, zero-allocation hot loops, fixed-size integer math where possible.
- Rendering backend abstraction: core sim decoupled from renderer. First backend target: DirectX 11 via C FFI (`d3d11.dll`/`dxgi.dll`) on Windows; keep interface backend-agnostic.

## Verification loop
1. Edit small.
2. `blood check`
3. `blood test`
4. only then claim done.
