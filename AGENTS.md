# AGENTS.md — Minecraft Blood (Horizon Differential Parity)

## Mission
Build a 1:1 vanilla-parity clone of **Minecraft: Java Edition 26.4.1** in the **Blood programming language** (`anomalyco/blood`, installed `v0.0.28`), using Horizon's differential parity workflow. Never guess Minecraft mechanics from memory.

## Hard Rules (never break)
- NEVER commit Mojang/Microsoft code, assets, jars, decompiled Java source, or extracted textures to Git/GitHub.
- `.local/` is local-only and gitignored. Keep jars/decompiled sources/assets/caches there.
- No fake parity claims. A mechanic is `VERIFIED` only when `tools/parity.py` shows Blood output matches the Java 26.4.1 oracle within JVM float precision.
- Work in small atomic steps. Compile/test small probes before large builds.
- Before writing Blood code, inspect the decompiled Java source for the target method in `.local/26.4.1/sources/`.
- Keep commits clean: no build junk, no `.local/`, no jars/classes.

## Local Environment (discovered 2026-12-31, Windows laptop)
- OS: Windows 10 (10.0.19045.0), PowerShell available.
- Blood compiler: `C:\Users\MY HOME\AppData\Local\Programs\Blood\bin\blood.exe` (`blood 0.0.28 #905363dd, store vintage #b6a0044a`)
- Blood std/skill/docs: `C:\Users\MY HOME\AppData\Local\Programs\Blood\share\blood\` (`skill/SKILL.md`, `guide/*.md`, `std-store/`)
- Java runtime/compiler: **NOT FOUND on PATH** on laptop (`java`/`javac` missing).
- Python 3: **NOT FOUND on PATH** on laptop (`python`/`py` missing).
- Minecraft Java 26.4.1 jar (local reference): `C:\Users\MY HOME\AppData\Roaming\Migurinth\meta\versions\26.4.1\26.4.1.jar` (42,629,497 bytes)
- Assets index: `C:\Users\MY HOME\AppData\Roaming\Migurinth\meta\assets\indexes\36.json`
- No `.minecraft/versions/26.4.1/` directory found; Migurinth meta path is the reference.
- Decompiler: none installed on laptop.

## Codespace / Linux (preferred for heavy work)
When running inside GitHub Codespaces (Ubuntu 24.04), use these paths directly (do not search Windows paths):
- Blood: `/usr/local/bin/blood` (or `blood` on PATH; installed by `.devcontainer/setup.sh`, v0.0.28)
- Java: `java` / `javac` (OpenJDK 21, on PATH)
- Python: `python3` (on PATH)
- Vineflower: `.local/tooling/vineflower.jar`
- Minecraft 26.4.1 client jar: `.local/26.4.1/26.4.1.jar` (downloaded by setup.sh from official Mojang manifest; never commit)
- Decompiled sources: `.local/26.4.1/sources/` (generated locally by Vineflower; never commit)
- Build outputs: `.local/build/`

Heavy work (decompilation, native compilation, differential parity loops) runs in Codespaces/Linux to bypass Windows linker limits and use multi-core cloud CPU. Local Windows laptop is for editing/light checks only.

## Repo Layout
- `src/` — Blood engine source (`jmath.blood`, `rng.blood`, `aabb.blood`, `physics.blood`, `world.blood`, etc.)
- `tools/` — Python parity harness + decompiler/helper scripts (`parity.py`, `port_ledger.tsv`, decompile helpers)
- `oracles/` — tiny Java harnesses compiled against local `26.4.1.jar` (source only; compiled classes stay local/build)
- `.local/` — local-only: `26.4.1/` jar copy/sources, tooling, build outputs, caches (gitignored)
- `docs/` — notes/status/parity evidence
- `lib.blood`, `main.blood`, `package.blood` — previous v0.1 prototype baseline (kept until parity modules replace it)

## Blood 0.0.28 Rules (use these, not guesses)
- Read `C:\Users\MY HOME\AppData\Local\Programs\Blood\share\blood\skill\SKILL.md` before coding.
- Guides: `guide/language.md`, `guide/traps.md`, `guide/testing.md`, `guide/naming.md`, `guide/style.md`.
- Explicit module paths (`std.sys.Fs`, `std.sys.Stdio`, etc.); no imports. Bare `@prelude` names only where prelude provides them.
- Use `//` comments only (`/* */` refused). No trailing `;`.
- `let` is mutable (no `mut` keyword). Params are read borrows unless `mut`/`move`.
- `pub fn main() -> u8` for entrypoints; do not use FFI exit.
- Prefer `Vec<T>`, `Option<T>`, `Result<T,E>`, `?`/`catch`/`??` as per skill.
- For tests: `blood test` runs test blocks; `assert` wiring is automatic in tests.
- No unimplemented syntax. If compiler/stdlib blocks a feature, implement a clean zero-dependency workaround and document it here.

## Differential Parity Workflow (Horizon-style)
1. Pick one Java method/behavior. Add/update row in `tools/port_ledger.tsv` (`TODO` -> `IN_PROGRESS`).
2. Read decompiled Java source in `.local/26.4.1/sources/`.
3. Port to Blood in `src/`.
4. Build a small Blood probe/CLI that reads JSON input and emits JSON output.
5. Build Java oracle (`oracles/`) against local `26.4.1.jar` that reads same JSON and emits JSON.
6. Run `python tools/parity.py` (or equivalent harness) with identical inputs.
7. If outputs diverge beyond JVM precision, fix; do not mark verified.
8. Mark `VERIFIED` in ledger with command/evidence note. Commit.

## Build/Test Commands

Linux/Codespace (preferred):
```bash
blood --version
blood check
blood test --engine vm
blood build main.blood -o ./.local/build/MinecraftBlood-linux
python3 tools/parity.py
```

Windows laptop (light checks only):
```powershell
$blood = "C:\Users\MY HOME\AppData\Local\Programs\Blood\bin\blood.exe"
& $blood --version
& $blood check
& $blood test --engine vm
```

## Known Blockers / Workarounds
- Native `.exe` link needs Clang/LLVM + MSVC C++ Build Tools + Windows SDK (not installed locally). CI has this.
- Java/JDK missing: parity oracle cannot compile/run until JDK is available.
- Python missing: parity harness cannot run until Python is available.
- When blocked by missing toolchain, still produce Blood source + small compile checks and document exact blocker.

## Status
- v0.1 prototype exists (menu/world/player/mobs/combat/progression logic, VM tests passed previously).
- Phase 1 parity structure setup in progress.
