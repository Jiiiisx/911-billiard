#include "audio_mgr.h"
#include "billiard_game.h"
#include "raymath.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define PHYSICS_SUBSTEPS   16
#define COLLISION_ITERS    3
#define ROLLING_FRICTION   0.46f
#define LINEAR_DRAG        0.14f
#define STOP_SPEED_SQ      (0.012f * 0.012f)
#define CUSHION_RESTIT     0.82f
#define JAW_RESTIT         0.72f
#define BALL_RESTIT        0.96f

/* Formasi 15 bola 8-Ball segitiga (Materi P11 Array 2D + P7 Nested Loop) */
static const int g_rackLayout[5][5] = {
    {  1,  0,  0,  0,  0 },
    {  2,  9,  0,  0,  0 },
    {  3,  8, 10,  0,  0 },
    {  4, 14,  7, 11,  0 },
    { 12,  6, 15, 13,  5 }
};

/* Formasi 9 bola 9-Ball wajik/diamond resmi WPA: 1 di apex, 9 tepat di tengah (Materi P11 Array 2D) */
static const int g_nineBallCounts[5] = { 1, 2, 3, 2, 1 };
static const int g_nineBallRack[5][3] = {
    { 1, 0, 0 },
    { 2, 3, 0 },
    { 4, 9, 5 },
    { 6, 7, 0 },
    { 8, 0, 0 }
};

/* Bangun 18 segmen dinding eksak: 6 cushion lurus + 12 pocket jaws miring persis table.glb */
static void BuildTableWalls(BilliardMatch *m) {
    const float W  = PLAY_HALF_W;   /* 1.270 */
    const float H  = PLAY_HALF_H;   /* 0.635 */
    const float cg = 0.110f;        /* Celah mulut lubang sudut (persis Blender!) */
    const float sg = 0.092f;        /* Celah mulut lubang tengah (persis Blender!) */
    const float jd = 0.072f;        /* Kedalaman dinding bibir lubang (pocket jaw) */

    const WallSegment segs[NUM_CUSHION_SEGS] = {
        /* 0..5: 6 Segmen Cushion Utama */
        { { -W + cg, -H }, { -sg,     -H } }, /* Top-Left cushion */
        { {  sg,     -H }, {  W - cg, -H } }, /* Top-Right cushion */
        { { -W + cg,  H }, { -sg,      H } }, /* Bot-Left cushion */
        { {  sg,      H }, {  W - cg,  H } }, /* Bot-Right cushion */
        { { -W, -H + cg }, { -W,  H - cg } }, /* Left cushion */
        { {  W, -H + cg }, {  W,  H - cg } }, /* Right cushion */

        /* 6..13: 8 Pocket Jaws Sudut (mengarahkan bola secara natural ke lubang sudut) */
        { { -W + cg, -H }, { -W + cg - jd * 0.72f, -H - jd * 0.72f } }, /* TL top jaw */
        { { -W, -H + cg }, { -W - jd * 0.72f, -H + cg - jd * 0.72f } }, /* TL left jaw */

        { {  W - cg, -H }, {  W - cg + jd * 0.72f, -H - jd * 0.72f } }, /* TR top jaw */
        { {  W, -H + cg }, {  W + jd * 0.72f, -H + cg - jd * 0.72f } }, /* TR right jaw */

        { { -W + cg,  H }, { -W + cg - jd * 0.72f,  H + jd * 0.72f } }, /* BL bot jaw */
        { { -W,  H - cg }, { -W - jd * 0.72f,  H - cg + jd * 0.72f } }, /* BL left jaw */

        { {  W - cg,  H }, {  W - cg + jd * 0.72f,  H + jd * 0.72f } }, /* BR bot jaw */
        { {  W,  H - cg }, {  W + jd * 0.72f,  H - cg + jd * 0.72f } }, /* BR right jaw */

        /* 14..17: 4 Pocket Jaws Lubang Tengah */
        { { -sg, -H }, { -sg + 0.016f, -H - jd } }, /* Top-Mid left jaw */
        { {  sg, -H }, {  sg - 0.016f, -H - jd } }, /* Top-Mid right jaw */
        { { -sg,  H }, { -sg + 0.016f,  H + jd } }, /* Bot-Mid left jaw */
        { {  sg,  H }, {  sg - 0.016f,  H + jd } }  /* Bot-Mid right jaw */
    };

    for (int i = 0; i < NUM_CUSHION_SEGS; i++) {
        m->walls[i] = segs[i];
    }
}

void ResetBilliardMatch(BilliardMatch *m, GameMode mode, RuleVariant rule,
                        const char *p1Name, const char *p2Name) {
    memset(m, 0, sizeof(*m));
    m->mode = mode;
    m->rule = rule;
    m->phase = PHASE_AIMING;
    m->currentPlayer = 0;

    if (p1Name != NULL && p1Name[0] != '\0') {
        snprintf(m->playerNames[0], sizeof(m->playerNames[0]), "%s", p1Name);
    } else {
        snprintf(m->playerNames[0], sizeof(m->playerNames[0]), "Player 1");
    }

    if (mode == MODE_VS_AI) {
        snprintf(m->playerNames[1], sizeof(m->playerNames[1]), "AI Opponent");
    } else if (mode == MODE_PRACTICE) {
        snprintf(m->playerNames[1], sizeof(m->playerNames[1]), "Practice");
    } else if (p2Name != NULL && p2Name[0] != '\0') {
        snprintf(m->playerNames[1], sizeof(m->playerNames[1]), "%s", p2Name);
    } else {
        snprintf(m->playerNames[1], sizeof(m->playerNames[1]), "Player 2");
    }

    m->playerGroup[0] = GROUP_NONE;
    m->playerGroup[1] = GROUP_NONE;
    m->firstHitBallId = -1;
    m->isBreakShot = true;
    m->aimAngle = 0.0f;
    m->powerPct = 0.0f;
    m->cueSpinX = 0.0f;
    m->cueSpinY = 0.0f;
    m->turnTimer = TURN_TIME_LIMIT;
    m->winner = -1;

    /* 6 posisi lubang persis koordinat 3D table.glb */
    const Pocket p[NUM_POCKETS] = {
        { -PLAY_HALF_W - 0.012f, -PLAY_HALF_H - 0.012f, 0.080f }, /* Top-Left  */
        {  0.0f,                 -PLAY_HALF_H - 0.052f, 0.076f }, /* Top-Mid   */
        {  PLAY_HALF_W + 0.012f, -PLAY_HALF_H - 0.012f, 0.080f }, /* Top-Right */
        { -PLAY_HALF_W - 0.012f,  PLAY_HALF_H + 0.012f, 0.080f }, /* Bot-Left  */
        {  0.0f,                  PLAY_HALF_H + 0.052f, 0.076f }, /* Bot-Mid   */
        {  PLAY_HALF_W + 0.012f,  PLAY_HALF_H + 0.012f, 0.080f }  /* Bot-Right */
    };
    for (int i = 0; i < NUM_POCKETS; i++) {
        m->pockets[i] = p[i];
    }

    BuildTableWalls(m);

    /* Orientasi awal: putar +90 deg X agar lingkaran nomor menghadap atas (+Y) */
    Quaternion upright = QuaternionFromAxisAngle((Vector3){ 1.0f, 0.0f, 0.0f }, 90.0f * DEG2RAD);

    /* Bola 0 (Cue Ball) di garis baulk */
    m->balls[0].id        = 0;
    m->balls[0].x         = -PLAY_HALF_W * 0.5f;
    m->balls[0].z         = 0.0f;
    m->balls[0].pocketIdx = -1;
    m->balls[0].dropY     = BALL_R;
    m->balls[0].dropVy    = 0.0f;
    m->balls[0].rot       = upright;
    m->balls[0].pocketed  = false;

    /* Default semua bola 1..15 nonaktif dulu sebelum disusun sesuai varian (8-Ball vs 9-Ball) */
    for (int id = 1; id < NUM_BALLS; id++) {
        m->balls[id].id        = id;
        m->balls[id].pocketed  = true;
        m->balls[id].pocketIdx = -1;
        m->balls[id].dropY     = -1.0f;
        m->balls[id].rot       = upright;
    }

    float rackX0 = PLAY_HALF_W * 0.44f;
    float dx = BALL_R * 1.738f;
    float dz = BALL_R * 2.008f;

    if (rule == RULE_9BALL) {
        /* 9-Ball Diamond Rack resmi WPA: Bola 1 di apex, Bola 9 di pusat wajik */
        for (int col = 0; col < 5; col++) {
            int cnt = g_nineBallCounts[col];
            for (int row = 0; row < cnt; row++) {
                int id = g_nineBallRack[col][row];
                if (id <= 0 || id >= NUM_BALLS) continue;
                m->balls[id].id        = id;
                m->balls[id].x         = rackX0 + col * dx;
                m->balls[id].z         = -(((cnt - 1) * 0.5f) - row) * dz;
                m->balls[id].pocketIdx = -1;
                m->balls[id].dropY     = BALL_R;
                m->balls[id].dropVy    = 0.0f;
                m->balls[id].rot       = upright;
                m->balls[id].pocketed  = false;
            }
        }
    } else {
        /* 8-Ball Triangle Rack (15 bola) */
        for (int col = 0; col < 5; col++) {
            for (int row = 0; row <= col; row++) {
                int id = g_rackLayout[col][row];
                if (id <= 0 || id >= NUM_BALLS) continue;
                m->balls[id].id        = id;
                m->balls[id].x         = rackX0 + col * dx;
                m->balls[id].z         = -((col * 0.5f) - row) * dz;
                m->balls[id].pocketIdx = -1;
                m->balls[id].dropY     = BALL_R;
                m->balls[id].dropVy    = 0.0f;
                m->balls[id].rot       = upright;
                m->balls[id].pocketed  = false;
            }
        }
    }

    if (mode == MODE_PRACTICE) {
        snprintf(m->statusMsg, sizeof(m->statusMsg), "Practice (%s) - Drag bola putih di belakang garis, atau tahan & tarik", m->playerNames[0]);
    } else {
        snprintf(m->statusMsg, sizeof(m->statusMsg), "%s Break! Drag bola putih (belakang garis) atau tahan & tarik mundur", m->playerNames[0]);
    }
}

bool AreAnyBallsMoving(const BilliardMatch *m) {
    for (int i = 0; i < NUM_BALLS; i++) {
        if (m->balls[i].pocketed) continue;
        float spSq = m->balls[i].vx * m->balls[i].vx + m->balls[i].vz * m->balls[i].vz;
        if (spSq > STOP_SPEED_SQ) return true;
    }
    return false;
}

bool IsSpotFreeForCue(const BilliardMatch *m, float x, float z) {
    if (x < -PLAY_HALF_W + BALL_R * 1.15f || x > PLAY_HALF_W - BALL_R * 1.15f) return false;
    if (z < -PLAY_HALF_H + BALL_R * 1.15f || z > PLAY_HALF_H - BALL_R * 1.15f) return false;

    float minDistSq = (BALL_R * 2.06f) * (BALL_R * 2.06f);
    for (int i = 1; i < NUM_BALLS; i++) {
        if (m->balls[i].pocketed) continue;
        float dx = x - m->balls[i].x;
        float dz = z - m->balls[i].z;
        if (dx * dx + dz * dz < minDistSq) return false;
    }
    return true;
}

/* Tumbukan presisi Circle vs Line Segment (untuk 6 cushion + 12 pocket jaws) */
static bool ResolveWallSegmentCollision(BilliardMatch *m, Ball *b, const WallSegment *seg, float restitution) {
    float abx = seg->b.x - seg->a.x;
    float abz = seg->b.y - seg->a.y;
    float abLenSq = abx * abx + abz * abz;
    if (abLenSq < 1e-8f) return false;

    float apx = b->x - seg->a.x;
    float apz = b->z - seg->a.y;
    float t = (apx * abx + apz * abz) / abLenSq;
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    float closestX = seg->a.x + abx * t;
    float closestZ = seg->a.y + abz * t;

    float dx = b->x - closestX;
    float dz = b->z - closestZ;
    float distSq = dx * dx + dz * dz;

    if (distSq >= BALL_R * BALL_R || distSq < 1e-10f) {
        return false;
    }

    float dist = sqrtf(distSq);
    float nx = dx / dist;
    float nz = dz / dist;

    /* Dorong bola tepat keluar dari dinding cushion (zero penetration!) */
    float pen = BALL_R - dist;
    b->x += nx * pen;
    b->z += nz * pen;

    /* Pantulkan komponen kecepatan yang menuju dinding */
    float vn = b->vx * nx + b->vz * nz;
    if (vn < 0.0f) {
        b->vx -= (1.0f + restitution) * vn * nx;
        b->vz -= (1.0f + restitution) * vn * nz;

        /* Side English (Left/Right Spin) mengubah sudut pantulan bola putih di cushion! */
        if (b->id == 0 && fabsf(b->spinSide) > 0.01f) {
            float tx = nz;
            float tz = -nx;
            float impactMag = fabsf(vn);
            float spinKick = b->spinSide * (0.42f + 0.16f * impactMag);
            b->vx += tx * spinKick;
            b->vz += tz * spinKick;
            b->spinSide *= 0.40f;
        }

        AudioPlayCushionHit(fabsf(vn));
        if (m->firstHitBallId != -1) {
            m->cushionHitAfterContact = true;
        }
        return true;
    }
    return false;
}

/* Resolusi tumbukan elastis 2D antar 2 bola via Pointer (Materi P13 Pointer) */
static void ResolveBallCollision(BilliardMatch *m, Ball *a, Ball *b) {
    float dx = b->x - a->x;
    float dz = b->z - a->z;
    float distSq = dx * dx + dz * dz;
    float minDist = BALL_R * 2.0f;

    if (distSq >= minDist * minDist || distSq < 1e-10f) {
        return;
    }

    /* Catat bola pertama yang disentuh bola putih dalam giliran ini */
    if (m->firstHitBallId == -1) {
        if (a->id == 0) m->firstHitBallId = b->id;
        else if (b->id == 0) m->firstHitBallId = a->id;
    }

    float dist = sqrtf(distSq);
    float nx = dx / dist;
    float nz = dz / dist;

    /* 1. Pisahkan overlap secara presisi (setengah ke tiap bola) */
    float overlap = 0.5f * (minDist - dist) + 0.00005f;
    a->x -= nx * overlap;
    a->z -= nz * overlap;
    b->x += nx * overlap;
    b->z += nz * overlap;

    /* 2. Impuls tumbukan elastis murni sepanjang vektor normal (Materi P3) */
    float rvx = b->vx - a->vx;
    float rvz = b->vz - a->vz;
    float velAlongNormal = rvx * nx + rvz * nz;

    if (velAlongNormal > 0.0f) return;

    float j = -(1.0f + BALL_RESTIT) * velAlongNormal * 0.5f;
    float ix = j * nx;
    float iz = j * nz;

    a->vx -= ix;
    a->vz -= iz;
    b->vx += ix;
    b->vz += iz;

    /* Efek Topspin (Follow/Maju) & Backspin (Draw/Mundur) bola putih setelah menumbuk bola target */
    Ball *cue = (a->id == 0) ? a : ((b->id == 0) ? b : NULL);
    if (cue != NULL && fabsf(cue->spinFollow) > 0.02f) {
        float kick = cue->spinFollow * 0.72f;
        cue->vx += cue->spinDirX * kick;
        cue->vz += cue->spinDirZ * kick;
        cue->spinFollow *= 0.18f;
    }

    AudioPlayBallHit(-velAlongNormal);
}

static void RollBallOrientation(Ball *b, float stepDx, float stepDz) {
    float dist = sqrtf(stepDx * stepDx + stepDz * stepDz);
    if (dist < 0.00001f) return;

    Vector3 axis = Vector3Normalize((Vector3){ stepDz, 0.0f, -stepDx });
    float angle = dist / BALL_R;
    Quaternion dq = QuaternionFromAxisAngle(axis, angle);
    b->rot = QuaternionNormalize(QuaternionMultiply(dq, b->rot));
}

void StepPocketDropAnimations(BilliardMatch *m, float dt) {
    if (dt > 0.033f) dt = 0.033f;

    for (int i = 0; i < NUM_BALLS; i++) {
        Ball *b = &m->balls[i];
        if (!b->pocketed || b->dropY <= -0.155f) continue;

        float prevX = b->x;
        float prevZ = b->z;

        /* Tarik melengkung mulus ke titik tengah kantong lubang + redam kecepatan horizontal */
        if (b->pocketIdx >= 0 && b->pocketIdx < NUM_POCKETS) {
            Pocket p = m->pockets[b->pocketIdx];
            float pull = 1.0f - expf(-11.0f * dt);
            b->x += b->vx * dt;
            b->z += b->vz * dt;
            b->vx *= expf(-8.5f * dt);
            b->vz *= expf(-8.5f * dt);

            b->x += (p.x - b->x) * pull;
            b->z += (p.z - b->z) * pull;

            /* Jaga bola tetap di dalam dinding silinder kantong lubang */
            float dx = b->x - p.x;
            float dz = b->z - p.z;
            float d  = sqrtf(dx * dx + dz * dz);
            float maxInner = p.radius - BALL_R * 0.55f;
            if (maxInner > 0.002f && d > maxInner) {
                b->x = p.x + (dx / d) * maxInner;
                b->z = p.z + (dz / d) * maxInner;
            }
        }

        /* Jatuh parabolik mengikuti percepatan gravitasi alami */
        b->dropVy -= 6.8f * dt;
        b->dropY  += b->dropVy * dt;
        if (b->dropY < -0.155f) {
            b->dropY  = -0.155f;
            b->dropVy = 0.0f;
            b->vx = 0.0f;
            b->vz = 0.0f;
        }

        /* Bola tetap menggelinding mulus saat meluncur jatuh ke kantong */
        RollBallOrientation(b, b->x - prevX, b->z - prevZ);
    }
}

void StepBilliardPhysics(BilliardMatch *m, float dt) {
    if (dt > 0.033f) dt = 0.033f;

    /* Animasi bola jatuh masuk ke dalam kantong lubang 3D */
    StepPocketDropAnimations(m, dt);

    float subDt = dt / (float)PHYSICS_SUBSTEPS;

    /* 16x Sub-stepping loop (Materi P5 Perulangan) -> anti-tunneling mutlak! */
    for (int step = 0; step < PHYSICS_SUBSTEPS; step++) {
        /* 1. Integrasi posisi, rotasi 3D, cek masuk lubang, dan gesekan kain felt */
        for (int i = 0; i < NUM_BALLS; i++) {
            Ball *b = &m->balls[i];
            if (b->pocketed) continue;

            float prevX = b->x;
            float prevZ = b->z;

            b->x += b->vx * subDt;
            b->z += b->vz * subDt;

            RollBallOrientation(b, b->x - prevX, b->z - prevZ);

            /* Cek apakah pusat bola sudah jatuh melewati bibir salah satu dari 6 lubang */
            bool fellIn = false;
            for (int p = 0; p < NUM_POCKETS; p++) {
                float pdx = b->x - m->pockets[p].x;
                float pdz = b->z - m->pockets[p].z;
                float captureR = m->pockets[p].radius * 0.96f;
                if (pdx * pdx + pdz * pdz < captureR * captureR) {
                    /* JANGAN teleport ke pusat lubang: biarkan meluncur & jatuh mulus dengan inersia! */
                    b->pocketed  = true;
                    b->pocketIdx = p;
                    b->vx       *= 0.42f;
                    b->vz       *= 0.42f;
                    b->dropY     = BALL_R;
                    b->dropVy    = -0.12f;
                    m->pottedThisTurn[b->id] = true;
                    AudioPlayPocketDrop();
                    if (b->id == 0) {
                        m->cueScratchedThisTurn = true;
                    }
                    fellIn = true;
                    break;
                }
            }
            if (fellIn) continue;

            /* Gesekan kain felt halus */
            float speed = sqrtf(b->vx * b->vx + b->vz * b->vz);
            if (b->id == 0 && (fabsf(b->spinFollow) > 0.005f || fabsf(b->spinSide) > 0.005f)) {
                /* Peluruhan spin alami + sedikit efek swerve halus saat menggelinding */
                if (speed > 0.08f && fabsf(b->spinSide) > 0.02f) {
                    float dirX = b->vx / speed;
                    float dirZ = b->vz / speed;
                    float rightX = -dirZ;
                    float rightZ =  dirX;
                    float swerve = b->spinSide * 0.085f * subDt;
                    b->vx += rightX * swerve;
                    b->vz += rightZ * swerve;
                }
                float spinDecay = expf(-1.15f * subDt);
                b->spinFollow *= spinDecay;
                b->spinSide   *= spinDecay;
            }
            if (speed > 0.0001f) {
                float decel = (ROLLING_FRICTION + LINEAR_DRAG * speed) * subDt;
                float newSpeed = speed - decel;
                if (newSpeed <= 0.011f) {
                    b->vx = 0.0f;
                    b->vz = 0.0f;
                    b->spinFollow = 0.0f;
                    b->spinSide   = 0.0f;
                } else {
                    float ratio = newSpeed / speed;
                    b->vx *= ratio;
                    b->vz *= ratio;
                }
            }
        }

        /* 2. Multi-pass Collision Relaxation: Ball-vs-Ball (Nested Loop P7) + Ball-vs-18-Walls */
        for (int iter = 0; iter < COLLISION_ITERS; iter++) {
            /* Pasangan bola (Perulangan Bersarang P7 + Pointer P13) */
            for (int i = 0; i < NUM_BALLS; i++) {
                if (m->balls[i].pocketed) continue;
                for (int j = i + 1; j < NUM_BALLS; j++) {
                    if (m->balls[j].pocketed) continue;
                    ResolveBallCollision(m, &m->balls[i], &m->balls[j]);
                }
            }

            /* Dinding 6 cushion + 12 pocket jaws (zero wall penetration!) */
            for (int i = 0; i < NUM_BALLS; i++) {
                Ball *b = &m->balls[i];
                if (b->pocketed) continue;
                for (int w = 0; w < NUM_CUSHION_SEGS; w++) {
                    float rest = (w < 6) ? CUSHION_RESTIT : JAW_RESTIT;
                    ResolveWallSegmentCollision(m, b, &m->walls[w], rest);
                }
            }
        }
    }
}

/* ============================================================================
 * REKURSI (Materi P9): Swept-Circle Raycast Eksak terhadap 18 Dinding & 15 Bola
 * ============================================================================ */
static bool SweptCircleVsSegment(Vector2 start, Vector2 dir, float radius,
                                 const WallSegment *seg, float *outT, Vector2 *outNormal) {
    Vector2 ab = { seg->b.x - seg->a.x, seg->b.y - seg->a.y };
    float len = sqrtf(ab.x * ab.x + ab.y * ab.y);
    if (len < 1e-6f) return false;

    Vector2 tang = { ab.x / len, ab.y / len };
    Vector2 norm = { -tang.y, tang.x };

    /* Pastikan normal menghadap ke sisi bola (start) */
    float side = (start.x - seg->a.x) * norm.x + (start.y - seg->a.y) * norm.y;
    if (side < 0.0f) {
        norm.x = -norm.x;
        norm.y = -norm.y;
        side = -side;
    }

    float bestT = 1e9f;
    Vector2 bestN = norm;
    bool hit = false;

    /* 1. Cek sisi paralel segmen pada jarak +radius */
    float denom = dir.x * norm.x + dir.y * norm.y;
    if (denom < -1e-6f) {
        float t = (radius - side) / denom;
        if (t > 0.0005f) {
            float hx = start.x + dir.x * t;
            float hz = start.y + dir.y * t;
            float proj = (hx - seg->a.x) * tang.x + (hz - seg->a.y) * tang.y;
            if (proj >= 0.0f && proj <= len) {
                bestT = t;
                bestN = norm;
                hit = true;
            }
        }
    }

    /* 2. Cek ujung segmen (circle vs point radius = BALL_R) untuk sudut pocket jaws */
    Vector2 endpoints[2] = { seg->a, seg->b };
    for (int e = 0; e < 2; e++) {
        float ocx = start.x - endpoints[e].x;
        float ocz = start.y - endpoints[e].y;
        float b = ocx * dir.x + ocz * dir.y;
        float c = ocx * ocx + ocz * ocz - radius * radius;
        float disc = b * b - c;
        if (disc >= 0.0f) {
            float t = -b - sqrtf(disc);
            if (t > 0.0005f && t < bestT) {
                float hx = start.x + dir.x * t;
                float hz = start.y + dir.y * t;
                Vector2 en = { hx - endpoints[e].x, hz - endpoints[e].y };
                float el = sqrtf(en.x * en.x + en.y * en.y);
                if (el > 1e-6f) {
                    bestT = t;
                    bestN = (Vector2){ en.x / el, en.y / el };
                    hit = true;
                }
            }
        }
    }

    if (hit) {
        *outT = bestT;
        *outNormal = bestN;
    }
    return hit;
}

static void TraceAimRecursive(const BilliardMatch *m, Vector2 start, Vector2 dir,
                              int bouncesLeft, int ignoreWallIdx, AimPrediction *out) {
    if (bouncesLeft < 0 || out->segmentCount >= MAX_AIM_SEGMENTS) {
        return; /* Base case rekursi */
    }

    float bestT = 4.0f;
    Vector2 bestWallNormal = { 0.0f, 1.0f };
    int hitWallIdx = -1;
    bool hitPocket = false;
    int hitBallIdx = -1;

    /* 1. Swept-circle terhadap 18 dinding cushion & jaws yang SAMA PERSIS dengan fisika */
    for (int w = 0; w < NUM_CUSHION_SEGS; w++) {
        if (w == ignoreWallIdx) continue;
        float t = 0.0f;
        Vector2 n = { 0 };
        if (SweptCircleVsSegment(start, dir, BALL_R, &m->walls[w], &t, &n)) {
            if (t < bestT) {
                bestT = t;
                bestWallNormal = n;
                hitWallIdx = w;
            }
        }
    }

    /* 2. Cek apakah garis masuk langsung ke salah satu dari 6 lubang */
    for (int p = 0; p < NUM_POCKETS; p++) {
        float ocx = start.x - m->pockets[p].x;
        float ocz = start.y - m->pockets[p].z;
        float r = m->pockets[p].radius * 0.90f;
        float b = ocx * dir.x + ocz * dir.y;
        float c = ocx * ocx + ocz * ocz - r * r;
        float disc = b * b - c;
        if (disc >= 0.0f) {
            float t = -b - sqrtf(disc);
            if (t > 0.0005f && t < bestT) {
                bestT = t;
                hitPocket = true;
                hitWallIdx = -1;
            }
        }
    }

    /* 3. Swept-circle terhadap 15 bola aktif (radius = 2 * BALL_R) */
    float hitRadius = BALL_R * 2.0f;
    for (int i = 1; i < NUM_BALLS; i++) {
        if (m->balls[i].pocketed) continue;
        float ocx = start.x - m->balls[i].x;
        float ocz = start.y - m->balls[i].z;

        float b = ocx * dir.x + ocz * dir.y;
        float c = ocx * ocx + ocz * ocz - hitRadius * hitRadius;
        float disc = b * b - c;

        if (disc >= 0.0f) {
            float t = -b - sqrtf(disc);
            if (t > 0.0005f && t < bestT) {
                bestT = t;
                hitBallIdx = i;
                hitWallIdx = -1;
                hitPocket = false;
            }
        }
    }

    Vector2 hitPoint = { start.x + dir.x * bestT, start.y + dir.y * bestT };
    out->segments[out->segmentCount].start = start;
    out->segments[out->segmentCount].end   = hitPoint;
    out->segmentCount++;

    if (hitBallIdx != -1) {
        /* Kena bola target -> hitung ghost ball, arah bola target, & arah belokan bola putih (tangent) */
        out->hitBall = true;
        out->hitBallId = m->balls[hitBallIdx].id;
        out->ghostPos = hitPoint;
        out->targetStart = (Vector2){ m->balls[hitBallIdx].x, m->balls[hitBallIdx].z };

        Vector2 td = { out->targetStart.x - hitPoint.x, out->targetStart.y - hitPoint.y };
        float tdLen = sqrtf(td.x * td.x + td.y * td.y);
        if (tdLen > 1e-5f) {
            out->targetDir = (Vector2){ td.x / tdLen, td.y / tdLen };

            /* Arah belokan bola putih setelah tumbukan elastis = komponen tangensial terhadap normal tumbukan */
            float dot = dir.x * out->targetDir.x + dir.y * out->targetDir.y;
            Vector2 cueAfter = { dir.x - dot * out->targetDir.x, dir.y - dot * out->targetDir.y };
            float cLen = sqrtf(cueAfter.x * cueAfter.x + cueAfter.y * cueAfter.y);
            if (cLen > 0.12f) {
                out->cueDeflectDir = (Vector2){ cueAfter.x / cLen, cueAfter.y / cLen };
                out->hasCueDeflect = true;
            }
        }
        return;
    }

    if (hitPocket) {
        return; /* Masuk lubang, berhenti */
    }

    /* Kena dinding cushion -> pantulkan dengan RESTITUTION YANG SAMA PERSIS dengan fisika! */
    if (hitWallIdx != -1 && bouncesLeft > 0) {
        float rest = (hitWallIdx < 6) ? CUSHION_RESTIT : JAW_RESTIT;
        float dn = dir.x * bestWallNormal.x + dir.y * bestWallNormal.y;
        Vector2 nextDir = {
            dir.x - (1.0f + rest) * dn * bestWallNormal.x,
            dir.y - (1.0f + rest) * dn * bestWallNormal.y
        };
        float nl = sqrtf(nextDir.x * nextDir.x + nextDir.y * nextDir.y);
        if (nl > 1e-5f) {
            nextDir.x /= nl;
            nextDir.y /= nl;
            Vector2 nextStart = { hitPoint.x + bestWallNormal.x * 0.0002f,
                                  hitPoint.y + bestWallNormal.y * 0.0002f };
            TraceAimRecursive(m, nextStart, nextDir, bouncesLeft - 1, hitWallIdx, out);
        }
    }
}

void ComputeAimPrediction(const BilliardMatch *m, float angle, int maxBounces, AimPrediction *out) {
    memset(out, 0, sizeof(*out));
    out->hitBallId = -1;
    if (m->balls[0].pocketed) return;

    Vector2 start = { m->balls[0].x, m->balls[0].z };
    Vector2 dir   = { cosf(angle), sinf(angle) };
    TraceAimRecursive(m, start, dir, maxBounces, -1, out);
}
