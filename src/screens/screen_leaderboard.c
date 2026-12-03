#include "screens.h"
#include "ui.h"
#include <ctype.h>
#include <stdio.h>
#include <string.h>

/* Helper case-insensitive substring search (Materi P12 String + P15 Searching) */
static bool ContainsIgnoreCase(const char *haystack, const char *needle) {
    if (needle[0] == '\0') return true;

    size_t hLen = strlen(haystack);
    size_t nLen = strlen(needle);
    if (nLen > hLen) return false;

    for (size_t i = 0; i <= hLen - nLen; i++) {
        size_t j = 0;
        while (j < nLen &&
               tolower((unsigned char)haystack[i + j]) == tolower((unsigned char)needle[j])) {
            j++;
        }
        if (j == nLen) return true;
    }
    return false;
}

/* Manual Insertion Sort dengan Pointer (Materi P13 Pointer + P15 Sorting) */
static bool ShouldComeBefore(const MatchRecord *a, const MatchRecord *b, SortMode mode) {
    if (mode == SORT_BY_SCORE_DESC) {
        return a->score > b->score;
    } else if (mode == SORT_BY_SHOTS_ASC) {
        return a->shots < b->shots;
    }
    return strcmp(a->playerName, b->playerName) < 0;
}

static void SortRecordsManual(MatchRecord *arr, int count, SortMode mode) {
    for (int i = 1; i < count; i++) {
        MatchRecord key = arr[i];
        int j = i - 1;
        while (j >= 0 && ShouldComeBefore(&key, &arr[j], mode)) {
            arr[j + 1] = arr[j];
            j--;
        }
        arr[j + 1] = key;
    }
}

void InitLeaderboardDefaults(LeaderboardState *lb) {
    const MatchRecord seed[] = {
        { "Raka",   "VS Player", 950, 11, true  },
        { "Dimas",  "VS AI",     820, 14, true  },
        { "Nadia",  "VS Player", 890, 12, true  },
        { "Fajar",  "Practice",  740, 16, true  },
        { "Bima",   "VS AI",     610, 19, false },
        { "Salsa",  "VS Player", 980, 10, true  }
    };

    lb->count = (int)(sizeof(seed) / sizeof(seed[0]));
    for (int i = 0; i < lb->count; i++) {
        lb->records[i] = seed[i];
    }
    lb->sortMode = SORT_BY_SCORE_DESC;
    lb->searchQuery[0] = '\0';
    lb->searchFocused = false;
    SortRecordsManual(lb->records, lb->count, lb->sortMode);
}

void AddLeaderboardRecord(LeaderboardState *lb, const char *name, const char *modeLabel,
                          int score, int shots, bool won) {
    int idx = lb->count;
    if (idx >= MAX_RECORDS) {
        idx = MAX_RECORDS - 1;
    } else {
        lb->count++;
    }

    MatchRecord *r = &lb->records[idx];
    snprintf(r->playerName, sizeof(r->playerName), "%s", name);
    snprintf(r->modeLabel,  sizeof(r->modeLabel),  "%s", modeLabel);
    r->score = score;
    r->shots = shots;
    r->won   = won;

    SortRecordsManual(lb->records, lb->count, lb->sortMode);
}

void UpdateDrawLeaderboardScreen(AppState *app, const GameAssets *assets) {
    if (HasTexture(assets->bgLobby)) {
        UiDrawTextureCover(assets->bgLobby, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, (Color){ 110, 110, 110, 255 });
    } else {
        DrawRectangleGradientV(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT,
                               (Color){ 20, 44, 30, 255 }, (Color){ 10, 22, 16, 255 });
    }

    Rectangle panel = { 120, 56, 1040, 608 };
    DrawRectangleRounded(panel, 0.04f, 10, Fade(BLACK, 0.72f));
    DrawRectangleRoundedLinesEx(panel, 0.04f, 10, 2.0f, UI_COL_GOLD);

    UiDrawTextBold("LEADERBOARD & MATCH HISTORY", 160.0f, 80.0f, 36.0f, UI_COL_GOLD_BRIGHT);
    UiDrawText("Materi P14 (Struct) + P15 (Manual Insertion Sort & Linear Search)",
               160.0f, 124.0f, 19.0f, Fade(UI_COL_TEXT_LIGHT, 0.76f));

    /* Search Box & Tombol Sort */
    UiTextInput((Rectangle){ 160, 168, 420, 46 },
                app->leaderboard.searchQuery, MAX_SEARCH_LEN,
                "Cari nama pemain...", &app->leaderboard.searchFocused, app->virtualMouse);

    const char *sortLabels[3] = {
        "Sort: Highest Score",
        "Sort: Fewest Shots",
        "Sort: Name (A-Z)"
    };
    if (UiButton((Rectangle){ 604, 168, 260, 46 },
                 sortLabels[app->leaderboard.sortMode],
                 UI_COL_BTN_BROWN, UI_COL_TEXT_LIGHT, app->virtualMouse, 21)) {
        app->leaderboard.sortMode = (SortMode)((app->leaderboard.sortMode + 1) % 3);
        SortRecordsManual(app->leaderboard.records, app->leaderboard.count, app->leaderboard.sortMode);
    }

    if (UiButton((Rectangle){ 884, 168, 236, 46 }, "Clear Search",
                 (Color){ 64, 52, 46, 255 }, UI_COL_TEXT_LIGHT, app->virtualMouse, 21)) {
        app->leaderboard.searchQuery[0] = '\0';
    }

    /* Header Tabel */
    float tableY = 236.0f;
    DrawRectangleRounded((Rectangle){ 160.0f, tableY, 960.0f, 40.0f }, 0.2f, 6, (Color){ 32, 68, 46, 240 });
    UiDrawTextBold("#",      184.0f, tableY + 8.0f, 22.0f, UI_COL_GOLD_BRIGHT);
    UiDrawTextBold("Player", 240.0f, tableY + 8.0f, 22.0f, UI_COL_GOLD_BRIGHT);
    UiDrawTextBold("Mode",   480.0f, tableY + 8.0f, 22.0f, UI_COL_GOLD_BRIGHT);
    UiDrawTextBold("Score",  690.0f, tableY + 8.0f, 22.0f, UI_COL_GOLD_BRIGHT);
    UiDrawTextBold("Shots",  830.0f, tableY + 8.0f, 22.0f, UI_COL_GOLD_BRIGHT);
    UiDrawTextBold("Result", 960.0f, tableY + 8.0f, 22.0f, UI_COL_GOLD_BRIGHT);

    /* Baris Data hasil filter Linear Search */
    int visibleRow = 0;
    for (int i = 0; i < app->leaderboard.count; i++) {
        const MatchRecord *rec = &app->leaderboard.records[i];
        if (!ContainsIgnoreCase(rec->playerName, app->leaderboard.searchQuery)) {
            continue;
        }
        if (visibleRow >= 7) break;

        float rowY = tableY + 48.0f + visibleRow * 46.0f;
        Color rowBg = (visibleRow % 2 == 0) ? Fade(WHITE, 0.07f) : Fade(WHITE, 0.025f);
        DrawRectangleRounded((Rectangle){ 160.0f, rowY, 960.0f, 40.0f }, 0.15f, 6, rowBg);

        char numBuf[8], scoreBuf[16], shotsBuf[16];
        snprintf(numBuf, sizeof(numBuf), "%d", visibleRow + 1);
        snprintf(scoreBuf, sizeof(scoreBuf), "%d", rec->score);
        snprintf(shotsBuf, sizeof(shotsBuf), "%d", rec->shots);

        UiDrawText(numBuf,          184.0f, rowY + 8.0f, 22.0f, UI_COL_TEXT_LIGHT);
        UiDrawTextBold(rec->playerName, 240.0f, rowY + 8.0f, 22.0f, UI_COL_TEXT_LIGHT);
        UiDrawText(rec->modeLabel,  480.0f, rowY + 8.0f, 22.0f, Fade(UI_COL_TEXT_LIGHT, 0.88f));
        UiDrawTextBold(scoreBuf,    690.0f, rowY + 8.0f, 22.0f, UI_COL_GOLD_BRIGHT);
        UiDrawText(shotsBuf,        830.0f, rowY + 8.0f, 22.0f, UI_COL_TEXT_LIGHT);
        UiDrawTextBold(rec->won ? "WIN" : "LOSE", 960.0f, rowY + 8.0f, 22.0f,
                       rec->won ? (Color){ 98, 214, 128, 255 } : (Color){ 230, 96, 92, 255 });

        visibleRow++;
    }

    if (visibleRow == 0) {
        const char *emptyMsg = "Tidak ada pemain yang cocok dengan pencarian.";
        float ew = UiMeasureText(emptyMsg, 22.0f);
        UiDrawText(emptyMsg, (VIRTUAL_WIDTH - ew) * 0.5f, tableY + 120.0f, 22.0f, Fade(UI_COL_TEXT_LIGHT, 0.65f));
    }

    if (UiButton((Rectangle){ 520, 600, 240, 48 }, "Back", (Color){ 48, 44, 42, 255 },
                 UI_COL_TEXT_LIGHT, app->virtualMouse, 24) ||
        (!app->leaderboard.searchFocused && IsKeyPressed(KEY_ESCAPE))) {
        app->leaderboard.searchFocused = false;
        app->currentScreen = app->previousScreen;
    }
}
