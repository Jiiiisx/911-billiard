#ifndef SCREENS_H
#define SCREENS_H

#include "app_types.h"
#include "assets.h"

void InitLeaderboardDefaults(LeaderboardState *lb);
void AddLeaderboardRecord(LeaderboardState *lb, const char *name, const char *modeLabel,
                          int score, int shots, bool won);

void UpdateDrawMenuScreen(AppState *app, const GameAssets *assets);
void UpdateDrawLobbyScreen(AppState *app, const GameAssets *assets);
void UpdateDrawSettingsScreen(AppState *app, const GameAssets *assets);
void UpdateDrawLeaderboardScreen(AppState *app, const GameAssets *assets);
void StartNewArenaMatch(GameMode mode, RuleVariant rule, const char *p1Name, const char *p2Name);
void DrawArena3DWorld(AppState *app, const GameAssets *assets);
void UpdateDrawArenaScreen(AppState *app, const GameAssets *assets);

#endif /* SCREENS_H */
