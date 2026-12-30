# Minecraft Java 26.4.1 Menu/Settings Book (observed from running game)

Source: live Migurinth launch of Java 26.4.1 (`assest blood` profile), local jar/assets under `%APPDATA%\Migurinth\meta`.
This is clean-room reference notes only. No Mojang code/assets copied.

## Boot / first-run
- First screen observed: **Welcome to Minecraft!** (blurred panorama background, MINECRAFT logo + JAVA EDITION)
  - Text: "Would you like to enable the Narrator or visit the Accessibility Settings?"
  - Buttons: `Narrator: OFF`, `Music & Sounds...`, `Accessibility Settings...`, `Language...`, `Continue`
- Log confirms load: LWJGL 3.4.3, SDL windows, OpenGL 3.3 (Intel HD 4000), Vulkan unavailable fallback, resource reload, font unifont loads, sound engine OpenAL, atlas builds (particles/celestials/gui/blocks/items/etc).

## Title screen (main menu)
- Panorama cube background + overlay/darkening.
- Center: MINECRAFT logo, below it `JAVA EDITION`.
- Yellow splash text right of logo (example seen: `Slow acting portals!`).
- Buttons (vertical stack, centered):
  1. `Singleplayer`
  2. `Multiplayer`
  3. `Minecraft Realms`
  4. (small row) language icon, accessibility icon, etc.
  5. `Options...` (left) / `Quit Game` (right) on same row
- Bottom-left: `Minecraft 26.4.1` (and modded/dev builds show extra lines; vanilla shows version)
- Bottom-right: `Copyright Mojang AB. Do not distribute!`
- Click sound: UI button click (`ui.button.click` style) on press.

## Multiplayer screen
- Title: `Play Multiplayer`
- Subtext: `Scanning for games on your local network`
- Server list area (empty here).
- Buttons: `Join Server`, `Direct Connection`, `Add Server`, `Edit`, `Delete`, `Refresh`, `Back`

## Singleplayer / world create (observed accidentally; not implementing now)
- Create New World screen tabs: `Game`, `World`, `More`
- Fields/buttons: `World Name` (`New World`), `Game Mode: Survival`, `Difficulty: ...`, `Allow Commands: OFF`, etc.
- Bottom: `Create New World`, `Cancel`

## Pause menu (in-game, observed accidentally)
- `Game Menu`
- Buttons: `Back to Game`, `Advancements`, `Statistics`, icon row, `Options...`, `World Options...` (or similar), `Save and Quit to Title`

## Settings (Options) - observed
### Video Settings
- Header: `Video Settings`
- Tip shown: `Look around - Use your mouse to turn` (context tip)
- Controls seen: `Entity Shadows: OFF`, `Entity Distance: 75%`, `Menu Background Blur: 2`, `Cloud Distance: 32 Chunks`, `See-Through Leaves: OFF`, `Weather Effect Radius: 5 Blocks`, `Texture Filtering: None`, `Anisotropic Filtering: 2x`, `Improved Fog: OFF`, `Improved Transparency: OFF`
- Sections: `Preferences` (`Autosave Indicator: ON`, `Show Vignette: ON`)
- `Done` button
- Another page/section seen: `Display` (`Fullscreen: ON`, `Exclusive Fullscreen Mode: Current`, `Max Framerate: Unlimited`, `VSync: OFF`, `Reduce FPS When: AFK`, `GUI Scale: Auto`, `Brightness: Bright`, `Prefer DXGI Present: OFF`), `Quality & Performance` (`Preset: Custom`)

## Asset names (from 26.4.1 jar)
- Panorama: `assets/minecraft/textures/gui/title/background/panorama_0..5.png`, `panorama_overlay.png`
- Logo: `assets/minecraft/textures/gui/title/minecraft.png` (also minceraft/realms/edition/mojangstudios variants exist)
- Splashes: `assets/minecraft/texts/splashes.txt`
- Widgets: `assets/minecraft/textures/gui/sprites/widget/button.png`, `button_highlighted.png`, `button_disabled.png` (+ mcmeta)
- Backgrounds: `assets/minecraft/textures/gui/menu_background.png`, `inworld_menu_background.png`, `options_background.png` legacy-like refs by version
- Font: `assets/minecraft/font/default.json`, `include/space.json`, etc.
- Sounds: `minecraft/sounds.json` contains UI/menu sounds (button click) and menu music (`music.menu`).

## Blood replica scope (v0.1 now)
- Maazstudio boot/loading screen (no Mojang).
- Main menu with same layout/buttons/click behavior/sound events.
- Settings screens (video/music/controls/accessibility/language done/ back).
- No world generation/loading world yet.
