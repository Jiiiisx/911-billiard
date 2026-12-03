#include "screens.h"
#include "ui.h"
#include <stddef.h>
#include <stdio.h>

typedef struct {
    bool        open;
    GameMode    pendingMode;
    RuleVariant pendingRule;
    bool        focusP1;
    bool        focusP2;
} MatchSetupModal;

static MatchSetupModal g_setupModal = { 0 };

static void OpenMatchSetupModal(const AppState *app, GameMode mode) {
    g_setupModal.open        = true;
    g_setupModal.pendingMode = mode;
    g_setupModal.pendingRule = app->selectedRule;
    g_setupModal.focusP1     = true;
    g_setupModal.focusP2     = false;
}

static void LaunchMatchFromModal(AppState *app) {
    if (app->player1Name[0] == '\0') {
        snprintf(app->player1Name, sizeof(app->player1Name), "Player 1");
    }
    if (app->player2Name[0] == '\0') {
        snprintf(app->player2Name, sizeof(app->player2Name), "Player 2");
    }
    app->selectedMode   = g_setupModal.pendingMode;
    app->selectedRule   = g_setupModal.pendingRule;
    StartNewArenaMatch(app->selectedMode, app->selectedRule, app->player1Name, app->player2Name);
    g_setupModal.open   = false;
    app->previousScreen = SCREEN_LOBBY;
    app->currentScreen  = SCREEN_ARENA;
}

static void DrawProceduralLobbyBg(void) {
    DrawRectangleGradientV(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT,
                           (Color){ 42, 74, 42, 255 }, (Color){ 20, 48, 30, 255 });

    DrawRectangle(0, 0, VIRTUAL_WIDTH, 46, (Color){ 32, 18, 10, 255 });
    DrawRectangle(0, 46, VIRTUAL_WIDTH, 12, (Color){ 16, 28, 18, 255 });

    DrawCircle(54, 215, 36.0f, (Color){ 216, 122, 42, 255 });
    DrawCircle(42, 203, 10.0f, Fade(WHITE, 0.5f));
    DrawCircle(1206, 280, 38.0f, (Color){ 24, 52, 34, 255 });
    DrawCircle(1194, 266, 9.0f, Fade(WHITE, 0.45f));
    DrawCircle(544, 56, 24.0f, (Color){ 34, 24, 20, 255 });
    DrawCircle(606, 54, 24.0f, UI_COL_BTN_CREAM);
}

static void UpdateDrawSetupModal(AppState *app) {
    DrawRectangle(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, Fade(BLACK, 0.66f));

    bool isPvP = (g_setupModal.pendingMode == MODE_VS_PLAYER);
    float cardW = 580.0f;
    float cardH = isPvP ? 472.0f : 390.0f;
    Rectangle card = { (VIRTUAL_WIDTH - cardW) * 0.5f, (VIRTUAL_HEIGHT - cardH) * 0.5f, cardW, cardH };

    DrawRectangleRounded((Rectangle){ card.x, card.y + 8.0f, card.width, card.height },
                         0.06f, 12, Fade(BLACK, 0.52f));
    DrawRectangleRounded(card, 0.06f, 12, (Color){ 22, 40, 28, 252 });
    DrawRectangleRoundedLinesEx(card, 0.06f, 12, 2.8f, UI_COL_GOLD_BRIGHT);

    const char *title = (g_setupModal.pendingMode == MODE_VS_AI) ? "PLAYER VS AI"
                      : (g_setupModal.pendingMode == MODE_PRACTICE) ? "PRACTICE MODE"
                                                                    : "PLAYER VS PLAYER";
    float tw = UiMeasureTextBold(title, 30.0f);
    UiDrawTextBold(title, card.x + (card.width - tw) * 0.5f, card.y + 24.0f, 30.0f, UI_COL_GOLD_BRIGHT);

    /* Pilihan Mode Permainan: 8-Ball Classic vs 9-Ball Pool */
    float ruleY = card.y + 74.0f;
    UiDrawTextBold("Pilih Aturan Permainan", card.x + 42.0f, ruleY, 19.0f, UI_COL_TEXT_LIGHT);

    float tabW = (card.width - 84.0f - 16.0f) * 0.5f;
    Rectangle btn8Ball = { card.x + 42.0f,              ruleY + 28.0f, tabW, 48.0f };
    Rectangle btn9Ball = { card.x + 42.0f + tabW + 16.0f, ruleY + 28.0f, tabW, 48.0f };

    bool is8 = (g_setupModal.pendingRule == RULE_8BALL);
    if (UiButton(btn8Ball, "8-Ball Classic",
                 is8 ? UI_COL_GOLD : (Color){ 48, 62, 52, 255 },
                 is8 ? UI_COL_TEXT_DARK : UI_COL_TEXT_LIGHT, app->virtualMouse, 21)) {
        g_setupModal.pendingRule = RULE_8BALL;
    }
    if (UiButton(btn9Ball, "9-Ball Pool",
                 !is8 ? UI_COL_GOLD : (Color){ 48, 62, 52, 255 },
                 !is8 ? UI_COL_TEXT_DARK : UI_COL_TEXT_LIGHT, app->virtualMouse, 21)) {
        g_setupModal.pendingRule = RULE_9BALL;
    }

    const char *ruleDesc = is8
        ? "15 bola (Solid 1-7 vs Stripe 9-15), masukkan Bola 8 terakhir."
        : "9 bola (1-9): Wajib sentuh nomor terkecil duluan, masukkan Bola 9 untuk menang!";
    float dw = UiMeasureText(ruleDesc, 15.0f);
    UiDrawText(ruleDesc, card.x + (card.width - dw) * 0.5f, ruleY + 84.0f, 15.0f, Fade(UI_COL_BTN_CREAM, 0.82f));

    /* Input Nama Player 1 */
    float y1 = ruleY + 114.0f;
    UiDrawTextBold("Nama Player 1", card.x + 42.0f, y1, 19.0f, UI_COL_TEXT_LIGHT);
    UiTextInput((Rectangle){ card.x + 42.0f, y1 + 28.0f, card.width - 84.0f, 46.0f },
                app->player1Name, MAX_NAME_LEN, "Masukkan nama Player 1...",
                &g_setupModal.focusP1, app->virtualMouse);

    /* Input Nama Player 2 (khusus Player VS Player) */
    if (isPvP) {
        if (g_setupModal.focusP1 && IsKeyPressed(KEY_TAB)) {
            g_setupModal.focusP1 = false;
            g_setupModal.focusP2 = true;
        } else if (g_setupModal.focusP2 && IsKeyPressed(KEY_TAB)) {
            g_setupModal.focusP2 = false;
            g_setupModal.focusP1 = true;
        }

        float y2 = y1 + 88.0f;
        UiDrawTextBold("Nama Player 2", card.x + 42.0f, y2, 19.0f, UI_COL_TEXT_LIGHT);
        UiTextInput((Rectangle){ card.x + 42.0f, y2 + 28.0f, card.width - 84.0f, 46.0f },
                    app->player2Name, MAX_NAME_LEN, "Masukkan nama Player 2...",
                    &g_setupModal.focusP2, app->virtualMouse);
    }

    float btnY = card.y + card.height - 74.0f;
    if (UiButton((Rectangle){ card.x + 42.0f, btnY, 200.0f, 50.0f }, "Cancel",
                 (Color){ 56, 48, 44, 255 }, UI_COL_TEXT_LIGHT, app->virtualMouse, 22) ||
        IsKeyPressed(KEY_ESCAPE)) {
        g_setupModal.open = false;
    }

    if (UiButton((Rectangle){ card.x + card.width - 268.0f, btnY, 226.0f, 50.0f }, "Start Match",
                 UI_COL_GOLD, UI_COL_TEXT_DARK, app->virtualMouse, 23) ||
        IsKeyPressed(KEY_ENTER)) {
        LaunchMatchFromModal(app);
    }
}

void UpdateDrawLobbyScreen(AppState *app, const GameAssets *assets) {
    Vector2 bgMouse = g_setupModal.open ? (Vector2){ -1000.0f, -1000.0f } : app->virtualMouse;

    if (HasTexture(assets->bgLobby)) {
        UiDrawTextureCover(assets->bgLobby, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, WHITE);

        Rectangle cardAI       = { 112.0f, 317.0f, 326.0f, 239.0f };
        Rectangle cardPvP      = { 462.0f, 317.0f, 326.0f, 239.0f };
        Rectangle cardPractice = { 813.0f, 317.0f, 326.0f, 239.0f };

        Rectangle btnBack      = {  33.0f, 613.0f,  76.0f,  76.0f };
        Rectangle btnSettings  = { 129.0f, 613.0f,  76.0f,  76.0f };
        Rectangle btnTrophy    = { 225.0f, 613.0f,  76.0f,  76.0f };

        if (UiHotspotButton(cardAI, 0.08f, bgMouse)) {
            OpenMatchSetupModal(app, MODE_VS_AI);
        }
        if (UiHotspotButton(cardPvP, 0.08f, bgMouse)) {
            OpenMatchSetupModal(app, MODE_VS_PLAYER);
        }
        if (UiHotspotButton(cardPractice, 0.08f, bgMouse)) {
            OpenMatchSetupModal(app, MODE_PRACTICE);
        }

        if (UiHotspotButton(btnBack, 0.25f, bgMouse) || (!g_setupModal.open && IsKeyPressed(KEY_ESCAPE))) {
            app->currentScreen = SCREEN_MENU;
        }
        if (UiHotspotButton(btnSettings, 0.25f, bgMouse)) {
            app->previousScreen = SCREEN_LOBBY;
            app->currentScreen  = SCREEN_SETTINGS;
        }
        if (UiIconButton(btnTrophy, ICON_TROPHY, bgMouse)) {
            app->previousScreen = SCREEN_LOBBY;
            app->currentScreen  = SCREEN_LEADERBOARD;
        }
    } else {
        DrawProceduralLobbyBg();
        UiDrawBanner((Rectangle){ 365, 118, 550, 104 }, "911 BILLIARD");

        const float cardW = 340.0f;
        const float cardH = 256.0f;
        const float gap   = 28.0f;
        const float startX = (VIRTUAL_WIDTH - (cardW * 3.0f + gap * 2.0f)) * 0.5f;
        const float cardY  = 306.0f;

        if (UiModeCard((Rectangle){ startX, cardY, cardW, cardH }, "Player", "VS AI",
                       "8-Ball / 9-Ball", NULL, (Color){ 88, 52, 24, 245 }, bgMouse)) {
            OpenMatchSetupModal(app, MODE_VS_AI);
        }
        if (UiModeCard((Rectangle){ startX + cardW + gap, cardY, cardW, cardH }, "Player", "VS Player",
                       "8-Ball / 9-Ball", NULL, (Color){ 16, 72, 128, 245 }, bgMouse)) {
            OpenMatchSetupModal(app, MODE_VS_PLAYER);
        }
        if (UiModeCard((Rectangle){ startX + (cardW + gap) * 2.0f, cardY, cardW, cardH }, "Practice", "",
                       "8-Ball / 9-Ball", "Aim training", (Color){ 106, 54, 62, 245 }, bgMouse)) {
            OpenMatchSetupModal(app, MODE_PRACTICE);
        }

        if (UiIconButton((Rectangle){ 34, 622, 64, 64 }, ICON_BACK, bgMouse) ||
            (!g_setupModal.open && IsKeyPressed(KEY_ESCAPE))) {
            app->currentScreen = SCREEN_MENU;
        }
        if (UiIconButton((Rectangle){ 114, 622, 64, 64 }, ICON_GEAR, bgMouse)) {
            app->previousScreen = SCREEN_LOBBY;
            app->currentScreen  = SCREEN_SETTINGS;
        }
        if (UiIconButton((Rectangle){ 194, 622, 64, 64 }, ICON_TROPHY, bgMouse)) {
            app->previousScreen = SCREEN_LOBBY;
            app->currentScreen  = SCREEN_LEADERBOARD;
        }
        UiDrawFooter("v1.0.0", "Kelompok 4 | Billiard Game");
    }

    if (g_setupModal.open) {
        UpdateDrawSetupModal(app);
    }
}
