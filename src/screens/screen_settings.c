#include "audio_mgr.h"
#include "screens.h"
#include "ui.h"

static void DrawProceduralSettingsBg(void) {
    /* Panel kayu vertikal mirip mockup Setting di Figma */
    DrawRectangle(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, (Color){ 64, 34, 18, 255 });
    for (int x = 0; x < VIRTUAL_WIDTH; x += 64) {
        DrawLine(x, 0, x, VIRTUAL_HEIGHT, Fade(BLACK, 0.28f));
        DrawLine(x + 2, 0, x + 2, VIRTUAL_HEIGHT, Fade(UI_COL_GOLD, 0.06f));
    }

    /* Kerucut spotlight lampu gantung di tengah atas */
    Vector2 lampTop = { VIRTUAL_WIDTH * 0.5f, 0.0f };
    Vector2 leftB   = { 240.0f, VIRTUAL_HEIGHT * 0.82f };
    Vector2 rightB  = { VIRTUAL_WIDTH - 240.0f, VIRTUAL_HEIGHT * 0.82f };
    DrawTriangle(lampTop, leftB, rightB, Fade(UI_COL_GOLD_BRIGHT, 0.14f));

    /* Tudung lampu kecil */
    DrawRectangleRounded((Rectangle){ VIRTUAL_WIDTH * 0.5f - 90, -16, 180, 42 }, 0.45f, 8, (Color){ 36, 22, 14, 255 });
    DrawEllipse(VIRTUAL_WIDTH / 2, 28, 70.0f, 10.0f, UI_COL_GOLD_BRIGHT);
}

void UpdateDrawSettingsScreen(AppState *app, const GameAssets *assets) {
    if (HasTexture(assets->bgSettings)) {
        /* Mode full-art Figma: gambar Setting.png + pill slider interaktif & hotspot tombol */
        UiDrawTextureCover(assets->bgSettings, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, WHITE);

        Rectangle volBar   = { 177.0f, 150.0f, 927.0f, 36.0f };
        Rectangle sensBar  = { 177.0f, 261.0f, 927.0f, 36.0f };
        Rectangle btnReset = { 176.0f, 323.0f, 236.0f, 51.0f };
        Rectangle btnBack  = { 486.0f, 585.0f, 272.0f, 63.0f };

        if (UiPillSlider(volBar, &app->settings.volume, 0.0f, 100.0f, true, app->virtualMouse)) {
            AudioSetVolume(app->settings.volume);
        }
        UiPillSlider(sensBar, &app->settings.sensitivity, 1.0f, 10.0f, false, app->virtualMouse);

        if (UiHotspotButton(btnReset, 0.30f, app->virtualMouse)) {
            app->settings.volume       = 80.0f;
            app->settings.sensitivity  = 8.0f;
            app->settings.showAimGuide = true;
            AudioSetVolume(app->settings.volume);
        }

        if (UiHotspotButton(btnBack, 0.28f, app->virtualMouse) || IsKeyPressed(KEY_ESCAPE)) {
            app->currentScreen = app->previousScreen;
        }
        return;
    }

    /* Fallback procedural jika assets/bg_settings.png belum ada */
    DrawProceduralSettingsBg();

    Rectangle panel = { 250, 95, 780, 520 };
    DrawRectangleRounded(panel, 0.06f, 12, Fade(BLACK, 0.46f));
    DrawRectangleRoundedLinesEx(panel, 0.06f, 12, 2.0f, Fade(UI_COL_GOLD, 0.7f));

    const char *heading = "SETTINGS";
    float hw = UiMeasureTextBold(heading, 40.0f);
    UiDrawTextBold(heading, (VIRTUAL_WIDTH - hw) * 0.5f, 120.0f, 40.0f, UI_COL_GOLD_BRIGHT);

    UiSlider((Rectangle){ 330, 224, 620, 24 }, "Volume",
             &app->settings.volume, 0.0f, 100.0f, true, app->virtualMouse);

    UiSlider((Rectangle){ 330, 314, 620, 24 }, "Sensitivity",
             &app->settings.sensitivity, 1.0f, 10.0f, false, app->virtualMouse);

    const char *aimText = app->settings.showAimGuide ? "Aim Guide (Rekursi): ON" : "Aim Guide (Rekursi): OFF";
    Color aimCol = app->settings.showAimGuide ? UI_COL_FELT_MID : (Color){ 90, 42, 42, 255 };
    if (UiButton((Rectangle){ 330, 386, 300, 48 }, aimText, aimCol, UI_COL_TEXT_LIGHT, app->virtualMouse, 20)) {
        app->settings.showAimGuide = !app->settings.showAimGuide;
    }

    const char *fsText = app->settings.fullscreen ? "Display: Fullscreen (F11)" : "Display: Windowed (F11)";
    if (UiButton((Rectangle){ 650, 386, 300, 48 }, fsText, UI_COL_WOOD_MID, UI_COL_TEXT_LIGHT, app->virtualMouse, 20)) {
        ToggleFullscreen();
        app->settings.fullscreen = IsWindowFullscreen();
    }

    if (UiButton((Rectangle){ 330, 456, 210, 44 }, "Reset Default", (Color){ 92, 54, 34, 255 },
                 UI_COL_TEXT_LIGHT, app->virtualMouse, 19)) {
        app->settings.volume       = 80.0f;
        app->settings.sensitivity  = 8.0f;
        app->settings.showAimGuide = true;
    }

    if (UiButton((Rectangle){ 520, 534, 240, 54 }, "Back", (Color){ 48, 44, 42, 255 },
                 UI_COL_TEXT_LIGHT, app->virtualMouse, 24) ||
        IsKeyPressed(KEY_ESCAPE)) {
        app->currentScreen = app->previousScreen;
    }
}
