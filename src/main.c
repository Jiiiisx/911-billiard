#include "app_types.h"
#include "assets.h"
#include "audio_mgr.h"
#include "screens.h"
#include "ui.h"
#include "raylib.h"
#include <math.h>
#include <stdio.h>

static float MinFloat(float a, float b) {
    return (a < b) ? a : b;
}

static Vector2 ClampVirtualPoint(Vector2 p) {
    if (p.x < 0.0f) p.x = 0.0f;
    if (p.x > (float)VIRTUAL_WIDTH) p.x = (float)VIRTUAL_WIDTH;
    if (p.y < 0.0f) p.y = 0.0f;
    if (p.y > (float)VIRTUAL_HEIGHT) p.y = (float)VIRTUAL_HEIGHT;
    return p;
}

static void DrawLetterboxBars(float winW, float winH, float offsetX, float offsetY,
                              float drawW, float drawH) {
    if (offsetX > 0.5f) {
        DrawRectangle(0, 0, (int)ceilf(offsetX), (int)ceilf(winH), BLACK);
        DrawRectangle((int)floorf(offsetX + drawW), 0, (int)ceilf(offsetX) + 2, (int)ceilf(winH), BLACK);
    }
    if (offsetY > 0.5f) {
        DrawRectangle(0, 0, (int)ceilf(winW), (int)ceilf(offsetY), BLACK);
        DrawRectangle(0, (int)floorf(offsetY + drawH), (int)ceilf(winW), (int)ceilf(offsetY) + 2, BLACK);
    }
}

int main(void) {
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT |
                   FLAG_MSAA_4X_HINT | FLAG_WINDOW_HIGHDPI);
    InitWindow(VIRTUAL_WIDTH, VIRTUAL_HEIGHT, "911 Billiard");
    SetWindowMinSize(640, 360);
    SetExitKey(KEY_NULL); /* Supaya ESC dipakai buat tombol Back antar menu */
    SetTargetFPS(60);

    GameAssets assets = { 0 };
    LoadGameAssets(&assets);
    UiSetFonts(assets.fontRegular, assets.fontBold);

    AppState app = { 0 };
    app.currentScreen  = SCREEN_MENU;
    app.previousScreen = SCREEN_MENU;
    app.selectedMode   = MODE_VS_PLAYER;
    app.selectedRule   = RULE_8BALL;
    snprintf(app.player1Name, sizeof(app.player1Name), "Player 1");
    snprintf(app.player2Name, sizeof(app.player2Name), "Player 2");
    app.settings.volume       = 80.0f;
    app.settings.sensitivity  = 8.0f;
    app.settings.showAimGuide = true;
    app.settings.fullscreen   = false;
    InitAudioManager(app.settings.volume);
    InitLeaderboardDefaults(&app.leaderboard);

    while (!WindowShouldClose() && !app.shouldExit) {
        UpdateAudioManager();
        if (IsKeyPressed(KEY_F11)) {
            ToggleFullscreen();
            app.settings.fullscreen = IsWindowFullscreen();
        }

        /* Hitung Camera2D agar seluruh koordinat tetap 1280x720 tapi render di resolusi native layar */
        float winW = (float)GetScreenWidth();
        float winH = (float)GetScreenHeight();
        float scale = MinFloat(winW / (float)VIRTUAL_WIDTH, winH / (float)VIRTUAL_HEIGHT);
        float drawW = (float)VIRTUAL_WIDTH * scale;
        float drawH = (float)VIRTUAL_HEIGHT * scale;
        float offsetX = (winW - drawW) * 0.5f;
        float offsetY = (winH - drawH) * 0.5f;

        Camera2D cam = { 0 };
        cam.offset   = (Vector2){ offsetX, offsetY };
        cam.target   = (Vector2){ 0.0f, 0.0f };
        cam.rotation = 0.0f;
        cam.zoom     = scale;

        app.virtualMouse = ClampVirtualPoint(GetScreenToWorld2D(GetMousePosition(), cam));

        BeginDrawing();
            ClearBackground(BLACK);

            if (app.currentScreen == SCREEN_ARENA) {
                DrawArena3DWorld(&app, &assets);
            }

            BeginMode2D(cam);
                switch (app.currentScreen) {
                    case SCREEN_MENU:
                        UpdateDrawMenuScreen(&app, &assets);
                        break;
                    case SCREEN_LOBBY:
                        UpdateDrawLobbyScreen(&app, &assets);
                        break;
                    case SCREEN_SETTINGS:
                        UpdateDrawSettingsScreen(&app, &assets);
                        break;
                    case SCREEN_LEADERBOARD:
                        UpdateDrawLeaderboardScreen(&app, &assets);
                        break;
                    case SCREEN_ARENA:
                        UpdateDrawArenaScreen(&app, &assets);
                        break;
                }
            EndMode2D();

            if (app.currentScreen != SCREEN_ARENA) {
                DrawLetterboxBars(winW, winH, offsetX, offsetY, drawW, drawH);
            }
        EndDrawing();
    }

    UnloadGameAssets(&assets);
    UnloadAudioManager();
    CloseWindow();
    return 0;
}
