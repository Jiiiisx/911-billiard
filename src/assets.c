#include "assets.h"
#include <stddef.h>
#include <stdio.h>

static Texture2D LoadTextureSmart(const char *pngPath, const char *jpgPath) {
    Texture2D tex = { 0 };
    const char *chosen = NULL;

    if (FileExists(pngPath)) {
        chosen = pngPath;
    } else if (jpgPath != NULL && FileExists(jpgPath)) {
        chosen = jpgPath;
    }

    if (chosen != NULL) {
        tex = LoadTexture(chosen);
        if (tex.id > 0) {
            if (tex.mipmaps == 1) GenTextureMipmaps(&tex);
            SetTextureFilter(tex, TEXTURE_FILTER_TRILINEAR);
        }
    }
    return tex;
}

static Font LoadFontSmart(const char *path, int baseSize) {
    if (FileExists(path)) {
        Font font = LoadFontEx(path, baseSize, NULL, 0);
        if (font.texture.id > 0) {
            GenTextureMipmaps(&font.texture);
            SetTextureFilter(font.texture, TEXTURE_FILTER_TRILINEAR);
            return font;
        }
    }
    return GetFontDefault();
}

static void UnloadFontSmart(Font font) {
    if (font.texture.id > 0 && font.texture.id != GetFontDefault().texture.id) {
        UnloadFont(font);
    }
}

static void ApplyShaderToModel(Model *model, Shader shader) {
    for (int i = 0; i < model->materialCount; i++) {
        model->materials[i].shader = shader;
        if (model->materials[i].maps[MATERIAL_MAP_DIFFUSE].texture.id > 0) {
            if (model->materials[i].maps[MATERIAL_MAP_DIFFUSE].texture.mipmaps == 1) {
                GenTextureMipmaps(&model->materials[i].maps[MATERIAL_MAP_DIFFUSE].texture);
            }
            SetTextureFilter(model->materials[i].maps[MATERIAL_MAP_DIFFUSE].texture, TEXTURE_FILTER_TRILINEAR);
        }
    }
}

void LoadGameAssets(GameAssets *assets) {
    assets->bgMenu      = LoadTextureSmart("assets/bg_menu.png",     "assets/bg_menu.jpg");
    assets->bgLobby     = LoadTextureSmart("assets/bg_lobby.png",    "assets/bg_lobby.jpg");
    assets->bgSettings  = LoadTextureSmart("assets/bg_settings.png", "assets/bg_settings.jpg");
    assets->woodFloor   = LoadTextureSmart("assets/textures/wood_floor.png", NULL);
    assets->table       = LoadTextureSmart("assets/table.png",       NULL);
    assets->cue         = LoadTextureSmart("assets/cue.png",         NULL);
    assets->logo        = LoadTextureSmart("assets/logo.png",        NULL);
    assets->fontRegular = LoadFontSmart("assets/fonts/Poppins-Regular.ttf", 96);
    assets->fontBold    = LoadFontSmart("assets/fonts/Poppins-Bold.ttf",    96);

    for (int i = 0; i < 16; i++) {
        char path[64];
        snprintf(path, sizeof(path), "assets/textures/ball_%d.png", i);
        assets->ballTextures[i] = LoadTextureSmart(path, NULL);
    }

    /* Load 3D Blinn-Phong shader */
    assets->hasLitShader = false;
    if (FileExists("assets/shaders/billiard3d.vs") && FileExists("assets/shaders/billiard3d.fs")) {
        assets->litShader = LoadShader("assets/shaders/billiard3d.vs", "assets/shaders/billiard3d.fs");
        if (assets->litShader.id > 0) {
            assets->locViewPos      = GetShaderLocation(assets->litShader, "viewPos");
            assets->locLightPos     = GetShaderLocation(assets->litShader, "lightPos");
            assets->locShininess    = GetShaderLocation(assets->litShader, "shininess");
            assets->locSpecStrength = GetShaderLocation(assets->litShader, "specStrength");
            assets->hasLitShader    = true;
        }
    }

    /* Load 3D GLB models exported from Blender */
    assets->has3DModels = false;
    if (FileExists("assets/models/table.glb") &&
        FileExists("assets/models/cue.glb") &&
        FileExists("assets/models/ball.glb")) {
        assets->tableModel = LoadModel("assets/models/table.glb");
        assets->cueModel   = LoadModel("assets/models/cue.glb");
        assets->ballModel  = LoadModel("assets/models/ball.glb");

        if (assets->tableModel.meshCount > 0 &&
            assets->cueModel.meshCount > 0 &&
            assets->ballModel.meshCount > 0) {
            if (assets->hasLitShader) {
                ApplyShaderToModel(&assets->tableModel, assets->litShader);
                ApplyShaderToModel(&assets->cueModel,   assets->litShader);
                ApplyShaderToModel(&assets->ballModel,  assets->litShader);
            }
            assets->has3DModels = true;
        }
    }
}

void UnloadGameAssets(GameAssets *assets) {
    if (assets->bgMenu.id > 0)     UnloadTexture(assets->bgMenu);
    if (assets->bgLobby.id > 0)    UnloadTexture(assets->bgLobby);
    if (assets->bgSettings.id > 0) UnloadTexture(assets->bgSettings);
    if (assets->woodFloor.id > 0)  UnloadTexture(assets->woodFloor);
    if (assets->table.id > 0)      UnloadTexture(assets->table);
    if (assets->cue.id > 0)        UnloadTexture(assets->cue);
    if (assets->logo.id > 0)       UnloadTexture(assets->logo);

    for (int i = 0; i < 16; i++) {
        if (assets->ballTextures[i].id > 0) {
            UnloadTexture(assets->ballTextures[i]);
        }
    }

    if (assets->has3DModels) {
        /* Detach shared ball texture before unloading model so it is not double-freed */
        if (assets->ballModel.meshCount > 0 && assets->ballModel.meshMaterial != NULL) {
            int matIdx = assets->ballModel.meshMaterial[0];
            if (matIdx >= 0 && matIdx < assets->ballModel.materialCount) {
                assets->ballModel.materials[matIdx].maps[MATERIAL_MAP_DIFFUSE].texture = (Texture2D){ 0 };
            }
        }
        UnloadModel(assets->tableModel);
        UnloadModel(assets->cueModel);
        UnloadModel(assets->ballModel);
    }

    if (assets->hasLitShader) {
        UnloadShader(assets->litShader);
    }

    UnloadFontSmart(assets->fontRegular);
    UnloadFontSmart(assets->fontBold);
}

bool HasTexture(Texture2D tex) {
    return tex.id > 0;
}
