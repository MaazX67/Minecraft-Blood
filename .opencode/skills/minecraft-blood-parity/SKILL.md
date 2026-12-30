---
name: minecraft-blood-parity
description: Build the clean-room Minecraft Java 26.4.1-feel game in Blood. Use when editing Minecraft Blood code, comparing against running Java Minecraft, extracting local asset names, or implementing menu/loading/settings parity.
---

# Minecraft Blood Parity

## Goal
Clean-room Minecraft Java Edition 26.4.1 feel in Blood. No Mojang code/assets committed. Brand boot as Maazstudio.

## Rules
- Read `.opencode/skills/blood/SKILL.md` before editing `.blood` files.
- After every `.blood` edit: `blood check`; before concluding: `blood test --engine vm` (native tests need clang/lld-link/MSVC).
- Never copy/decompile-commit Mojang jars/assets. Use user-owned local jar/assets only for reference/extraction.
- No worldgen/world creation implementation until menu/settings parity is solid (current scope).

## Local reference (this machine)
- Running MC: Migurinth profile `assest blood` (`%APPDATA%\Migurinth\profiles\assest blood`), Java 26.4.1 jar at `%APPDATA%\Migurinth\meta\versions\26.4.1\26.4.1.jar`, assets index `%APPDATA%\Migurinth\meta\assets\indexes\36.json`.
- Capture live screen: PrintWindow on javaw process; monitor script at `%LOCALAPPDATA%\Temp\opencode\mc_monitor.ps1` writes to `%LOCALAPPDATA%\Temp\opencode\mc-monitor\`.
- Logs: profile `logs\launcher_log.txt`.

## UI parity checklist (v0.1)
- Loading: Maazstudio stage -> progress -> title.
- Title: panorama, logo, splash, Singleplayer/Multiplayer/Minecraft Realms/Options.../Quit Game, language/accessibility icons, version/copyright.
- Buttons: hover/press state, click sound event `ui.button.click`.
- Settings: root/options categories, Video/Music & Sounds/Controls/Language/Accessibility/Done; values persist.
- Resource source: local jar/assets when present, deterministic fallback when missing.

## Compare workflow
1. Capture real Java screen.
2. Record layout/text/button IDs/states in `docs/JAVA_2641_MENU_BOOK.md`.
3. Implement in Blood model/UI.
4. `blood check` + `blood test --engine vm`.
5. Save capture + notes in `.local/monitor/`.
