#include "screens.h"
#include "ui.h"

static void DrawProceduralMenuBg(void) {
    /* Latar dinding kayu pub gelap */
    DrawRectangleGradientV(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT,
                           (Color){ 48, 32, 22, 255 }, (Color){ 20, 14, 10, 255 });

    /* Efek cahaya lampu gantung dari atas tengah */
    DrawCircleGradient((Vector2){ VIRTUAL_WIDTH * 0.5f, 130.0f }, 420.0f,
                       Fade(UI_COL_GOLD_BRIGHT, 0.24f), Fade(UI_COL_GOLD_BRIGHT, 0.0f));

    /* Permukaan meja billiard di separuh bawah layar */
    DrawRectangle(0, 445, VIRTUAL_WIDTH, 24, UI_COL_WOOD_DARK);
    DrawRectangle(0, 469, VIRTUAL_WIDTH, VIRTUAL_HEIGHT - 469, UI_COL_FELT_MID);
    DrawRectangleGradientV(0, 469, VIRTUAL_WIDTH, VIRTUAL_HEIGHT - 469,
                           Fade(BLACK, 0.25f), Fade(BLACK, 0.55f));

    /* Bola dekorasi sederhana */
    DrawCircle(250, 565, 34.0f, (Color){ 32, 92, 148, 255 });
    DrawCircle(238, 553, 9.0f, Fade(WHITE, 0.5f));
    DrawCircle(365, 505, 22.0f, (Color){ 176, 40, 38, 255 });
    DrawCircle(965, 560, 34.0f, (Color){ 42, 128, 152, 255 });
    DrawCircle(1090, 575, 24.0f, (Color){ 194, 86, 36, 255 });
}

void UpdateDrawMenuScreen(AppState *app, const GameAssets *assets) {
    if (HasTexture(assets->bgMenu)) {
        /* Mode full-art Figma: gambar PNG penuh + hotspot presisi di atas tombol gambar */
        UiDrawTextureCover(assets->bgMenu, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, WHITE);

        Rectangle btnPlay     = { 475.0f, 507.0f, 325.0f, 75.0f };
        Rectangle btnExit     = { 475.0f, 597.0f, 325.0f, 75.0f };
        Rectangle btnSettings = {  46.0f, 620.0f,  76.0f, 76.0f };
        Rectangle btnTrophy   = { 140.0f, 620.0f,  76.0f, 76.0f };

        if (UiHotspotButton(btnPlay, 0.22f, app->virtualMouse)) {
            app->previousScreen = SCREEN_MENU;
            app->currentScreen  = SCREEN_LOBBY;
        }

        if (UiHotspotButton(btnExit, 0.22f, app->virtualMouse)) {
            app->shouldExit = true;
        }

        if (UiHotspotButton(btnSettings, 0.25f, app->virtualMouse)) {
            app->previousScreen = SCREEN_MENU;
            app->currentScreen  = SCREEN_SETTINGS;
        }

        /* Tombol Leaderboard (P15) serasi di sebelah ikon Settings */
        if (UiIconButton(btnTrophy, ICON_TROPHY, app->virtualMouse)) {
            app->previousScreen = SCREEN_MENU;
            app->currentScreen  = SCREEN_LEADERBOARD;
        }
        return;
    }

    /* Fallback procedural jika assets/bg_menu.png belum ada */
    DrawProceduralMenuBg();
    UiDrawBanner((Rectangle){ 365, 84, 550, 108 }, "911 BILLIARD");

    if (UiButton((Rectangle){ 480, 476, 320, 68 }, "Play", UI_COL_BTN_BROWN, UI_COL_TEXT_LIGHT, app->virtualMouse, 30)) {
        app->previousScreen = SCREEN_MENU;
        app->currentScreen  = SCREEN_LOBBY;
    }

    if (UiButton((Rectangle){ 480, 562, 320, 68 }, "Exit", UI_COL_BTN_CREAM, UI_COL_TEXT_DARK, app->virtualMouse, 30)) {
        app->shouldExit = true;
    }

    if (UiIconButton((Rectangle){ 34, 622, 64, 64 }, ICON_GEAR, app->virtualMouse)) {
        app->previousScreen = SCREEN_MENU;
        app->currentScreen  = SCREEN_SETTINGS;
    }

    if (UiIconButton((Rectangle){ 114, 622, 64, 64 }, ICON_TROPHY, app->virtualMouse)) {
        app->previousScreen = SCREEN_MENU;
        app->currentScreen  = SCREEN_LEADERBOARD;
    }

    UiDrawFooter("v1.0.0", "Kelompok 4 | Billiard Game");
}
