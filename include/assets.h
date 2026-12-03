#ifndef ASSETS_H
#define ASSETS_H

#include "raylib.h"
#include <stdbool.h>

typedef struct {
    Texture2D bgMenu;
    Texture2D bgLobby;
    Texture2D bgSettings;
    Texture2D woodFloor;
    Texture2D table;
    Texture2D cue;
    Texture2D logo;
    Texture2D ballTextures[16];
    Font      fontRegular;
    Font      fontBold;

    /* 3D Assets exported from Blender */
    Model     tableModel;
    Model     cueModel;
    Model     ballModel;
    bool      has3DModels;

    /* Simple Blinn-Phong lighting shader */
    Shader    litShader;
    int       locViewPos;
    int       locLightPos;
    int       locShininess;
    int       locSpecStrength;
    bool      hasLitShader;
} GameAssets;

void LoadGameAssets(GameAssets *assets);
void UnloadGameAssets(GameAssets *assets);
bool HasTexture(Texture2D tex);

#endif /* ASSETS_H */
