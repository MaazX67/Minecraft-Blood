# Parity (Minecraft Java Edition 26.4.1 feel)

This project is a clean-room Blood implementation. It does not ship or copy Mojang code/assets.
Local parity work uses the user's own legally owned Minecraft Java Edition 26.4.1 install.

## Local inputs (never commit)
- Game jar: user-provided path, e.g. `%APPDATA%\.minecraft\versions\<version>\<version>.jar`
- Assets: `%APPDATA%\.minecraft\assets\indexes\<index>.json` + `objects/` hash files
- Optional extracted data: run vanilla data generators/exporters locally into `.local/` (gitignored)

## What "same feel" means for v0.1
- Boot flow: startup/load screen -> title/main menu.
- Loading screen: darkened/blurred panorama background, progress bar, status text, staged loading (resources, assets, fonts, world prep). Brand text is **Maazstudio** (not Mojang).
- Main menu: panorama background, centered title logo area, splash text, buttons with Minecraft-like layout/order: Singleplayer, Multiplayer, Options, Quit Game (Realms/Accessibility/Language later), version/copyright line.
- World creation: name, game mode, difficulty, seed, create/cancel.
- Settings: basic controls/video/audio/UI slices only in v0.1; full parity later.
- Font/style: use bitmap font metrics/layout compatible with Minecraft font atlases when local assets are provided; fallback built-in bitmap font for dev.

## Asset/resource map (read from local jar/assets)
Loading/title UI resources to load when available:
- `assets/minecraft/textures/gui/title/background/panorama_0..5.png` (or panorama overlay path by version)
- `assets/minecraft/textures/gui/title/minecraft.png` (title logo; v0.1 can render "MAAZSTUDIO" text/logo instead)
- `assets/minecraft/textures/gui/sprites/widget/button.png`, `button_highlighted.png`, `button_disabled.png` (version-dependent paths)
- `assets/minecraft/textures/gui/options_background.png` / dirt/menu background fallbacks (version-dependent)
- `assets/minecraft/font/*.json` + font textures
- `assets/minecraft/texts/splashes.txt`
- `assets/minecraft/sounds.json` + menu music IDs (`music.menu`) for later

## Bytecode/classes to inspect locally for behavior parity (do not copy code)
Use user's own 26.4.1 jar with a decompiler/read-only inspector locally:
- `net.minecraft.client.gui.screens.LoadingOverlay` (loading stages/progress/fade)
- `net.minecraft.client.gui.screens.TitleScreen` (main menu layout/buttons/panorama)
- `net.minecraft.client.gui.screens.worldselection.*` (world select/create)
- `net.minecraft.client.gui.screens.options.*` (settings screens)
- `net.minecraft.client.gui.components.*` (button/widget behavior)
- `net.minecraft.client.renderer.PanoramaRenderer` / cube map rendering

Parity method: observe behavior, record inputs/outputs/timings/layout constants, reimplement clean-room.

## Resource loading contract (Blood)
- `ResourceLocator` accepts `minecraft_jar_path` and `assets_dir` (or auto-detect from `%APPDATA%\.minecraft`).
- Reads jar as ZIP (central directory) and streams entries by name.
- Reads assets index JSON to resolve hash objects.
- Missing assets => deterministic fallback (solid colors/built-in font/placeholder panorama) so game still boots.

## Legal/clean-room
- No Mojang assets committed.
- No decompiled source committed.
- No proprietary jar bytes committed.
- "Maazstudio" branding replaces Mojang branding in boot/loading.
