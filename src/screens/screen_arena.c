#include "billiard_game.h"
#include "screens.h"
#include "ui.h"
#include "raymath.h"
#include "rlgl.h"
#include <math.h>
#include <stddef.h>
#include <stdio.h>

typedef struct {
    bool    initialized;
    bool    orbitMode;
    float   orbitYaw;
    float   orbitPitch;
    float   orbitDist;
    bool    draggingPower;
    bool    draggingSpin;
    bool    draggingCueBreak;
    bool    chargingShot;
    Vector2 chargeStartMouse;
    Vector2 chargeScreenDir;
} ArenaViewState;

static BilliardMatch  g_match;
static ArenaViewState g_view = {
    .initialized      = false,
    .orbitMode        = false,
    .orbitYaw         = 0.42f,
    .orbitPitch       = 0.66f,
    .orbitDist        = 3.15f,
    .draggingPower    = false,
    .draggingSpin     = false,
    .draggingCueBreak = false,
    .chargingShot     = false,
    .chargeStartMouse = { 0.0f, 0.0f },
    .chargeScreenDir  = { 1.0f, 0.0f }
};

static const Color g_ballColors[16] = {
    { 246, 243, 236, 255 }, /* 0 Cue */
    { 236, 184,  24, 255 }, /* 1 Yellow */
    {  28,  92, 204, 255 }, /* 2 Blue */
    { 212,  38,  34, 255 }, /* 3 Red */
    { 122,  42, 186, 255 }, /* 4 Purple */
    { 232, 102,  24, 255 }, /* 5 Orange */
    {  26, 146,  64, 255 }, /* 6 Green */
    { 148,  24,  48, 255 }, /* 7 Maroon */
    {  22,  22,  26, 255 }, /* 8 Black */
    { 236, 184,  24, 255 }, /* 9 Yellow stripe */
    {  28,  92, 204, 255 }, /* 10 Blue stripe */
    { 212,  38,  34, 255 }, /* 11 Red stripe */
    { 122,  42, 186, 255 }, /* 12 Purple stripe */
    { 232, 102,  24, 255 }, /* 13 Orange stripe */
    {  26, 146,  64, 255 }, /* 14 Green stripe */
    { 148,  24,  48, 255 }  /* 15 Maroon stripe */
};

void StartNewArenaMatch(GameMode mode, RuleVariant rule, const char *p1Name, const char *p2Name) {
    ResetBilliardMatch(&g_match, mode, rule, p1Name, p2Name);
    g_view.initialized      = true;
    g_view.draggingPower    = false;
    g_view.draggingSpin     = false;
    g_view.draggingCueBreak = false;
    g_view.chargingShot     = false;
}

static Camera3D BuildArenaCamera(void) {
    Camera3D cam = { 0 };
    cam.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    cam.projection = CAMERA_PERSPECTIVE;

    if (!g_view.orbitMode) {
        cam.fovy     = 35.0f;
        cam.target   = (Vector3){ 0.0f, 0.0f, -0.09f };
        cam.position = (Vector3){ 0.0f, 3.88f, 0.05f };
    } else {
        cam.fovy   = 40.0f;
        cam.target = (Vector3){ 0.0f, -0.02f, -0.05f };
        float cosP = cosf(g_view.orbitPitch);
        cam.position = (Vector3){
            cam.target.x + sinf(g_view.orbitYaw) * cosP * g_view.orbitDist,
            cam.target.y + sinf(g_view.orbitPitch) * g_view.orbitDist,
            cam.target.z + cosf(g_view.orbitYaw) * cosP * g_view.orbitDist
        };
    }
    return cam;
}

static void SetLitUniforms(const GameAssets *assets, Vector3 camPos, float shininess, float specStrength) {
    if (!assets->hasLitShader) return;
    float viewPos[3]  = { camPos.x, camPos.y, camPos.z };
    float lightPos[3] = { 0.0f, 2.5f, 0.15f };
    SetShaderValue(assets->litShader, assets->locViewPos, viewPos, SHADER_UNIFORM_VEC3);
    SetShaderValue(assets->litShader, assets->locLightPos, lightPos, SHADER_UNIFORM_VEC3);
    SetShaderValue(assets->litShader, assets->locShininess, &shininess, SHADER_UNIFORM_FLOAT);
    SetShaderValue(assets->litShader, assets->locSpecStrength, &specStrength, SHADER_UNIFORM_FLOAT);
}

static void DrawBallEntity3D(const GameAssets *assets, const Ball *b) {
    if (b->pocketed && b->dropY <= -0.150f) {
        return; /* Sudah masuk jauh ke dasar kantong gelap */
    }

    bool heldCue = (b->id == 0 && (g_match.phase == PHASE_BALL_IN_HAND || g_view.draggingCueBreak));
    Vector3 pos = { b->x, b->pocketed ? b->dropY : (heldCue ? BALL_R + 0.032f : BALL_R), b->z };

    /* Efek gelap & sedikit mengecil halus saat bola masuk ke kedalaman kantong lubang */
    float depthT = b->pocketed ? Clamp((BALL_R - b->dropY) / (BALL_R + 0.14f), 0.0f, 1.0f) : 0.0f;
    unsigned char shade = (unsigned char)(255.0f - depthT * 195.0f);
    Color ballTint = { shade, shade, shade, 255 };
    float ballScale = 1.0f - depthT * 0.14f;

    if (!b->pocketed) {
        float shOff = heldCue ? 0.018f : 0.008f;
        float shAlpha = heldCue ? 0.24f : 0.34f;
        DrawCylinder((Vector3){ pos.x + shOff, 0.0015f, pos.z + shOff },
                     BALL_R * 0.96f, BALL_R * 0.96f, 0.002f, 20, Fade(BLACK, shAlpha));
    }

    if (assets->has3DModels && assets->ballTextures[b->id].id > 0) {
        Model m = assets->ballModel;
        int matIdx = (m.meshCount > 0 && m.meshMaterial != NULL) ? m.meshMaterial[0] : 0;
        if (matIdx >= 0 && matIdx < m.materialCount) {
            m.materials[matIdx].maps[MATERIAL_MAP_DIFFUSE].texture = assets->ballTextures[b->id];
        }

        Vector3 axis = { 1.0f, 0.0f, 0.0f };
        float angleRad = 0.0f;
        QuaternionToAxisAngle(b->rot, &axis, &angleRad);
        DrawModelEx(m, pos, axis, angleRad * RAD2DEG,
                    (Vector3){ ballScale, ballScale, ballScale }, ballTint);
    } else {
        DrawSphere(pos, BALL_R * ballScale, g_ballColors[b->id]);
    }
}

static bool RaycastTablePlane(Camera3D cam3d, float planeY, Vector2 *outXZ) {
    Ray ray = GetScreenToWorldRay(GetMousePosition(), cam3d);
    if (fabsf(ray.direction.y) < 0.0001f) return false;
    float t = (planeY - ray.position.y) / ray.direction.y;
    if (t <= 0.0f) return false;
    outXZ->x = ray.position.x + ray.direction.x * t;
    outXZ->y = ray.position.z + ray.direction.z * t;
    return true;
}

/* Helper 3D: gambar koridor pita transparan selebar 2*halfWidth di atas kain felt (persis foto referensi!) */
static void DrawAimRibbon3D(Vector2 a, Vector2 b, float halfWidth, float y, Color fillCol, Color edgeCol) {
    float dx = b.x - a.x;
    float dz = b.y - a.y;
    float len = sqrtf(dx * dx + dz * dz);
    if (len < 0.002f) return;

    /* Vektor tegak lurus kiri-kanan koridor */
    float px = (-dz / len) * halfWidth;
    float pz = ( dx / len) * halfWidth;

    Vector3 al = { a.x + px, y, a.y + pz };
    Vector3 ar = { a.x - px, y, a.y - pz };
    Vector3 bl = { b.x + px, y, b.y + pz };
    Vector3 br = { b.x - px, y, b.y - pz };

    rlDisableBackfaceCulling();
    rlBegin(RL_QUADS);
        rlColor4ub(fillCol.r, fillCol.g, fillCol.b, fillCol.a);
        rlVertex3f(al.x, al.y, al.z);
        rlVertex3f(ar.x, ar.y, ar.z);
        rlVertex3f(br.x, br.y, br.z);
        rlVertex3f(bl.x, bl.y, bl.z);
    rlEnd();
    rlEnableBackfaceCulling();

    /* Dua garis tepi halus kiri & kanan koridor selebar bola */
    DrawLine3D(al, bl, edgeCol);
    DrawLine3D(ar, br, edgeCol);
}

static bool IsHumanTurn(void) {
    if (g_match.mode == MODE_VS_AI && g_match.currentPlayer == 1) return false;
    return true;
}

void DrawArena3DWorld(AppState *app, const GameAssets *assets) {
    if (!g_view.initialized) {
        StartNewArenaMatch(app->selectedMode, app->selectedRule, app->player1Name, app->player2Name);
    }

    float dt = GetFrameTime();
    float sensNorm = Clamp((app->settings.sensitivity - 1.0f) / 9.0f, 0.0f, 1.0f);

    /* Hotkeys: [C] Camera Mode, [R] Quick Re-rack */
    if (IsKeyPressed(KEY_C)) {
        g_view.orbitMode = !g_view.orbitMode;
    }
    if (IsKeyPressed(KEY_R)) {
        StartNewArenaMatch(app->selectedMode, app->selectedRule, app->player1Name, app->player2Name);
    }

    /* Kontrol kamera 3D Orbit (Right-Drag + Scroll) mengikuti Sensitivity */
    if (g_view.orbitMode) {
        float orbitScale = 0.28f + sensNorm * 1.22f;
        if (IsMouseButtonDown(MOUSE_RIGHT_BUTTON) && !g_view.chargingShot) {
            Vector2 delta = GetMouseDelta();
            g_view.orbitYaw   -= delta.x * 0.0055f * orbitScale;
            g_view.orbitPitch += delta.y * 0.0045f * orbitScale;
            if (g_view.orbitPitch < 0.22f) g_view.orbitPitch = 0.22f;
            if (g_view.orbitPitch > 1.48f) g_view.orbitPitch = 1.48f;
        }
        float wheel = GetMouseWheelMove();
        if (wheel != 0.0f) {
            g_view.orbitDist -= wheel * 0.20f * orbitScale;
            if (g_view.orbitDist < 1.6f) g_view.orbitDist = 1.6f;
            if (g_view.orbitDist > 5.0f) g_view.orbitDist = 5.0f;
        }
    }

    /* Background lantai kayu pub gelap */
    float winW = (float)GetScreenWidth();
    float winH = (float)GetScreenHeight();
    if (HasTexture(assets->woodFloor)) {
        UiDrawTextureCover(assets->woodFloor, winW, winH, (Color){ 215, 200, 185, 255 });
        DrawRectangleGradientV(0, 0, (int)winW, (int)winH, Fade(BLACK, 0.35f), Fade(BLACK, 0.48f));
    } else {
        DrawRectangleGradientV(0, 0, (int)winW, (int)winH,
                               (Color){ 48, 28, 14, 255 }, (Color){ 24, 14, 7, 255 });
    }

    Camera3D cam3d = BuildArenaCamera();

    /* Cek apakah kursor berada di area HUD (atas, Power Bar kiri, Spin kanan, bar bawah) */
    bool overHud = (app->virtualMouse.y < 126.0f) ||
                   (app->virtualMouse.x < 175.0f) ||
                   (app->virtualMouse.x > 1110.0f) ||
                   (app->virtualMouse.y > 652.0f);

    /* ========================================================================
     * UPDATE LOGIKA GAMEPLAY, TIMER & FISIKA
     * ======================================================================== */
    if (g_match.mode != MODE_PRACTICE &&
        (g_match.phase == PHASE_AIMING || g_match.phase == PHASE_BALL_IN_HAND)) {
        g_match.turnTimer -= dt;
        if (g_match.turnTimer <= 0.0f) {
            g_view.chargingShot     = false;
            g_view.draggingPower    = false;
            g_view.draggingSpin     = false;
            g_view.draggingCueBreak = false;
            HandleTurnTimeout(&g_match, app);
        }
    }

    if (g_match.phase == PHASE_AIMING) {
        StepPocketDropAnimations(&g_match, dt);
        if (IsHumanTurn()) {
            const float baulkLineX = -PLAY_HALF_W * 0.5f;

            if (g_view.draggingCueBreak) {
                /* Drag bola putih saat Break Shot -> terkunci ketat di belakang garis putih! */
                g_match.powerPct = 0.0f;
                if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
                    Vector2 hitXZ = { 0 };
                    if (RaycastTablePlane(cam3d, BALL_R, &hitXZ)) {
                        float cx = Clamp(hitXZ.x, -PLAY_HALF_W + BALL_R * 1.15f, baulkLineX);
                        float cz = Clamp(hitXZ.y, -PLAY_HALF_H + BALL_R * 1.15f, PLAY_HALF_H - BALL_R * 1.15f);
                        if (IsSpotFreeForCue(&g_match, cx, cz)) {
                            g_match.balls[0].x = cx;
                            g_match.balls[0].z = cz;
                        }
                    }
                } else {
                    g_view.draggingCueBreak = false;
                }
            } else if (g_view.chargingShot) {
                /* Arah terkunci mati! Tarik mundur = naikkan power, dorong maju = turunkan power */
                if (IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) {
                    g_view.chargingShot = false;
                    g_match.powerPct = 0.0f;
                } else if (IsMouseButtonDown(MOUSE_LEFT_BUTTON)) {
                    Vector2 curMouse = GetMousePosition();
                    float dx = curMouse.x - g_view.chargeStartMouse.x;
                    float dy = curMouse.y - g_view.chargeStartMouse.y;
                    /* Proyeksi mundur berlawanan arah bidik di layar */
                    float pullPx = -(dx * g_view.chargeScreenDir.x + dy * g_view.chargeScreenDir.y);

                    float scaleY = (float)GetScreenHeight() / 720.0f;
                    /* Sens 1 = tarikan jauh ~420px (presisi), Sens 10 = tarikan pendek ~130px (responsif) */
                    float maxPullPx = (420.0f - sensNorm * 290.0f) * scaleY;
                    if (maxPullPx < 100.0f * scaleY) maxPullPx = 100.0f * scaleY;

                    g_match.powerPct = Clamp((pullPx / maxPullPx) * 100.0f, 0.0f, 100.0f);
                } else {
                    /* Klik kiri dilepas -> tembak jika power >= 5%, atau batal aman jika < 5% */
                    g_view.chargingShot = false;
                    if (g_match.powerPct >= 5.0f) {
                        TriggerCueStrike(&g_match);
                    } else {
                        g_match.powerPct = 0.0f;
                    }
                }
            } else if (!g_view.draggingPower && !g_view.draggingSpin) {
                /* Mouse bebas: putar arah bidik stik 3D mengikuti kursor + kehalusan sesuai Sensitivity */
                g_match.powerPct = 0.0f;

                /* Bonus: micro-aiming presisi via keyboard A/D atau Panah Kiri/Kanan */
                float keyTurnSpeed = (0.14f + sensNorm * 0.85f) * dt;
                if (IsKeyDown(KEY_LEFT)  || IsKeyDown(KEY_A)) g_match.aimAngle -= keyTurnSpeed;
                if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) g_match.aimAngle += keyTurnSpeed;

                Vector2 hitXZ = { 0 };
                if (!overHud && !IsMouseButtonDown(MOUSE_RIGHT_BUTTON) &&
                    RaycastTablePlane(cam3d, BALL_R, &hitXZ)) {
                    float dx = hitXZ.x - g_match.balls[0].x;
                    float dz = hitXZ.y - g_match.balls[0].z;
                    float distSq = dx * dx + dz * dz;
                    bool hoverCueForBreak = g_match.isBreakShot && (distSq < (BALL_R * 2.1f) * (BALL_R * 2.1f));

                    /* Hanya perbarui bidikan dari mouse jika kursor benar-benar bergerak */
                    Vector2 mDelta = GetMouseDelta();
                    bool mouseMoved = (mDelta.x * mDelta.x + mDelta.y * mDelta.y) > 0.01f;

                    if (!hoverCueForBreak && distSq > 0.0004f && mouseMoved) {
                        float targetAngle = atan2f(dz, dx);
                        if (app->settings.sensitivity >= 9.5f) {
                            g_match.aimAngle = targetAngle;
                        } else {
                            float diff = targetAngle - g_match.aimAngle;
                            while (diff >  3.14159265f) diff -= 6.28318530f;
                            while (diff < -3.14159265f) diff += 6.28318530f;
                            /* Sens 1 = lambat/presisi (followRate ~2.2), Sens 8 = cepat/halus (~18) */
                            float followRate = 2.2f + sensNorm * sensNorm * 26.0f;
                            float alpha = Clamp(followRate * dt, 0.0f, 1.0f);
                            g_match.aimAngle += diff * alpha;
                        }
                    }

                    /* Saat Break: klik tepat pada bola putih = geser bola di belakang garis putih */
                    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
                        if (hoverCueForBreak) {
                            g_view.draggingCueBreak = true;
                        } else {
                            g_view.chargingShot     = true;
                            g_view.chargeStartMouse = GetMousePosition();
                            Vector3 cue3   = { g_match.balls[0].x, BALL_R, g_match.balls[0].z };
                            Vector3 ahead3 = { cue3.x + cosf(g_match.aimAngle), BALL_R, cue3.z + sinf(g_match.aimAngle) };
                            Vector2 s0 = GetWorldToScreen(cue3, cam3d);
                            Vector2 s1 = GetWorldToScreen(ahead3, cam3d);
                            Vector2 sDir = { s1.x - s0.x, s1.y - s0.y };
                            float sLen = sqrtf(sDir.x * sDir.x + sDir.y * sDir.y);
                            if (sLen > 0.001f) {
                                g_view.chargeScreenDir = (Vector2){ sDir.x / sLen, sDir.y / sLen };
                            } else {
                                g_view.chargeScreenDir = (Vector2){ 1.0f, 0.0f };
                            }
                            g_match.powerPct = 0.0f;
                        }
                    }
                }
            }
        } else {
            g_view.chargingShot = false;
            g_view.draggingCueBreak = false;
            UpdateSimpleAI(&g_match, dt);
        }
    } else if (g_match.phase == PHASE_STRIKE_ANIM) {
        g_view.chargingShot = false;
        g_match.strikeAnimT += dt * 11.0f;
        if (g_match.strikeAnimT >= 1.0f) {
            g_match.strikeAnimT = 1.0f;
            ExecuteCueImpulse(&g_match);
        }
    } else if (g_match.phase == PHASE_MOVING) {
        StepBilliardPhysics(&g_match, dt);
        if (!AreAnyBallsMoving(&g_match)) {
            EvaluateTurnEnd(&g_match, app);
        }
    } else if (g_match.phase == PHASE_BALL_IN_HAND) {
        /* HANYA animasikan bola yang jatuh ke lubang - JANGAN jalankan tabrakan agar bola lain tidak tergeser! */
        StepPocketDropAnimations(&g_match, dt);

        Vector2 hitXZ = { 0 };
        if (!overHud && !IsMouseButtonDown(MOUSE_RIGHT_BUTTON) &&
            RaycastTablePlane(cam3d, BALL_R, &hitXZ)) {
            float cx = Clamp(hitXZ.x, -PLAY_HALF_W + BALL_R * 1.2f, PLAY_HALF_W - BALL_R * 1.2f);
            float cz = Clamp(hitXZ.y, -PLAY_HALF_H + BALL_R * 1.2f, PLAY_HALF_H - BALL_R * 1.2f);
            g_match.balls[0].x = cx;
            g_match.balls[0].z = cz;
            g_match.balls[0].dropY = BALL_R;
            g_match.balls[0].pocketed = false;

            if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && IsSpotFreeForCue(&g_match, cx, cz)) {
                g_match.phase = PHASE_AIMING;
                g_match.powerPct = 0.0f;
                snprintf(g_match.statusMsg, sizeof(g_match.statusMsg),
                         "Bola putih diletakkan! Arahkan mouse, Tahan Klik Kiri & Tarik Mundur");
            }
        }
    }

    /* ========================================================================
     * RENDER 3D WORLD
     * ======================================================================== */
    BeginMode3D(cam3d);
        /* 1. Meja Billiard 3D (table.glb) */
        SetLitUniforms(assets, cam3d.position, 22.0f, 0.28f);
        if (assets->has3DModels) {
            DrawModel(assets->tableModel, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
        }

        /* 2. 16 Bola Billiard 3D dengan rotasi menggelinding + drop shadow */
        SetLitUniforms(assets, cam3d.position, 72.0f, 0.65f);
        for (int i = 0; i < NUM_BALLS; i++) {
            DrawBallEntity3D(assets, &g_match.balls[i]);
        }

        /* Indikator zona Kitchen (belakang garis putih) & cincin bola putih saat Break Shot */
        if (g_match.phase == PHASE_AIMING && g_match.isBreakShot && IsHumanTurn()) {
            float baulkX = -PLAY_HALF_W * 0.5f;
            float zoneAlpha = g_view.draggingCueBreak ? 0.16f : 0.07f;
            DrawAimRibbon3D((Vector2){ -PLAY_HALF_W + 0.01f, 0.0f },
                            (Vector2){ baulkX, 0.0f },
                            PLAY_HALF_H - 0.01f, 0.0028f,
                            Fade((Color){ 160, 255, 190, 255 }, zoneAlpha),
                            Fade(WHITE, g_view.draggingCueBreak ? 0.55f : 0.22f));

            Color cueRing = g_view.draggingCueBreak
                ? (Color){ 90, 245, 138, 240 }
                : Fade(WHITE, 0.50f + 0.30f * sinf((float)GetTime() * 5.0f));
            DrawCircle3D((Vector3){ g_match.balls[0].x, 0.006f, g_match.balls[0].z },
                         BALL_R * 1.48f, (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, cueRing);
        }

        /* Indikator cincin valid/invalid saat Ball-in-Hand */
        if (g_match.phase == PHASE_BALL_IN_HAND) {
            bool valid = IsSpotFreeForCue(&g_match, g_match.balls[0].x, g_match.balls[0].z);
            Color ringCol = valid ? (Color){ 90, 240, 130, 230 } : (Color){ 240, 80, 80, 230 };
            DrawCircle3D((Vector3){ g_match.balls[0].x, BALL_R * 0.4f, g_match.balls[0].z },
                         BALL_R * 1.45f, (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, ringCol);
        }

        /* 3. Pita Bidik Selebar Bola (persis foto referensi) + Pantulan Rekursif (P9) + Ghost Ball */
        if ((g_match.phase == PHASE_AIMING || g_match.phase == PHASE_STRIKE_ANIM) &&
            !g_view.draggingCueBreak && app->settings.showAimGuide && !g_match.balls[0].pocketed) {
            AimPrediction pred;
            ComputeAimPrediction(&g_match, g_match.aimAngle, 2, &pred);

            bool illegalTarget = pred.hitBall && !IsBallLegalTargetForCurrentPlayer(&g_match, pred.hitBallId);
            Color baseBeam = illegalTarget ? (Color){ 248, 74, 74, 255 } : (Color){ 232, 255, 232, 255 };
            float beamY = 0.0045f;

            for (int s = 0; s < pred.segmentCount; s++) {
                float fillAlpha = (s == 0) ? 0.16f : (s == 1 ? 0.09f : 0.05f);
                float edgeAlpha = (s == 0) ? 0.44f : (s == 1 ? 0.28f : 0.16f);
                Color segCol = (s == 0 || illegalTarget) ? baseBeam : UI_COL_GOLD_BRIGHT;

                DrawAimRibbon3D(pred.segments[s].start, pred.segments[s].end,
                                BALL_R, beamY, Fade(segCol, fillAlpha), Fade(segCol, edgeAlpha));

                /* Titik tengah fokus di sepanjang segmen pertama (seperti foto referensi) */
                if (s == 0) {
                    Vector2 mid = {
                        (pred.segments[0].start.x + pred.segments[0].end.x) * 0.5f,
                        (pred.segments[0].start.y + pred.segments[0].end.y) * 0.5f
                    };
                    DrawCylinder((Vector3){ mid.x, beamY + 0.001f, mid.y },
                                 0.008f, 0.008f, 0.0015f, 16, Fade(segCol, 0.65f));
                }
            }

            if (pred.hitBall) {
                /* Ghost ball isi transparan + cincin luar terang (persis foto referensi) */
                Vector3 ghostDisc = { pred.ghostPos.x, beamY + 0.001f, pred.ghostPos.y };
                DrawCylinder(ghostDisc, BALL_R, BALL_R, 0.0018f, 32, Fade(baseBeam, 0.30f));

                Vector3 ghostRing = { pred.ghostPos.x, beamY + 0.0032f, pred.ghostPos.y };
                DrawCircle3D(ghostRing, BALL_R,          (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, Fade(baseBeam, 0.95f));
                DrawCircle3D(ghostRing, BALL_R * 0.94f,  (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, Fade(baseBeam, 0.70f));

                if (illegalTarget) {
                    float xr = BALL_R * 0.58f;
                    DrawLine3D((Vector3){ ghostRing.x - xr, beamY + 0.005f, ghostRing.z - xr },
                               (Vector3){ ghostRing.x + xr, beamY + 0.005f, ghostRing.z + xr }, Fade(baseBeam, 0.98f));
                    DrawLine3D((Vector3){ ghostRing.x - xr, beamY + 0.005f, ghostRing.z + xr },
                               (Vector3){ ghostRing.x + xr, beamY + 0.005f, ghostRing.z - xr }, Fade(baseBeam, 0.98f));
                } else {
                    /* Garis arah meluncur bola target (pita ramping emas-putih terang) */
                    Vector2 tEnd2 = {
                        pred.targetStart.x + pred.targetDir.x * 0.42f,
                        pred.targetStart.y + pred.targetDir.y * 0.42f
                    };
                    DrawAimRibbon3D(pred.targetStart, tEnd2, 0.007f, beamY + 0.002f,
                                    Fade(UI_COL_GOLD_BRIGHT, 0.85f), Fade(WHITE, 0.85f));

                    /* Garis tipis arah belokan bola putih setelah tumbukan (tangent line) */
                    if (pred.hasCueDeflect) {
                        Vector2 cEnd2 = {
                            pred.ghostPos.x + pred.cueDeflectDir.x * 0.26f,
                            pred.ghostPos.y + pred.cueDeflectDir.y * 0.26f
                        };
                        DrawLine3D((Vector3){ pred.ghostPos.x, beamY + 0.003f, pred.ghostPos.y },
                                   (Vector3){ cEnd2.x,         beamY + 0.003f, cEnd2.y },
                                   Fade(WHITE, 0.65f));
                    }
                }
            } else if (pred.segmentCount > 0) {
                /* Jika kena dinding cushion (bukan bola), tampilkan lingkaran titik pantul lembut */
                Vector2 endPt = pred.segments[pred.segmentCount - 1].end;
                DrawCircle3D((Vector3){ endPt.x, beamY + 0.003f, endPt.y },
                             BALL_R * 0.85f, (Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f, Fade(UI_COL_GOLD_BRIGHT, 0.55f));
            }
        }

        /* 4. Stik Cue 3D (muncul saat membidik & animasi mendorong bola) */
        if ((g_match.phase == PHASE_AIMING || g_match.phase == PHASE_STRIKE_ANIM) &&
            !g_view.draggingCueBreak && assets->has3DModels && !g_match.balls[0].pocketed) {
            SetLitUniforms(assets, cam3d.position, 32.0f, 0.35f);
            float pullback = 0.032f + (g_match.powerPct / 100.0f) * 0.30f;
            if (g_match.phase == PHASE_STRIKE_ANIM) {
                /* Lerp cepat dari tarikan penuh menuju tepat menempel bola putih */
                pullback = g_match.strikePullback * (1.0f - g_match.strikeAnimT);
            }

            float dirX = cosf(g_match.aimAngle);
            float dirZ = sinf(g_match.aimAngle);
            /* Geser ujung tip stik 3D sesuai titik pukul (Topspin/Backspin & Left/Right English) */
            float rightX = -dirZ;
            float rightZ =  dirX;
            float sideOff = g_match.cueSpinX * BALL_R * 0.56f;
            float vertOff = g_match.cueSpinY * BALL_R * 0.50f;
            Vector3 tipPos = {
                g_match.balls[0].x - dirX * (BALL_R + pullback) + rightX * sideOff,
                BALL_R + 0.002f + vertOff,
                g_match.balls[0].z - dirZ * (BALL_R + pullback) + rightZ * sideOff
            };
            float yawDeg = -g_match.aimAngle * RAD2DEG;
            DrawModelEx(assets->cueModel, tipPos, (Vector3){ 0.0f, 1.0f, 0.0f },
                        yawDeg, (Vector3){ 1.0f, 1.0f, 1.0f }, WHITE);
        }
    EndMode3D();
}

/* ============================================================================
 * 2D HUD (Persis Desain Figma Arena_Billiard + Dinamis Status Game)
 * ============================================================================ */
static void DrawHudEmptySlot(Vector2 center, float r) {
    DrawCircleV(center, r, Fade(BLACK, 0.36f));
    DrawCircleLinesV(center, r, Fade(UI_COL_GOLD, 0.38f));
    DrawCircleV(center, r * 0.24f, Fade(WHITE, 0.14f));
}

static void DrawHudMiniBall(Vector2 center, float r, int num, bool pocketed) {
    float alpha = pocketed ? 0.22f : 1.0f;
    DrawCircleV((Vector2){ center.x, center.y + 2.0f }, r, Fade(BLACK, 0.45f * alpha));

    if (num <= 8) {
        DrawCircleV(center, r, Fade(g_ballColors[num], alpha));
    } else {
        DrawCircleV(center, r, Fade(UI_COL_BTN_CREAM, alpha));
        DrawRectangleRounded((Rectangle){ center.x - r * 0.94f, center.y - r * 0.48f, r * 1.88f, r * 0.96f },
                             0.45f, 6, Fade(g_ballColors[num], alpha));
    }

    if (!pocketed) {
        DrawCircleV((Vector2){ center.x - r * 0.28f, center.y - r * 0.32f }, r * 0.28f, Fade(WHITE, 0.32f));
    }
    DrawCircleV(center, r * 0.44f, Fade(WHITE, alpha));

    char numStr[4];
    snprintf(numStr, sizeof(numStr), "%d", num);
    float fs = (num >= 10) ? 12.0f : 14.0f;
    float tw = UiMeasureTextBold(numStr, fs);
    UiDrawTextBold(numStr, center.x - tw * 0.5f, center.y - fs * 0.52f, fs, Fade((Color){ 18, 18, 22, 255 }, alpha));
    DrawCircleLinesV(center, r, Fade(BLACK, 0.35f * alpha));
}

/* Gambar stroke progress timer mulus mengelilingi tepi rounded-rect profil (ala 8 Ball Pool!) */
static void DrawRoundedRectTimerStroke(Rectangle r, float cornerRad, float progress,
                                       float thickness, Color col) {
    if (progress <= 0.001f) return;
    if (progress > 1.0f) progress = 1.0f;

    const int arcSegs = 6;
    Vector2 pts[64];
    int n = 0;

    float cx = r.x + r.width * 0.5f;
    float x0 = r.x, x1 = r.x + r.width;
    float y0 = r.y, y1 = r.y + r.height;
    float rad = cornerRad;

    /* Mulai dari tengah atas -> keliling searah jarum jam */
    pts[n++] = (Vector2){ cx, y0 };

    /* 1. Sudut kanan-atas (-90 -> 0 deg) */
    for (int i = 0; i <= arcSegs; i++) {
        float a = (-90.0f + (90.0f * i / arcSegs)) * DEG2RAD;
        pts[n++] = (Vector2){ (x1 - rad) + cosf(a) * rad, (y0 + rad) + sinf(a) * rad };
    }
    /* 2. Sudut kanan-bawah (0 -> 90 deg) */
    for (int i = 0; i <= arcSegs; i++) {
        float a = (0.0f + (90.0f * i / arcSegs)) * DEG2RAD;
        pts[n++] = (Vector2){ (x1 - rad) + cosf(a) * rad, (y1 - rad) + sinf(a) * rad };
    }
    /* 3. Sudut kiri-bawah (90 -> 180 deg) */
    for (int i = 0; i <= arcSegs; i++) {
        float a = (90.0f + (90.0f * i / arcSegs)) * DEG2RAD;
        pts[n++] = (Vector2){ (x0 + rad) + cosf(a) * rad, (y1 - rad) + sinf(a) * rad };
    }
    /* 4. Sudut kiri-atas (180 -> 270 deg) */
    for (int i = 0; i <= arcSegs; i++) {
        float a = (180.0f + (90.0f * i / arcSegs)) * DEG2RAD;
        pts[n++] = (Vector2){ (x0 + rad) + cosf(a) * rad, (y0 + rad) + sinf(a) * rad };
    }
    /* Tutup kembali ke tengah atas */
    pts[n++] = (Vector2){ cx, y0 };

    /* Hitung total panjang keliling */
    float totalLen = 0.0f;
    for (int i = 0; i < n - 1; i++) {
        totalLen += Vector2Distance(pts[i], pts[i + 1]);
    }

    float drawLen = totalLen * progress;
    float accum = 0.0f;

    /* Gambar segmen sepanjang sisa waktu (dari ujung akhir ke tengah atas agar menyusut searah jarum jam!) */
    float startSkip = totalLen - drawLen;
    for (int i = 0; i < n - 1; i++) {
        float segLen = Vector2Distance(pts[i], pts[i + 1]);
        if (segLen < 1e-5f) continue;

        float segEnd = accum + segLen;
        if (segEnd > startSkip) {
            float t0 = (accum < startSkip) ? ((startSkip - accum) / segLen) : 0.0f;
            Vector2 pA = Vector2Lerp(pts[i], pts[i + 1], t0);
            Vector2 pB = pts[i + 1];
            DrawLineEx(pA, pB, thickness, col);
            DrawCircleV(pA, thickness * 0.48f, col);
            DrawCircleV(pB, thickness * 0.48f, col);
        }
        accum = segEnd;
    }
}

static void DrawAvatarBox(Rectangle r, bool activeTurn, bool showTimer, float timeLeft, float timeMax) {
    DrawRectangleRounded((Rectangle){ r.x, r.y + 4, r.width, r.height }, 0.22f, 8, Fade(BLACK, 0.45f));
    DrawRectangleRounded(r, 0.22f, 8, activeTurn ? (Color){ 138, 82, 36, 255 } : (Color){ 96, 56, 28, 255 });
    DrawRectangleRoundedLinesEx(r, 0.22f, 8, 2.2f,
                                activeTurn ? Fade(BLACK, 0.65f) : (Color){ 28, 16, 8, 255 });

    float cx = r.x + r.width * 0.5f;
    float cy = r.y + r.height * 0.5f;
    float s  = r.width / 94.0f;
    Color iconCol = activeTurn ? (Color){ 252, 226, 158, 255 } : (Color){ 210, 182, 126, 220 };
    DrawCircle((int)cx, (int)(cy - 14.0f * s), 14.0f * s, iconCol);
    DrawCircleLines((int)cx, (int)(cy - 14.0f * s), 14.0f * s, (Color){ 28, 16, 8, 255 });
    DrawRectangleRounded((Rectangle){ cx - 22.0f * s, cy + 4.0f * s, 44.0f * s, 24.0f * s }, 0.65f, 8, iconCol);
    DrawRectangleRoundedLinesEx((Rectangle){ cx - 22.0f * s, cy + 4.0f * s, 44.0f * s, 24.0f * s }, 0.65f, 8, 1.8f, (Color){ 28, 16, 8, 255 });

    /* Stroke timer keliling kotak profil saat giliran aktif */
    if (activeTurn) {
        if (showTimer && timeMax > 0.0f) {
            float ratio = Clamp(timeLeft / timeMax, 0.0f, 1.0f);
            Color timerCol;
            if (ratio > 0.50f) {
                timerCol = (Color){ 72, 226, 114, 255 };       /* Hijau cerah */
            } else if (ratio > 0.20f) {
                timerCol = (Color){ 248, 198, 42, 255 };       /* Kuning emas */
            } else {
                /* Merah terang + efek kedip halus saat <= 6 detik */
                float pulse = 0.70f + 0.30f * sinf((float)GetTime() * 14.0f);
                timerCol = Fade((Color){ 252, 66, 66, 255 }, pulse);
            }

            /* Track gelap tipis di belakang stroke + progress stroke menyala */
            DrawRectangleRoundedLinesEx(r, 0.22f, 8, 4.5f, Fade(BLACK, 0.50f));
            DrawRoundedRectTimerStroke(r, r.width * 0.11f, ratio, 4.6f, timerCol);

            /* Badge detik kecil rapi di tepi bawah kotak profil */
            char tBuf[12];
            int sec = (int)ceilf(timeLeft);
            if (sec < 0) sec = 0;
            snprintf(tBuf, sizeof(tBuf), "%ds", sec);
            float tw = UiMeasureTextBold(tBuf, 14.0f);
            Rectangle badge = { cx - (tw + 12.0f) * 0.5f, r.y + r.height - 10.0f, tw + 12.0f, 18.0f };
            DrawRectangleRounded(badge, 0.8f, 6, (Color){ 20, 14, 10, 235 });
            DrawRectangleRoundedLinesEx(badge, 0.8f, 6, 1.5f, timerCol);
            UiDrawTextBold(tBuf, badge.x + 6.0f, badge.y + 2.0f, 14.0f, timerCol);
        } else {
            DrawRectangleRoundedLinesEx(r, 0.22f, 8, 3.2f, UI_COL_GOLD_BRIGHT);
        }
    }
}

static void UpdateDrawPowerBar(Vector2 mouse) {
    Rectangle bar = { 88.0f, 244.0f, 60.0f, 314.0f };
    Rectangle hit = { bar.x - 14.0f, bar.y - 12.0f, bar.width + 28.0f, bar.height + 24.0f };

    bool canControl = (g_match.phase == PHASE_AIMING && IsHumanTurn() && !g_view.chargingShot);
    if (canControl && CheckCollisionPointRec(mouse, hit) && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        g_view.draggingPower = true;
    }

    if (g_view.draggingPower) {
        if (IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) {
            g_view.draggingPower = false;
            g_match.powerPct = 0.0f;
        } else if (IsMouseButtonDown(MOUSE_LEFT_BUTTON) && canControl) {
            /* Tarik KE BAWAH = naikkan power (0% di atas -> 100% di bawah, persis 8 Ball Pool & Figma!) */
            float t = (mouse.y - (bar.y + 26.0f)) / (bar.height - 52.0f);
            g_match.powerPct = roundf(Clamp(t, 0.0f, 1.0f) * 100.0f);
        } else {
            /* Lepas drag Power Bar -> langsung tembak jika >= 5%, batal jika < 5% */
            g_view.draggingPower = false;
            if (g_match.powerPct >= 5.0f) {
                TriggerCueStrike(&g_match);
            } else {
                g_match.powerPct = 0.0f;
            }
        }
    }

    bool activePull = g_view.draggingPower || g_view.chargingShot;

    const char *lbl = "Power";
    float lw = UiMeasureTextBold(lbl, 22.0f);
    UiDrawTextBold(lbl, bar.x + (bar.width - lw) * 0.5f, bar.y - 34.0f, 22.0f, UI_COL_TEXT_LIGHT);

    DrawRectangleRounded((Rectangle){ bar.x, bar.y + 4, bar.width, bar.height }, 0.9f, 16, Fade(BLACK, 0.45f));
    DrawRectangleRounded(bar, 0.9f, 16, (Color){ 246, 178, 18, 255 });
    DrawRectangleGradientV((int)(bar.x + 4), (int)(bar.y + 22), (int)(bar.width - 8), (int)(bar.height - 44),
                           (Color){ 252, 198, 16, 255 }, (Color){ 224, 82, 16, 255 });
    DrawRectangleRoundedLinesEx(bar, 0.9f, 16, activePull ? 3.2f : 2.0f,
                                activePull ? WHITE : (Color){ 40, 22, 10, 220 });

    float midX = bar.x + bar.width * 0.5f;
    DrawLineEx((Vector2){ midX, bar.y + 22.0f }, (Vector2){ midX, bar.y + bar.height - 22.0f },
               2.0f, (Color){ 45, 25, 10, 180 });

    /* Knob turun dari atas (0%) ke bawah (100%) mengikuti tarikan stik */
    float norm = g_match.powerPct / 100.0f;
    float knobY = (bar.y + 26.0f) + norm * (bar.height - 52.0f);
    DrawCircleV((Vector2){ midX, knobY }, 14.0f, WHITE);
    DrawCircleLinesV((Vector2){ midX, knobY }, 14.0f, (Color){ 32, 20, 10, 255 });

    char pctBuf[16];
    snprintf(pctBuf, sizeof(pctBuf), "%d%%", (int)roundf(g_match.powerPct));
    float pw = UiMeasureTextBold(pctBuf, 22.0f);
    UiDrawTextBold(pctBuf, bar.x + (bar.width - pw) * 0.5f, bar.y + bar.height + 12.0f, 22.0f,
                   activePull ? UI_COL_GOLD_BRIGHT : UI_COL_TEXT_LIGHT);
}

/* Widget Cue Ball Spin (Titik Pukul Bola Putih: Topspin / Backspin / Left-Right English) */
static void UpdateDrawSpinWidget(Vector2 mouse) {
    const Vector2 center = { 1194.0f, 396.0f };
    const float   radius = 44.0f;
    const float   maxOff = 0.80f; /* Batas aman agar titik pukul tidak lewat pinggir bola */

    bool canControl = (g_match.phase == PHASE_AIMING && IsHumanTurn() &&
                       !g_view.chargingShot && !g_view.draggingPower && !g_view.draggingCueBreak);
    float dist = Vector2Distance(mouse, center);
    bool hovered = (dist <= radius + 10.0f);

    if (canControl && hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        g_view.draggingSpin = true;
    }
    if (!IsMouseButtonDown(MOUSE_LEFT_BUTTON) || !canControl) {
        g_view.draggingSpin = false;
    }

    if (g_view.draggingSpin) {
        float nx = (mouse.x - center.x) / radius;
        float ny = -(mouse.y - center.y) / radius; /* +Y ke atas = Topspin */
        float mag = sqrtf(nx * nx + ny * ny);
        if (mag > maxOff) {
            nx = (nx / mag) * maxOff;
            ny = (ny / mag) * maxOff;
        }
        /* Snap halus ke titik tengah jika sangat dekat pusat */
        if (mag < 0.08f) {
            nx = 0.0f;
            ny = 0.0f;
        }
        g_match.cueSpinX = nx;
        g_match.cueSpinY = ny;
    }

    /* Klik kanan di widget spin -> cepat reset ke tengah */
    if (canControl && hovered && IsMouseButtonPressed(MOUSE_RIGHT_BUTTON)) {
        g_match.cueSpinX = 0.0f;
        g_match.cueSpinY = 0.0f;
    }

    /* Label atas "Spin" */
    const char *lbl = "Spin";
    float lw = UiMeasureTextBold(lbl, 22.0f);
    UiDrawTextBold(lbl, center.x - lw * 0.5f, center.y - radius - 34.0f, 22.0f, UI_COL_TEXT_LIGHT);

    /* Shadow & badan bola putih 3D-shaded (100% rapi di dalam ring emas) */
    DrawCircleV((Vector2){ center.x, center.y + 5.0f }, radius + 3.0f, Fade(BLACK, 0.45f));
    DrawCircleV(center, radius + 3.0f, (g_view.draggingSpin || hovered) ? UI_COL_GOLD_BRIGHT : UI_COL_GOLD);
    DrawCircleGradient(center, radius, (Color){ 252, 250, 245, 255 }, (Color){ 198, 192, 180, 255 });
    DrawCircleGradient((Vector2){ center.x - 13.0f, center.y - 13.0f }, 15.0f,
                       Fade(WHITE, 0.78f), Fade(WHITE, 0.0f));

    /* Garis bantu crosshair tipis */
    DrawLineEx((Vector2){ center.x - radius + 7.0f, center.y },
               (Vector2){ center.x + radius - 7.0f, center.y }, 1.2f, Fade(BLACK, 0.16f));
    DrawLineEx((Vector2){ center.x, center.y - radius + 7.0f },
               (Vector2){ center.x, center.y + radius - 7.0f }, 1.2f, Fade(BLACK, 0.16f));
    DrawCircleLinesV(center, radius * 0.42f, Fade(BLACK, 0.12f));

    /* Titik merah posisi pukul stik */
    Vector2 dotPos = {
        center.x + g_match.cueSpinX * radius,
        center.y - g_match.cueSpinY * radius
    };
    DrawCircleV((Vector2){ dotPos.x, dotPos.y + 1.5f }, 8.5f, Fade(BLACK, 0.25f));
    DrawCircleV(dotPos, 8.0f, (Color){ 214, 34, 34, 255 });
    DrawCircleLinesV(dotPos, 8.0f, WHITE);

    /* Label jenis spin aktif di bawah bola */
    const char *spinLabel = "Center";
    bool hasTop  = (g_match.cueSpinY >  0.18f);
    bool hasBack = (g_match.cueSpinY < -0.18f);
    bool hasR    = (g_match.cueSpinX >  0.18f);
    bool hasL    = (g_match.cueSpinX < -0.18f);

    if (hasTop && hasR)       spinLabel = "Top-Right";
    else if (hasTop && hasL)  spinLabel = "Top-Left";
    else if (hasBack && hasR) spinLabel = "Back-Right";
    else if (hasBack && hasL) spinLabel = "Back-Left";
    else if (hasTop)          spinLabel = "Topspin";
    else if (hasBack)         spinLabel = "Backspin";
    else if (hasR)            spinLabel = "Right Spin";
    else if (hasL)            spinLabel = "Left Spin";

    float slw = UiMeasureTextBold(spinLabel, 17.0f);
    bool isSpun = (hasTop || hasBack || hasL || hasR);
    UiDrawTextBold(spinLabel, center.x - slw * 0.5f, center.y + radius + 12.0f, 17.0f,
                   isSpun ? UI_COL_GOLD_BRIGHT : Fade(UI_COL_TEXT_LIGHT, 0.85f));

    /* Tombol kecil Reset jika titik pukul tidak di tengah */
    if (isSpun && canControl) {
        if (UiButton((Rectangle){ center.x - 36.0f, center.y + radius + 38.0f, 72.0f, 28.0f },
                     "Center", (Color){ 68, 44, 26, 235 }, UI_COL_TEXT_LIGHT, mouse, 15)) {
            g_match.cueSpinX = 0.0f;
            g_match.cueSpinY = 0.0f;
        }
    }
}

static void DrawGameOverOverlay(AppState *app) {
    DrawRectangle(0, 0, VIRTUAL_WIDTH, VIRTUAL_HEIGHT, Fade(BLACK, 0.65f));

    Rectangle card = { 340.0f, 180.0f, 600.0f, 360.0f };
    DrawRectangleRounded(card, 0.06f, 12, (Color){ 24, 42, 30, 248 });
    DrawRectangleRoundedLinesEx(card, 0.06f, 12, 3.0f, UI_COL_GOLD_BRIGHT);

    char title[64];
    const char *winName = (g_match.winner == 0) ? g_match.playerNames[0] : g_match.playerNames[1];
    snprintf(title, sizeof(title), "%s WINS!", winName);
    float titleSize = 40.0f;
    float tw = UiMeasureTextBold(title, titleSize);
    while (tw > card.width - 48.0f && titleSize > 24.0f) {
        titleSize -= 2.0f;
        tw = UiMeasureTextBold(title, titleSize);
    }
    UiDrawTextBold(title, card.x + (card.width - tw) * 0.5f, card.y + 38.0f, titleSize, UI_COL_GOLD_BRIGHT);

    float rw = UiMeasureText(g_match.gameOverReason, 21.0f);
    UiDrawText(g_match.gameOverReason, card.x + (card.width - rw) * 0.5f, card.y + 106.0f, 21.0f, UI_COL_TEXT_LIGHT);

    char statBuf[128];
    snprintf(statBuf, sizeof(statBuf), "%s: %d (%d shot)  |  %s: %d (%d shot)",
             g_match.playerNames[0], g_match.score[0], g_match.shotsTaken[0],
             g_match.playerNames[1], g_match.score[1], g_match.shotsTaken[1]);
    float statSize = 19.0f;
    float sw = UiMeasureTextBold(statBuf, statSize);
    while (sw > card.width - 44.0f && statSize > 14.0f) {
        statSize -= 1.0f;
        sw = UiMeasureTextBold(statBuf, statSize);
    }
    UiDrawTextBold(statBuf, card.x + (card.width - sw) * 0.5f, card.y + 158.0f, statSize, Fade(UI_COL_BTN_CREAM, 0.92f));

    const char *savedNote = "Hasil pertandingan otomatis tersimpan ke Leaderboard!";
    float nw = UiMeasureText(savedNote, 18.0f);
    UiDrawText(savedNote, card.x + (card.width - nw) * 0.5f, card.y + 196.0f, 18.0f, (Color){ 120, 224, 150, 255 });

    if (UiButton((Rectangle){ card.x + 48.0f, card.y + 256.0f, 156.0f, 52.0f }, "Play Again",
                 UI_COL_GOLD, UI_COL_TEXT_DARK, app->virtualMouse, 22)) {
        StartNewArenaMatch(app->selectedMode, app->selectedRule, app->player1Name, app->player2Name);
    }

    if (UiButton((Rectangle){ card.x + 222.0f, card.y + 256.0f, 156.0f, 52.0f }, "Leaderboard",
                 UI_COL_BTN_BROWN, UI_COL_TEXT_LIGHT, app->virtualMouse, 21)) {
        app->previousScreen = SCREEN_LOBBY;
        app->currentScreen  = SCREEN_LEADERBOARD;
    }

    if (UiButton((Rectangle){ card.x + 396.0f, card.y + 256.0f, 156.0f, 52.0f }, "Lobby",
                 (Color){ 52, 48, 44, 255 }, UI_COL_TEXT_LIGHT, app->virtualMouse, 22)) {
        app->currentScreen = SCREEN_LOBBY;
    }
}

void UpdateDrawArenaScreen(AppState *app, const GameAssets *assets) {
    (void)assets;

    bool p1Active = (g_match.currentPlayer == 0 && g_match.phase != PHASE_GAME_OVER);
    bool p2Active = (g_match.currentPlayer == 1 && g_match.phase != PHASE_GAME_OVER);

    /* 1. Pojok kiri atas: tombol Back */
    if (UiIconButton((Rectangle){ 56.0f, 22.0f, 58.0f, 56.0f }, ICON_BACK, app->virtualMouse) ||
        IsKeyPressed(KEY_ESCAPE)) {
        app->currentScreen = SCREEN_LOBBY;
    }

    /* 2. HUD Player 1 (kiri atas) */
    Rectangle p1Pill = { 196.0f, 22.0f, 320.0f, 46.0f };
    DrawRectangleRounded(p1Pill, 0.9f, 14, Fade(BLACK, p1Active ? 0.52f : 0.30f));
    DrawRectangleRoundedLinesEx(p1Pill, 0.9f, 14, p1Active ? 3.0f : 1.8f,
                                p1Active ? UI_COL_GOLD_BRIGHT : Fade(WHITE, 0.72f));

    int lowest9 = (g_match.rule == RULE_9BALL) ? GetLowestRemainingBallId(&g_match) : -1;
    char p1Text[64];
    if (g_match.rule == RULE_9BALL) {
        if (g_match.consecutiveFouls[0] == 2) {
            snprintf(p1Text, sizeof(p1Text), "%s [2 FOULS!]", g_match.playerNames[0]);
        } else if (p1Active && lowest9 > 0) {
            snprintf(p1Text, sizeof(p1Text), "%s [Target #%d]", g_match.playerNames[0], lowest9);
        } else {
            snprintf(p1Text, sizeof(p1Text), "%s [9-Ball]", g_match.playerNames[0]);
        }
    } else {
        const char *p1Tag = (g_match.playerGroup[0] == GROUP_SOLID) ? " [Solid]"
                          : (g_match.playerGroup[0] == GROUP_STRIPE) ? " [Stripe]"
                          : (app->selectedMode == MODE_PRACTICE ? "" : " [Open]");
        snprintf(p1Text, sizeof(p1Text), "%s%s", g_match.playerNames[0], p1Tag);
    }
    float p1Font = 22.0f;
    float p1w = UiMeasureTextBold(p1Text, p1Font);
    while (p1w > p1Pill.width - 34.0f && p1Font > 14.0f) {
        p1Font -= 1.0f;
        p1w = UiMeasureTextBold(p1Text, p1Font);
    }
    Color p1Col = (g_match.rule == RULE_9BALL && g_match.consecutiveFouls[0] == 2)
                ? (Color){ 255, 110, 96, 255 }
                : (p1Active ? UI_COL_GOLD_BRIGHT : UI_COL_TEXT_LIGHT);
    UiDrawTextBold(p1Text, p1Pill.x + p1Pill.width - p1w - 18.0f,
                   p1Pill.y + (p1Pill.height - p1Font) * 0.5f, p1Font, p1Col);

    /* Deretan bola mini kiri atas */
    if (g_match.rule == RULE_9BALL) {
        /* 9-Ball: tampilkan bola 1..5 di kiri (bola target terkecil dilingkari emas menyala!) */
        for (int i = 0; i < 5; i++) {
            int bid = i + 1;
            Vector2 slotPos = { 268.0f + i * 50.0f, 92.0f };
            bool isTarget = (bid == lowest9);
            DrawHudMiniBall(slotPos, isTarget ? 18.0f : 15.5f, bid, g_match.balls[bid].pocketed);
            if (isTarget) {
                DrawCircleLinesV(slotPos, 20.0f, UI_COL_GOLD_BRIGHT);
                DrawCircleLinesV(slotPos, 21.5f, Fade(UI_COL_GOLD_BRIGHT, 0.6f));
            }
        }
    } else {
        /* 8-Ball: 7 slot kosong saat Open Table, terisi setelah grup terkunci */
        for (int i = 0; i < 7; i++) {
            Vector2 slotPos = { 224.0f + i * 44.0f, 92.0f };
            if (app->selectedMode == MODE_PRACTICE) {
                int bid = i + 1;
                DrawHudMiniBall(slotPos, 16.0f, bid, g_match.balls[bid].pocketed);
            } else if (g_match.playerGroup[0] == GROUP_NONE) {
                DrawHudEmptySlot(slotPos, 16.0f);
            } else {
                int rem0 = CountRemainingGroupBalls(&g_match, g_match.playerGroup[0]);
                if (rem0 == 0 && i == 3) {
                    DrawHudMiniBall(slotPos, 17.5f, 8, g_match.balls[8].pocketed);
                    DrawCircleLinesV(slotPos, 19.0f, UI_COL_GOLD_BRIGHT);
                } else {
                    int bid = (g_match.playerGroup[0] == GROUP_STRIPE) ? (i + 9) : (i + 1);
                    DrawHudMiniBall(slotPos, 16.0f, bid, g_match.balls[bid].pocketed);
                }
            }
        }
    }

    /* 3. Dua kotak Avatar tengah + Stroke Shot-Clock Timer (ala 8 Ball Pool) */
    bool showTimer = (g_match.mode != MODE_PRACTICE && g_match.phase != PHASE_GAME_OVER);
    DrawAvatarBox((Rectangle){ 546.0f, 22.0f, 78.0f, 78.0f }, p1Active, showTimer, g_match.turnTimer, TURN_TIME_LIMIT);
    DrawAvatarBox((Rectangle){ 656.0f, 22.0f, 78.0f, 78.0f }, p2Active, showTimer, g_match.turnTimer, TURN_TIME_LIMIT);

    /* 4. HUD Player 2 / AI (kanan atas) */
    Rectangle p2Pill = { 764.0f, 22.0f, 320.0f, 46.0f };
    DrawRectangleRounded(p2Pill, 0.9f, 14, Fade(BLACK, p2Active ? 0.52f : 0.30f));
    DrawRectangleRoundedLinesEx(p2Pill, 0.9f, 14, p2Active ? 3.0f : 1.8f,
                                p2Active ? UI_COL_GOLD_BRIGHT : Fade(WHITE, 0.72f));

    char p2Text[64];
    if (g_match.rule == RULE_9BALL) {
        if (g_match.consecutiveFouls[1] == 2) {
            snprintf(p2Text, sizeof(p2Text), "%s [2 FOULS!]", g_match.playerNames[1]);
        } else if (p2Active && lowest9 > 0) {
            snprintf(p2Text, sizeof(p2Text), "%s [Target #%d]", g_match.playerNames[1], lowest9);
        } else {
            snprintf(p2Text, sizeof(p2Text), "%s [9-Ball]", g_match.playerNames[1]);
        }
    } else {
        const char *p2Tag = (g_match.playerGroup[1] == GROUP_SOLID) ? " [Solid]"
                          : (g_match.playerGroup[1] == GROUP_STRIPE) ? " [Stripe]"
                          : (app->selectedMode == MODE_PRACTICE ? "" : " [Open]");
        snprintf(p2Text, sizeof(p2Text), "%s%s", g_match.playerNames[1], p2Tag);
    }
    float p2Font = 22.0f;
    float p2w = UiMeasureTextBold(p2Text, p2Font);
    while (p2w > p2Pill.width - 34.0f && p2Font > 14.0f) {
        p2Font -= 1.0f;
        p2w = UiMeasureTextBold(p2Text, p2Font);
    }
    Color p2Col = (g_match.rule == RULE_9BALL && g_match.consecutiveFouls[1] == 2)
                ? (Color){ 255, 110, 96, 255 }
                : (p2Active ? UI_COL_GOLD_BRIGHT : UI_COL_TEXT_LIGHT);
    UiDrawTextBold(p2Text, p2Pill.x + 18.0f,
                   p2Pill.y + (p2Pill.height - p2Font) * 0.5f, p2Font, p2Col);

    if (g_match.rule == RULE_9BALL) {
        /* 9-Ball: tampilkan bola 6..9 di kanan */
        for (int i = 0; i < 4; i++) {
            int bid = i + 6;
            Vector2 slotPos = { 824.0f + i * 54.0f, 92.0f };
            bool isTarget = (bid == lowest9);
            DrawHudMiniBall(slotPos, isTarget ? 18.0f : 15.5f, bid, g_match.balls[bid].pocketed);
            if (isTarget) {
                DrawCircleLinesV(slotPos, 20.0f, UI_COL_GOLD_BRIGHT);
                DrawCircleLinesV(slotPos, 21.5f, Fade(UI_COL_GOLD_BRIGHT, 0.6f));
            }
        }
    } else {
        for (int i = 0; i < 7; i++) {
            Vector2 slotPos = { 792.0f + i * 44.0f, 92.0f };
            if (app->selectedMode == MODE_PRACTICE) {
                int bid = i + 9;
                DrawHudMiniBall(slotPos, 16.0f, bid, g_match.balls[bid].pocketed);
            } else if (g_match.playerGroup[1] == GROUP_NONE) {
                DrawHudEmptySlot(slotPos, 16.0f);
            } else {
                int rem1 = CountRemainingGroupBalls(&g_match, g_match.playerGroup[1]);
                if (rem1 == 0 && i == 3) {
                    DrawHudMiniBall(slotPos, 17.5f, 8, g_match.balls[8].pocketed);
                    DrawCircleLinesV(slotPos, 19.0f, UI_COL_GOLD_BRIGHT);
                } else {
                    int bid = (g_match.playerGroup[1] == GROUP_STRIPE) ? (i + 9) : (i + 1);
                    DrawHudMiniBall(slotPos, 16.0f, bid, g_match.balls[bid].pocketed);
                }
            }
        }
    }

    /* 5. Ikon Settings pojok kanan atas */
    if (UiIconButton((Rectangle){ 1166.0f, 22.0f, 58.0f, 56.0f }, ICON_GEAR, app->virtualMouse)) {
        app->previousScreen = SCREEN_ARENA;
        app->currentScreen  = SCREEN_SETTINGS;
    }

    /* 6. Power Bar Vertikal Kiri & Widget Cue Spin Kanan */
    UpdateDrawPowerBar(app->virtualMouse);
    UpdateDrawSpinWidget(app->virtualMouse);

    /* 7. Tombol Toggle Kamera di pojok kanan bawah */
    const char *camLabel = g_view.orbitMode ? "Cam: 3D Orbit [C]" : "Cam: Top-Down [C]";
    if (UiButton((Rectangle){ 1020.0f, 665.0f, 228.0f, 42.0f }, camLabel,
                 UI_COL_WOOD_MID, UI_COL_TEXT_LIGHT, app->virtualMouse, 19)) {
        g_view.orbitMode = !g_view.orbitMode;
    }

    if (g_match.phase == PHASE_GAME_OVER) {
        DrawGameOverOverlay(app);
    }
}
