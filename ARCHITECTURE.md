# 911 Billiard — Architecture Map

Pure C99 + `raylib` billiard game built with a virtual `1280x720` coordinate space projected directly to native screen resolution via `Camera2D` (`MSAA 4X` + `High-DPI` + trilinear mipmaps).

## 1. Module Map
- `src/main.c` — Thin entry point: window init (`MSAA 4X`, `High-DPI`), `Camera2D` letterbox projection, mouse coordinate mapping, fullscreen (`F11`), screen dispatcher.
- `include/app_types.h` — Shared structs & enums (`ScreenState`, `GameMode`, `SettingsState`, `MatchRecord`, `AppState`).
- `include/assets.h`, `src/assets.c` — Texture/asset lifecycle (`LoadAssets`, `UnloadAssets`) with graceful fallback if PNG files are not yet placed in `assets/`.
- `include/audio_mgr.h`, `src/audio_mgr.c` — Polyphonic SFX manager (`cue_hit`, `ball_hit`, `cushion`, `pocket`, `ui_click`, `foul`, `win`) + automatic `assets/audio/bgm.(mp3|ogg|wav)` stream loader.
- `include/ui.h`, `src/ui.c` — Reusable immediate-mode UI widgets (`UiButton`, `UiIconButton`, `UiModeCard`, `UiSlider`, `UiTextInput`, `UiDrawBanner`).
- `include/screens.h` — Screen update/draw contracts.
- `src/screens/screen_menu.c` — Main Menu screen (Play, Exit, Settings, Leaderboard).
- `src/screens/screen_lobby.c` — Lobby screen (Player VS AI, Player VS Player, Practice).
- `src/screens/screen_settings.c` — Settings screen (Volume, Sensitivity, Aim Guide toggle, Fullscreen).
- `src/screens/screen_leaderboard.c` — Leaderboard & History screen (manual Insertion Sort + Linear Search).
- `include/billiard_game.h` — Core match state (`Ball`, `Pocket`, `AimPrediction`, `BilliardMatch`) shared by physics, rules, and 3D Arena view.
- `src/physics.c` — 2D `(X, Z)` sub-stepped collision physics (P5/P7/P13), 3D quaternion rolling, 6-pocket drop animation, 2D rack layout (P11), and recursive aim bounce prediction (`TraceAimRecursive`, P9).
- `src/rules.c` — 8-Ball Classic & WPA 9-Ball rules (Solid/Stripe, lowest-first 9-Ball, Golden Break/combo win, 9-ball respot, 3-foul loss, foul/ball-in-hand, timeout), `turnLog` 2D stats (P11), ghost-ball AI, and Leaderboard recording.
- `src/screens/screen_arena.c` — Thin 3D renderer (`DrawArena3DWorld`) + 2D Figma HUD (`UpdateDrawArenaScreen`) + Game Over modal.

## 2. Shared Services & Helpers
- **Virtual Viewport (`main.c`):** Always draw UI inside `VIRTUAL_WIDTH x VIRTUAL_HEIGHT` (`1280x720`) and read pointer input via `app->virtualMouse` (never raw `GetMousePosition()`).
- **UI Widgets (`ui.c`):** Reuse `UiButton`, `UiHotspotButton`, `UiIconButton`, `UiSlider`, `UiPillSlider`, `UiTextInput`, and `UiDrawText` / `UiDrawTextBold` (Poppins TTF from `assets/fonts/`).
- **Asset Loading (`assets.c`):** Drop exported 16:9 PNGs (ideally 2x `1920x1080`) into `assets/` using the filenames documented in `assets.c`; missing textures fall back to procedural rendering automatically.

## 3. State Boundaries
- `AppState` owns navigation (`currentScreen`, `prevScreen`, `selectedMode`), `SettingsState`, `LeaderboardState`, and `virtualMouse`.
- Future `PhysicsState` / `RulesState` should live in dedicated `src/physics.c` and `src/rules.c` modules rather than bloating `screen_arena.c`.
