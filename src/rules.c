#include "audio_mgr.h"
#include "billiard_game.h"
#include "screens.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MIN_SHOT_SPEED 0.70f
#define MAX_SHOT_SPEED 4.85f

static BallGroup GetBallGroup(int ballId) {
    if (ballId >= 1 && ballId <= 7)  return GROUP_SOLID;
    if (ballId >= 9 && ballId <= 15) return GROUP_STRIPE;
    return GROUP_NONE;
}

static const char *GroupName(BallGroup g) {
    if (g == GROUP_SOLID)  return "Solids (1-7)";
    if (g == GROUP_STRIPE) return "Stripes (9-15)";
    return "Open Table";
}

static const char *PlayerLabel(const BilliardMatch *m, int idx) {
    if (idx < 0 || idx > 1) return "Player";
    if (m->playerNames[idx][0] != '\0') return m->playerNames[idx];
    if (idx == 0) return "Player 1";
    if (m->mode == MODE_VS_AI) return "AI Opponent";
    return "Player 2";
}

int CountRemainingGroupBalls(const BilliardMatch *m, BallGroup grp) {
    int count = 0;
    for (int i = 1; i < NUM_BALLS; i++) {
        if (i == 8) continue;
        if (!m->balls[i].pocketed && GetBallGroup(i) == grp) {
            count++;
        }
    }
    return count;
}

/* Linear Search mencari bola bernomor terkecil yang aktif di meja (untuk aturan 9-Ball, P15) */
int GetLowestRemainingBallId(const BilliardMatch *m) {
    int maxId = (m->rule == RULE_9BALL) ? 9 : 15;
    for (int i = 1; i <= maxId; i++) {
        if (!m->balls[i].pocketed) {
            return i;
        }
    }
    return -1;
}

/* Cek target legal saat membidik (sebelum pukulan dilepas) */
bool IsBallLegalTargetForCurrentPlayer(const BilliardMatch *m, int ballId) {
    if (ballId <= 0 || ballId >= NUM_BALLS) return false;
    if (m->mode == MODE_PRACTICE) return true;

    if (m->rule == RULE_9BALL) {
        /* 9-Ball resmi: wajib mengenai bola bernomor terkecil (termasuk saat Break wajib Bola 1) */
        return (ballId == GetLowestRemainingBallId(m));
    }

    if (m->isBreakShot) return true;

    BallGroup grp = m->playerGroup[m->currentPlayer];
    if (grp == GROUP_NONE) {
        return (ballId != 8);
    }

    int remOwn = CountRemainingGroupBalls(m, grp);
    if (remOwn > 0) {
        return (GetBallGroup(ballId) == grp);
    }
    return (ballId == 8);
}

/* Cek legalitas kontak pertama 8-Ball memakai snapshot SEBELUM pukulan */
static bool IsEightBallFirstHitLegal(int firstHitId, BallGroup groupBefore,
                                     int remOwnBefore, bool wasBreak) {
    if (firstHitId <= 0 || firstHitId >= NUM_BALLS) return false;
    if (wasBreak) return true;

    if (groupBefore == GROUP_NONE) {
        return (firstHitId != 8);
    }
    if (remOwnBefore > 0) {
        return (GetBallGroup(firstHitId) == groupBefore);
    }
    return (firstHitId == 8);
}

void TriggerCueStrike(BilliardMatch *m) {
    if (m->phase != PHASE_AIMING || m->balls[0].pocketed) return;
    if (m->powerPct < 5.0f) return;

    m->phase = PHASE_STRIKE_ANIM;
    m->strikeAnimT = 0.0f;
    m->strikePullback = 0.035f + (m->powerPct / 100.0f) * 0.28f;
}

void ExecuteCueImpulse(BilliardMatch *m) {
    /* Snapshot status target SEBELUM bola bergerak! */
    BallGroup curGrp = m->playerGroup[m->currentPlayer];
    m->remOwnBeforeShot     = (curGrp != GROUP_NONE) ? CountRemainingGroupBalls(m, curGrp) : -1;
    m->lowestBallBeforeShot = GetLowestRemainingBallId(m);

    /* Reset pelacak kejadian giliran ini */
    m->firstHitBallId = -1;
    m->cushionHitAfterContact = false;
    m->cueScratchedThisTurn = false;
    m->lastTurnWasFoul = false;
    memset(m->pottedThisTurn, 0, sizeof(m->pottedThisTurn));

    float norm = m->powerPct / 100.0f;
    if (norm < 0.05f) norm = 0.05f;
    if (norm > 1.0f)  norm = 1.0f;

    float speed = MIN_SHOT_SPEED + (MAX_SHOT_SPEED - MIN_SHOT_SPEED) * powf(norm, 1.15f);
    float dirX = cosf(m->aimAngle);
    float dirZ = sinf(m->aimAngle);
    m->balls[0].vx = dirX * speed;
    m->balls[0].vz = dirZ * speed;

    /* Terapkan titik pukul (Cue Ball Spin: Topspin/Backspin + Left/Right English) */
    m->balls[0].spinFollow = m->cueSpinY * speed * 0.85f;
    m->balls[0].spinSide   = m->cueSpinX * speed * 0.70f;
    m->balls[0].spinDirX   = dirX;
    m->balls[0].spinDirZ   = dirZ;

    AudioPlayCueHit(norm);

    m->shotsTaken[m->currentPlayer]++;
    m->powerPct = 0.0f;
    m->cueSpinX = 0.0f;
    m->cueSpinY = 0.0f;
    m->phase = PHASE_MOVING;
}

static void RecordWinnerToLeaderboard(BilliardMatch *m, AppState *app) {
    if (m->recordedToLeaderboard || m->winner < 0) return;

    const char *baseMode = (m->mode == MODE_VS_AI) ? "VS AI"
                         : (m->mode == MODE_PRACTICE) ? "Practice"
                                                      : "VS Player";
    char modeStr[16];
    snprintf(modeStr, sizeof(modeStr), "%s %s", baseMode, (m->rule == RULE_9BALL) ? "9B" : "8B");

    int w = m->winner;
    int shots = m->shotsTaken[w] > 0 ? m->shotsTaken[w] : 1;
    int finalScore = m->score[w] + (300 - shots * 12);
    if (finalScore < 100) finalScore = 100;

    AddLeaderboardRecord(&app->leaderboard, PlayerLabel(m, w), modeStr, finalScore, shots, true);
    m->recordedToLeaderboard = true;
}

static void RestoreCueBallToSafeSpot(BilliardMatch *m) {
    m->balls[0].pocketed   = false;
    m->balls[0].pocketIdx  = -1;
    m->balls[0].vx         = 0.0f;
    m->balls[0].vz         = 0.0f;
    m->balls[0].dropY      = BALL_R;
    m->balls[0].dropVy     = 0.0f;
    m->balls[0].spinFollow = 0.0f;
    m->balls[0].spinSide   = 0.0f;

    float x = -PLAY_HALF_W * 0.5f;
    float z = 0.0f;
    for (int k = 0; k < 14 && !IsSpotFreeForCue(m, x, z); k++) {
        z = (k % 2 == 0 ? 1.0f : -1.0f) * (k * 0.055f);
    }
    m->balls[0].x = x;
    m->balls[0].z = z;
}

static void RespotBallToFootSpot(BilliardMatch *m, int ballId) {
    if (ballId <= 0 || ballId >= NUM_BALLS) return;
    m->balls[ballId].pocketed   = false;
    m->balls[ballId].pocketIdx  = -1;
    m->balls[ballId].vx         = 0.0f;
    m->balls[ballId].vz         = 0.0f;
    m->balls[ballId].dropY      = BALL_R;
    m->balls[ballId].dropVy     = 0.0f;
    m->balls[ballId].spinFollow = 0.0f;
    m->balls[ballId].spinSide   = 0.0f;

    float x = PLAY_HALF_W * 0.44f;
    float z = 0.0f;
    for (int k = 0; k < 16; k++) {
        float tryX = x + (k * 0.045f);
        if (tryX > PLAY_HALF_W - BALL_R * 1.5f) tryX = x - (k * 0.045f);
        if (IsSpotFreeForCue(m, tryX, z)) {
            x = tryX;
            break;
        }
    }
    m->balls[ballId].x = x;
    m->balls[ballId].z = z;
}

static bool IsPathBlocked(const BilliardMatch *m, float x0, float z0, float x1, float z1, int ignoreId) {
    float dx = x1 - x0;
    float dz = z1 - z0;
    float lenSq = dx * dx + dz * dz;
    if (lenSq < 0.0001f) return false;

    float blockR = BALL_R * 2.02f;
    for (int i = 1; i < NUM_BALLS; i++) {
        if (i == ignoreId || m->balls[i].pocketed) continue;
        float t = ((m->balls[i].x - x0) * dx + (m->balls[i].z - z0) * dz) / lenSq;
        if (t <= 0.02f || t >= 0.98f) continue;
        float px = x0 + dx * t;
        float pz = z0 + dz * t;
        float ddx = m->balls[i].x - px;
        float ddz = m->balls[i].z - pz;
        if (ddx * ddx + ddz * ddz < blockR * blockR) {
            return true;
        }
    }
    return false;
}

/* AI menempatkan bola putih secara strategis saat mendapat Ball-in-Hand */
static void PlaceCueBallForAI(BilliardMatch *m) {
    m->balls[0].pocketed   = false;
    m->balls[0].pocketIdx  = -1;
    m->balls[0].vx         = 0.0f;
    m->balls[0].vz         = 0.0f;
    m->balls[0].dropY      = BALL_R;
    m->balls[0].dropVy     = 0.0f;
    m->balls[0].spinFollow = 0.0f;
    m->balls[0].spinSide   = 0.0f;

    for (int i = 1; i < NUM_BALLS; i++) {
        if (m->balls[i].pocketed || !IsBallLegalTargetForCurrentPlayer(m, i)) continue;
        for (int p = 0; p < NUM_POCKETS; p++) {
            float dx = m->pockets[p].x - m->balls[i].x;
            float dz = m->pockets[p].z - m->balls[i].z;
            float len = sqrtf(dx * dx + dz * dz);
            if (len < 0.01f) continue;
            float nx = dx / len;
            float nz = dz / len;

            float cx = m->balls[i].x - nx * 0.36f;
            float cz = m->balls[i].z - nz * 0.36f;
            if (IsSpotFreeForCue(m, cx, cz) &&
                !IsPathBlocked(m, cx, cz, m->balls[i].x, m->balls[i].z, i) &&
                !IsPathBlocked(m, m->balls[i].x, m->balls[i].z, m->pockets[p].x, m->pockets[p].z, i)) {
                m->balls[0].x = cx;
                m->balls[0].z = cz;
                return;
            }
        }
    }

    RestoreCueBallToSafeSpot(m);
}

static void HandOverFoulTurn(BilliardMatch *m, int opp, const char *foulReason) {
    m->lastTurnWasFoul = true;
    AudioPlayFoul();
    m->currentPlayer = opp;
    m->turnTimer = TURN_TIME_LIMIT;
    m->aiPlanned = false;
    m->aiThinkTimer = 0.0f;

    if (m->mode == MODE_VS_AI && m->currentPlayer == 1) {
        PlaceCueBallForAI(m);
        m->phase = PHASE_AIMING;
        snprintf(m->statusMsg, sizeof(m->statusMsg),
                 "FOUL: %s! AI mendapat Ball in Hand", foulReason);
    } else {
        if (m->cueScratchedThisTurn || m->balls[0].pocketed) {
            RestoreCueBallToSafeSpot(m);
        }
        m->phase = PHASE_BALL_IN_HAND;
        snprintf(m->statusMsg, sizeof(m->statusMsg),
                 "FOUL: %s! Ball in Hand (%s)", foulReason, PlayerLabel(m, opp));
    }
}

/* ============================================================================
 * EVALUASI PRACTICE MODE (8-Ball & 9-Ball)
 * ============================================================================ */
static void EvaluatePracticeTurn(BilliardMatch *m, AppState *app, int pottedAny) {
    m->isBreakShot = false;
    m->score[0] += pottedAny * 100;

    int maxBall = (m->rule == RULE_9BALL) ? 9 : 15;
    int totalLeft = 0;
    for (int i = 1; i <= maxBall; i++) {
        if (!m->balls[i].pocketed) totalLeft++;
    }

    if (totalLeft == 0) {
        m->winner = 0;
        m->phase = PHASE_GAME_OVER;
        AudioPlayWin();
        snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                 "Semua %d bola berhasil dibersihkan dalam %d pukulan!", maxBall, m->shotsTaken[0]);
        RecordWinnerToLeaderboard(m, app);
        return;
    }

    if (m->cueScratchedThisTurn) {
        m->lastTurnWasFoul = true;
        AudioPlayFoul();
        RestoreCueBallToSafeSpot(m);
        m->phase = PHASE_BALL_IN_HAND;
        snprintf(m->statusMsg, sizeof(m->statusMsg),
                 "FOUL (Scratch)! Klik meja untuk menaruh bola putih");
    } else {
        m->phase = PHASE_AIMING;
        snprintf(m->statusMsg, sizeof(m->statusMsg),
                 "Practice - Sisa %d bola | Pukulan: %d | [R] Re-rack",
                 totalLeft, m->shotsTaken[0]);
    }
}

/* ============================================================================
 * EVALUASI 9-BALL POOL (Aturan Resmi WPA Nine-Ball)
 * ============================================================================ */
static void EvaluateNineBallTurn(BilliardMatch *m, AppState *app, int pottedAny) {
    int p = m->currentPlayer;
    int opp = 1 - p;
    int lowestBefore = m->lowestBallBeforeShot;
    bool wasBreak = m->isBreakShot;
    bool pottedNine = m->pottedThisTurn[9];

    /* 1. Cek semua kondisi FOUL resmi WPA 9-Ball */
    bool isFoul = false;
    const char *foulReason = "";

    if (m->cueScratchedThisTurn) {
        isFoul = true;
        foulReason = "Scratch (bola putih masuk)";
    } else if (m->firstHitBallId == -1) {
        isFoul = true;
        foulReason = "Tidak menyentuh bola apa pun";
    } else if (m->firstHitBallId != lowestBefore) {
        isFoul = true;
        foulReason = "Kontak pertama bukan bola bernomor terkecil";
    } else if (pottedAny == 0 && !m->cushionHitAfterContact) {
        isFoul = true;
        foulReason = "Tidak ada bola masuk / sentuh cushion";
    }

    m->isBreakShot = false;
    m->turnTimer = TURN_TIME_LIMIT;

    /* 2. Aturan Resmi WPA: 3 Foul Berturut-turut -> Langsung Kalah Rack! */
    if (isFoul) {
        m->consecutiveFouls[p]++;
        if (m->consecutiveFouls[p] >= 3) {
            m->winner = opp;
            m->phase = PHASE_GAME_OVER;
            AudioPlayFoul();
            snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                     "%s kalah karena 3 foul berturut-turut!", PlayerLabel(m, p));
            RecordWinnerToLeaderboard(m, app);
            return;
        }
    } else {
        m->consecutiveFouls[p] = 0;
    }

    /* 3. Cek Bola 9 Masuk */
    if (pottedNine) {
        if (!isFoul) {
            /* Legal 9-Ball Win (termasuk Golden Break & Combo/Carom Shot!) */
            m->winner = p;
            m->score[p] += pottedAny * 100 + 300;
            m->phase = PHASE_GAME_OVER;
            AudioPlayWin();
            if (wasBreak) {
                snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                         "GOLDEN BREAK! %s memasukkan Bola 9 saat break!", PlayerLabel(m, p));
            } else if (lowestBefore != 9) {
                snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                         "COMBO WIN! %s memasukkan Bola 9 secara legal!", PlayerLabel(m, p));
            } else {
                snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                         "%s memasukkan Bola 9 secara legal!", PlayerLabel(m, p));
            }
            RecordWinnerToLeaderboard(m, app);
            return;
        } else {
            /* WPA 9-Ball: Bola 9 masuk saat foul -> di-respot ke foot spot, bukan langsung kalah */
            RespotBallToFootSpot(m, 9);
        }
    }

    /* 4. Hasil Giliran (Foul -> Ball-in-Hand | Legal Pot -> Lanjut | Miss -> Ganti) */
    if (isFoul) {
        HandOverFoulTurn(m, opp, foulReason);
        return;
    }

    m->score[p] += pottedAny * 100;
    if (pottedAny > 0) {
        m->phase = PHASE_AIMING;
        m->aiPlanned = false;
        m->aiThinkTimer = 0.0f;
        snprintf(m->statusMsg, sizeof(m->statusMsg),
                 "Masuk! %s lanjut giliran (Target #%d)",
                 PlayerLabel(m, p), GetLowestRemainingBallId(m));
    } else {
        m->currentPlayer = opp;
        m->phase = PHASE_AIMING;
        m->aiPlanned = false;
        m->aiThinkTimer = 0.0f;
        snprintf(m->statusMsg, sizeof(m->statusMsg),
                 "Giliran %s (Target #%d)",
                 PlayerLabel(m, opp), GetLowestRemainingBallId(m));
    }
}

/* ============================================================================
 * EVALUASI 8-BALL CLASSIC
 * ============================================================================ */
static void EvaluateEightBallTurn(BilliardMatch *m, AppState *app, int pottedAny) {
    int p = m->currentPlayer;
    int opp = 1 - p;

    BallGroup groupBefore = m->playerGroup[p];
    int remOwnBefore = m->remOwnBeforeShot;
    bool wasBreak = m->isBreakShot;

    int pottedSolids  = 0;
    int pottedStripes = 0;
    bool pottedEight  = m->pottedThisTurn[8];

    for (int i = 1; i < NUM_BALLS; i++) {
        if (!m->pottedThisTurn[i]) continue;
        if (i >= 1 && i <= 7)       pottedSolids++;
        else if (i >= 9 && i <= 15) pottedStripes++;
    }

    /* 1. Evaluasi SEMUA kondisi FOUL memakai kondisi SEBELUM pukulan */
    bool isFoul = false;
    const char *foulReason = "";

    if (m->cueScratchedThisTurn) {
        isFoul = true;
        foulReason = "Scratch (bola putih masuk)";
    } else if (m->firstHitBallId == -1) {
        isFoul = true;
        foulReason = "Tidak menyentuh bola apa pun";
    } else if (!IsEightBallFirstHitLegal(m->firstHitBallId, groupBefore, remOwnBefore, wasBreak)) {
        isFoul = true;
        if (groupBefore == GROUP_NONE && m->firstHitBallId == 8) {
            foulReason = "Tidak boleh pukul Bola 8 di Open Table";
        } else if (groupBefore != GROUP_NONE && remOwnBefore == 0) {
            foulReason = "Wajib membidik Bola 8";
        } else if (m->firstHitBallId == 8) {
            foulReason = "Kontak pertama mengenai Bola 8";
        } else {
            foulReason = "Kontak pertama mengenai bola lawan";
        }
    } else if (!wasBreak && pottedAny == 0 && !m->cushionHitAfterContact) {
        isFoul = true;
        foulReason = "Tidak ada bola masuk / sentuh cushion";
    }

    /* 2. Cek Bola 8 Masuk */
    if (pottedEight) {
        if (wasBreak && !m->cueScratchedThisTurn) {
            RespotBallToFootSpot(m, 8);
            pottedEight = false;
        } else {
            bool legalEightWin = (groupBefore != GROUP_NONE) && (remOwnBefore == 0) && !isFoul;
            if (legalEightWin) {
                m->winner = p;
                m->score[p] += 300;
                AudioPlayWin();
                snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                         "%s memasukkan Bola 8 secara legal!", PlayerLabel(m, p));
            } else {
                m->winner = opp;
                AudioPlayFoul();
                if (remOwnBefore > 0) {
                    snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                             "%s kalah (Bola 8 masuk sebelum grup selesai)!", PlayerLabel(m, p));
                } else {
                    snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                             "%s kalah (Bola 8 masuk disertai foul)!", PlayerLabel(m, p));
                }
            }
            m->phase = PHASE_GAME_OVER;
            RecordWinnerToLeaderboard(m, app);
            return;
        }
    }

    /* 3. Penguncian Grup Solid / Stripe */
    bool justAssignedGroup = false;
    int pottedNonEight = pottedSolids + pottedStripes;

    if (!isFoul && groupBefore == GROUP_NONE && pottedNonEight > 0) {
        BallGroup chosen = GROUP_NONE;
        if (wasBreak) {
            if (pottedSolids > 0 && pottedStripes == 0)      chosen = GROUP_SOLID;
            else if (pottedStripes > 0 && pottedSolids == 0) chosen = GROUP_STRIPE;
        } else {
            BallGroup firstHitGrp = GetBallGroup(m->firstHitBallId);
            if (firstHitGrp == GROUP_SOLID && pottedSolids > 0)       chosen = GROUP_SOLID;
            else if (firstHitGrp == GROUP_STRIPE && pottedStripes > 0) chosen = GROUP_STRIPE;
            else if (pottedSolids > 0 && pottedStripes == 0)           chosen = GROUP_SOLID;
            else if (pottedStripes > 0 && pottedSolids == 0)           chosen = GROUP_STRIPE;
            else chosen = (pottedSolids >= pottedStripes) ? GROUP_SOLID : GROUP_STRIPE;
        }

        if (chosen != GROUP_NONE) {
            m->playerGroup[p]   = chosen;
            m->playerGroup[opp] = (chosen == GROUP_SOLID) ? GROUP_STRIPE : GROUP_SOLID;
            justAssignedGroup   = true;
        }
    }

    m->isBreakShot = false;
    m->turnTimer = TURN_TIME_LIMIT;

    int pottedOwn = 0;
    if (m->playerGroup[p] == GROUP_SOLID)       pottedOwn = pottedSolids;
    else if (m->playerGroup[p] == GROUP_STRIPE) pottedOwn = pottedStripes;
    else                                        pottedOwn = pottedNonEight;

    /* 4. Hasil Giliran */
    if (isFoul) {
        HandOverFoulTurn(m, opp, foulReason);
        return;
    }

    m->score[p] += pottedOwn * 100;
    if (pottedOwn > 0) {
        m->phase = PHASE_AIMING;
        m->aiPlanned = false;
        m->aiThinkTimer = 0.0f;
        int remNow = (m->playerGroup[p] != GROUP_NONE) ? CountRemainingGroupBalls(m, m->playerGroup[p]) : -1;

        if (justAssignedGroup) {
            snprintf(m->statusMsg, sizeof(m->statusMsg),
                     "%s dapat %s! Lanjut giliran", PlayerLabel(m, p), GroupName(m->playerGroup[p]));
        } else if (remNow == 0) {
            snprintf(m->statusMsg, sizeof(m->statusMsg),
                     "Semua bola habis! %s sekarang bidik Bola 8!", PlayerLabel(m, p));
        } else if (wasBreak) {
            snprintf(m->statusMsg, sizeof(m->statusMsg),
                     "Break masuk! Meja masih Open Table - %s lanjut giliran", PlayerLabel(m, p));
        } else {
            snprintf(m->statusMsg, sizeof(m->statusMsg),
                     "Masuk! %s lanjut giliran (%s)", PlayerLabel(m, p), GroupName(m->playerGroup[p]));
        }
    } else {
        m->currentPlayer = opp;
        m->phase = PHASE_AIMING;
        m->aiPlanned = false;
        m->aiThinkTimer = 0.0f;
        snprintf(m->statusMsg, sizeof(m->statusMsg),
                 "Giliran %s (%s)", PlayerLabel(m, opp), GroupName(m->playerGroup[opp]));
    }
}

void EvaluateTurnEnd(BilliardMatch *m, AppState *app) {
    int p = m->currentPlayer;
    int pottedAny = 0;
    for (int i = 1; i < NUM_BALLS; i++) {
        if (m->pottedThisTurn[i]) pottedAny++;
    }

    /* Catat statistik bola masuk per giliran ke Array 2D turnLog (Materi P11) */
    if (m->turnCount[p] < MAX_TURN_HISTORY) {
        m->turnLog[p][m->turnCount[p]] = pottedAny;
        m->turnCount[p]++;
    }

    if (m->mode == MODE_PRACTICE) {
        EvaluatePracticeTurn(m, app, pottedAny);
    } else if (m->rule == RULE_9BALL) {
        EvaluateNineBallTurn(m, app, pottedAny);
    } else {
        EvaluateEightBallTurn(m, app, pottedAny);
    }
}

void HandleTurnTimeout(BilliardMatch *m, AppState *app) {
    if (m->mode == MODE_PRACTICE || m->phase == PHASE_GAME_OVER) return;

    int p = m->currentPlayer;
    int opp = 1 - p;
    m->powerPct = 0.0f;

    if (m->rule == RULE_9BALL) {
        m->consecutiveFouls[p]++;
        if (m->consecutiveFouls[p] >= 3) {
            m->winner = opp;
            m->phase = PHASE_GAME_OVER;
            AudioPlayFoul();
            snprintf(m->gameOverReason, sizeof(m->gameOverReason),
                     "%s kalah karena 3 foul berturut-turut (timeout)!", PlayerLabel(m, p));
            RecordWinnerToLeaderboard(m, app);
            return;
        }
    }

    HandOverFoulTurn(m, opp, "Waktu habis");
}

/* ============================================================================
 * SIMPLE AI OPPONENT (Ghost-ball solver + fallback anti-foul, mendukung 8B & 9B)
 * ============================================================================ */
static void PlanAIShot(BilliardMatch *m) {
    float bestScore = -1e9f;
    float bestAngle = 0.0f;
    float bestPower = 68.0f;

    float cx = m->balls[0].x;
    float cz = m->balls[0].z;

    for (int i = 1; i < NUM_BALLS; i++) {
        if (m->balls[i].pocketed || !IsBallLegalTargetForCurrentPlayer(m, i)) continue;

        float bx = m->balls[i].x;
        float bz = m->balls[i].z;

        for (int p = 0; p < NUM_POCKETS; p++) {
            float ptx = m->pockets[p].x - bx;
            float ptz = m->pockets[p].z - bz;
            float distBP = sqrtf(ptx * ptx + ptz * ptz);
            if (distBP < 0.001f) continue;
            float dirBPx = ptx / distBP;
            float dirBPz = ptz / distBP;

            float gx = bx - dirBPx * (BALL_R * 2.0f);
            float gz = bz - dirBPz * (BALL_R * 2.0f);

            float cgx = gx - cx;
            float cgz = gz - cz;
            float distCG = sqrtf(cgx * cgx + cgz * cgz);
            if (distCG < 0.001f) continue;
            float dirCGx = cgx / distCG;
            float dirCGz = cgz / distCG;

            float alignment = dirCGx * dirBPx + dirCGz * dirBPz;
            if (alignment < 0.22f) continue;

            bool cueBlocked = IsPathBlocked(m, cx, cz, gx, gz, i);
            bool objBlocked = IsPathBlocked(m, bx, bz, m->pockets[p].x, m->pockets[p].z, i);

            float shotScore = alignment * 120.0f - (distCG + distBP) * 26.0f;
            if (cueBlocked) shotScore -= 240.0f;
            if (objBlocked) shotScore -= 110.0f;

            if (shotScore > bestScore) {
                bestScore = shotScore;
                bestAngle = atan2f(cgz, cgx);
                bestPower = 48.0f + (distCG + distBP) * 18.0f;
                if (bestPower > 88.0f) bestPower = 88.0f;
            }
        }
    }

    if (bestScore < -50.0f) {
        float bestFallbackDist = 1e9f;
        bool foundClear = false;
        for (int i = 1; i < NUM_BALLS; i++) {
            if (m->balls[i].pocketed || !IsBallLegalTargetForCurrentPlayer(m, i)) continue;
            bool blocked = IsPathBlocked(m, cx, cz, m->balls[i].x, m->balls[i].z, i);
            float d = hypotf(m->balls[i].x - cx, m->balls[i].z - cz);
            if ((!blocked && (!foundClear || d < bestFallbackDist)) ||
                (blocked && !foundClear && d < bestFallbackDist)) {
                foundClear = !blocked;
                bestFallbackDist = d;
                bestAngle = atan2f(m->balls[i].z - cz, m->balls[i].x - cx);
                bestPower = 62.0f;
            }
        }
    }

    float jitter = (((float)(rand() % 1001) / 500.0f) - 1.0f) * 0.026f;
    m->aiTargetAngle = bestAngle + jitter;
    m->aiTargetPower = bestPower;
    m->aiPlanned = true;
}

void UpdateSimpleAI(BilliardMatch *m, float dt) {
    if (m->mode != MODE_VS_AI || m->currentPlayer != 1 || m->phase != PHASE_AIMING) {
        return;
    }

    if (!m->aiPlanned) {
        PlanAIShot(m);
        m->aiThinkTimer = 0.0f;
    }

    m->aiThinkTimer += dt;

    float diff = m->aiTargetAngle - m->aimAngle;
    while (diff >  3.14159265f) diff -= 6.28318530f;
    while (diff < -3.14159265f) diff += 6.28318530f;
    m->aimAngle += diff * (dt * 7.0f > 1.0f ? 1.0f : dt * 7.0f);
    m->powerPct += (m->aiTargetPower - m->powerPct) * (dt * 6.0f > 1.0f ? 1.0f : dt * 6.0f);

    if (m->aiThinkTimer >= 1.05f) {
        m->aimAngle = m->aiTargetAngle;
        m->powerPct = m->aiTargetPower;
        TriggerCueStrike(m);
    }
}
