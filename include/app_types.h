#ifndef APP_TYPES_H
#define APP_TYPES_H

#include "raylib.h"
#include <stdbool.h>

#define VIRTUAL_WIDTH  1280
#define VIRTUAL_HEIGHT 720

#define MAX_RECORDS    64
#define MAX_NAME_LEN   32
#define MAX_SEARCH_LEN 32

typedef enum {
    SCREEN_MENU = 0,
    SCREEN_LOBBY,
    SCREEN_SETTINGS,
    SCREEN_LEADERBOARD,
    SCREEN_ARENA
} ScreenState;

typedef enum {
    MODE_VS_AI = 0,
    MODE_VS_PLAYER,
    MODE_PRACTICE
} GameMode;

typedef enum {
    RULE_8BALL = 0,
    RULE_9BALL
} RuleVariant;

typedef enum {
    SORT_BY_SCORE_DESC = 0,
    SORT_BY_SHOTS_ASC,
    SORT_BY_NAME_ASC
} SortMode;

typedef struct {
    float volume;          /* 0.0f .. 100.0f */
    float sensitivity;     /* 1.0f .. 10.0f  */
    bool  showAimGuide;    /* Toggle prediksi garis pantulan (Rekursi) */
    bool  fullscreen;
} SettingsState;

typedef struct {
    char playerName[MAX_NAME_LEN];
    char modeLabel[16];
    int  score;
    int  shots;
    bool won;
} MatchRecord;

typedef struct {
    MatchRecord records[MAX_RECORDS];
    int         count;
    SortMode    sortMode;
    char        searchQuery[MAX_SEARCH_LEN];
    bool        searchFocused;
} LeaderboardState;

typedef struct {
    ScreenState      currentScreen;
    ScreenState      previousScreen;
    GameMode         selectedMode;
    RuleVariant      selectedRule;
    char             player1Name[MAX_NAME_LEN];
    char             player2Name[MAX_NAME_LEN];
    SettingsState    settings;
    LeaderboardState leaderboard;
    Vector2          virtualMouse;
    bool             shouldExit;
} AppState;

#endif /* APP_TYPES_H */
