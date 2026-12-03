#ifndef BILLIARD_GAME_H
#define BILLIARD_GAME_H

#include "app_types.h"
#include "raylib.h"
#include <stdbool.h>

#define PLAY_HALF_W       1.27f
#define PLAY_HALF_H       0.635f
#define BALL_R            0.044f
#define NUM_BALLS         16
#define NUM_POCKETS       6
#define NUM_CUSHION_SEGS  18
#define MAX_AIM_SEGMENTS  6
#define MAX_TURN_HISTORY  64
#define TURN_TIME_LIMIT   30.0f

typedef enum {
    GROUP_NONE = 0,
    GROUP_SOLID,   /* Bola 1..7  */
    GROUP_STRIPE   /* Bola 9..15 */
} BallGroup;

typedef enum {
    PHASE_AIMING = 0,
    PHASE_STRIKE_ANIM,
    PHASE_MOVING,
    PHASE_BALL_IN_HAND,
    PHASE_GAME_OVER
} TurnPhase;

typedef struct {
    int        id;         /* 0 = Cue, 1..7 = Solid, 8 = Eight, 9..15 = Stripe */
    float      x;
    float      z;
    float      vx;
    float      vz;
    bool       pocketed;
    int        pocketIdx;  /* Indeks lubang 0..5 tempat bola masuk */
    float      dropY;      /* Ketinggian Y saat jatuh ke lubang cekung 3D */
    float      dropVy;     /* Kecepatan jatuh gravitasi sumbu Y */
    float      spinFollow; /* Topspin (+), Backspin (-) khusus bola putih */
    float      spinSide;   /* Side English: Kiri (-), Kanan (+) khusus bola putih */
    float      spinDirX;   /* Arah pukulan awal untuk gaya follow/draw */
    float      spinDirZ;
    Quaternion rot;        /* Orientasi 3D agar angka bola menggelinding realistis */
} Ball;

typedef struct {
    float x;
    float z;
    float radius;
} Pocket;

typedef struct {
    Vector2 a;
    Vector2 b;
} WallSegment;

typedef struct {
    Vector2 start;
    Vector2 end;
} AimSegment;

typedef struct {
    AimSegment segments[MAX_AIM_SEGMENTS];
    int        segmentCount;
    bool       hitBall;
    int        hitBallId;
    Vector2    ghostPos;
    Vector2    targetStart;
    Vector2    targetDir;
    Vector2    cueDeflectDir;
    bool       hasCueDeflect;
} AimPrediction;

typedef struct {
    GameMode    mode;
    RuleVariant rule;
    TurnPhase   phase;
    Ball        balls[NUM_BALLS];
    Pocket      pockets[NUM_POCKETS];
    WallSegment walls[NUM_CUSHION_SEGS];

    int        currentPlayer;             /* 0 = Player 1, 1 = Player 2 / AI */
    char       playerNames[2][MAX_NAME_LEN];
    BallGroup  playerGroup[2];
    int        consecutiveFouls[2];       /* Untuk aturan resmi 9-Ball: 3 foul berturut-turut = kalah */
    int        shotsTaken[2];
    int        score[2];
    int        turnLog[2][MAX_TURN_HISTORY]; /* Array 2D: jumlah bola masuk per giliran (P11) */
    int        turnCount[2];

    /* Pelacakan kejadian dalam satu pukulan */
    int        firstHitBallId;
    int        remOwnBeforeShot;
    int        lowestBallBeforeShot;      /* Target nomor terkecil sebelum pukulan (9-Ball) */
    bool       cushionHitAfterContact;
    bool       pottedThisTurn[NUM_BALLS];
    bool       cueScratchedThisTurn;
    bool       isBreakShot;
    bool       lastTurnWasFoul;

    /* Kontrol bidik, titik pukul (spin) & animasi pukul stik 3D */
    float      aimAngle;
    float      powerPct;
    float      cueSpinX;                  /* -0.85 .. +0.85 (Kiri .. Kanan) */
    float      cueSpinY;                  /* -0.85 .. +0.85 (Bawah/Draw .. Atas/Follow) */
    float      strikeAnimT;               /* 0..1 animasi dorongan stik maju */
    float      strikePullback;

    /* AI timer */
    float      aiThinkTimer;
    bool       aiPlanned;
    float      aiTargetAngle;
    float      aiTargetPower;

    /* Status UI, Timer & Game Over */
    float      turnTimer;                 /* Hitung mundur shot-clock per giliran (detik) */
    int        winner;                    /* -1 = belum selesai, 0 = P1, 1 = P2/AI */
    char       statusMsg[128];
    char       gameOverReason[128];
    bool       recordedToLeaderboard;
} BilliardMatch;

/* physics.c */
void ResetBilliardMatch(BilliardMatch *m, GameMode mode, RuleVariant rule,
                        const char *p1Name, const char *p2Name);
void StepBilliardPhysics(BilliardMatch *m, float dt);
void StepPocketDropAnimations(BilliardMatch *m, float dt);
bool AreAnyBallsMoving(const BilliardMatch *m);
bool IsSpotFreeForCue(const BilliardMatch *m, float x, float z);
void ComputeAimPrediction(const BilliardMatch *m, float angle, int maxBounces, AimPrediction *out);

/* rules.c */
void TriggerCueStrike(BilliardMatch *m);
void ExecuteCueImpulse(BilliardMatch *m);
void EvaluateTurnEnd(BilliardMatch *m, AppState *app);
void HandleTurnTimeout(BilliardMatch *m, AppState *app);
void UpdateSimpleAI(BilliardMatch *m, float dt);
int  CountRemainingGroupBalls(const BilliardMatch *m, BallGroup grp);
int  GetLowestRemainingBallId(const BilliardMatch *m);
bool IsBallLegalTargetForCurrentPlayer(const BilliardMatch *m, int ballId);

#endif /* BILLIARD_GAME_H */
