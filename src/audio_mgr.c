#include "audio_mgr.h"
#include "raylib.h"
#include <math.h>
#include <stddef.h>

#define BALL_POLY_SLOTS    8
#define CUSHION_POLY_SLOTS 4
#define POCKET_POLY_SLOTS  3

typedef struct {
    bool  ready;

    Sound sfxCue;
    Sound sfxBallBase;
    Sound sfxBallPool[BALL_POLY_SLOTS];
    int   ballSlotIdx;

    Sound sfxCushionBase;
    Sound sfxCushionPool[CUSHION_POLY_SLOTS];
    int   cushionSlotIdx;

    Sound sfxPocketBase;
    Sound sfxPocketPool[POCKET_POLY_SLOTS];
    int   pocketSlotIdx;

    Sound sfxUiClick;
    Sound sfxFoul;
    Sound sfxWin;

    Music bgm;
    bool  hasBgm;

    double lastBallTime;
    double lastCushionTime;
    float  volumeNorm;
} AudioManager;

static AudioManager g_audio = { 0 };

static Sound LoadSoundSmart(const char *wavPath, const char *oggPath, const char *mp3Path) {
    if (wavPath && FileExists(wavPath)) return LoadSound(wavPath);
    if (oggPath && FileExists(oggPath)) return LoadSound(oggPath);
    if (mp3Path && FileExists(mp3Path)) return LoadSound(mp3Path);
    return (Sound){ 0 };
}

static bool IsSoundLoaded(Sound s) {
    return (s.stream.buffer != NULL);
}

void InitAudioManager(float initialVolumePct) {
    if (!IsAudioDeviceReady()) {
        InitAudioDevice();
    }
    g_audio.ready = IsAudioDeviceReady();
    if (!g_audio.ready) return;

    g_audio.sfxCue         = LoadSoundSmart("assets/audio/cue_hit.wav",  "assets/audio/cue_hit.ogg",  "assets/audio/cue_hit.mp3");
    g_audio.sfxBallBase    = LoadSoundSmart("assets/audio/ball_hit.wav", "assets/audio/ball_hit.ogg", "assets/audio/ball_hit.mp3");
    g_audio.sfxCushionBase = LoadSoundSmart("assets/audio/cushion.wav",  "assets/audio/cushion.ogg",  "assets/audio/cushion.mp3");
    g_audio.sfxPocketBase  = LoadSoundSmart("assets/audio/pocket.wav",   "assets/audio/pocket.ogg",   "assets/audio/pocket.mp3");
    g_audio.sfxUiClick     = LoadSoundSmart("assets/audio/ui_click.wav", "assets/audio/ui_click.ogg", "assets/audio/ui_click.mp3");
    g_audio.sfxFoul        = LoadSoundSmart("assets/audio/foul.wav",     "assets/audio/foul.ogg",     "assets/audio/foul.mp3");
    g_audio.sfxWin         = LoadSoundSmart("assets/audio/win.wav",      "assets/audio/win.ogg",      "assets/audio/win.mp3");

    /* Buat pool alias polifonik supaya suara break banyak bola tidak saling memotong */
    if (IsSoundLoaded(g_audio.sfxBallBase)) {
        for (int i = 0; i < BALL_POLY_SLOTS; i++) {
            g_audio.sfxBallPool[i] = LoadSoundAlias(g_audio.sfxBallBase);
        }
    }
    if (IsSoundLoaded(g_audio.sfxCushionBase)) {
        for (int i = 0; i < CUSHION_POLY_SLOTS; i++) {
            g_audio.sfxCushionPool[i] = LoadSoundAlias(g_audio.sfxCushionBase);
        }
    }
    if (IsSoundLoaded(g_audio.sfxPocketBase)) {
        for (int i = 0; i < POCKET_POLY_SLOTS; i++) {
            g_audio.sfxPocketPool[i] = LoadSoundAlias(g_audio.sfxPocketBase);
        }
    }

    /* Auto-load musik latar pub jazz jika user sudah menaruh assets/audio/bgm.(mp3|ogg|wav) */
    const char *bgmPath = NULL;
    if (FileExists("assets/audio/bgm.mp3"))      bgmPath = "assets/audio/bgm.mp3";
    else if (FileExists("assets/audio/bgm.ogg")) bgmPath = "assets/audio/bgm.ogg";
    else if (FileExists("assets/audio/bgm.wav")) bgmPath = "assets/audio/bgm.wav";

    if (bgmPath != NULL) {
        g_audio.bgm = LoadMusicStream(bgmPath);
        if (g_audio.bgm.stream.buffer != NULL) {
            g_audio.bgm.looping = true;
            g_audio.hasBgm = true;
            PlayMusicStream(g_audio.bgm);
        }
    }

    AudioSetVolume(initialVolumePct);
}

void UpdateAudioManager(void) {
    if (!g_audio.ready) return;
    if (g_audio.hasBgm) {
        UpdateMusicStream(g_audio.bgm);
    }
}

void UnloadAudioManager(void) {
    if (!g_audio.ready) return;

    if (g_audio.hasBgm) {
        StopMusicStream(g_audio.bgm);
        UnloadMusicStream(g_audio.bgm);
        g_audio.hasBgm = false;
    }

    if (IsSoundLoaded(g_audio.sfxBallBase)) {
        for (int i = 0; i < BALL_POLY_SLOTS; i++) UnloadSoundAlias(g_audio.sfxBallPool[i]);
        UnloadSound(g_audio.sfxBallBase);
    }
    if (IsSoundLoaded(g_audio.sfxCushionBase)) {
        for (int i = 0; i < CUSHION_POLY_SLOTS; i++) UnloadSoundAlias(g_audio.sfxCushionPool[i]);
        UnloadSound(g_audio.sfxCushionBase);
    }
    if (IsSoundLoaded(g_audio.sfxPocketBase)) {
        for (int i = 0; i < POCKET_POLY_SLOTS; i++) UnloadSoundAlias(g_audio.sfxPocketPool[i]);
        UnloadSound(g_audio.sfxPocketBase);
    }

    if (IsSoundLoaded(g_audio.sfxCue))     UnloadSound(g_audio.sfxCue);
    if (IsSoundLoaded(g_audio.sfxUiClick)) UnloadSound(g_audio.sfxUiClick);
    if (IsSoundLoaded(g_audio.sfxFoul))    UnloadSound(g_audio.sfxFoul);
    if (IsSoundLoaded(g_audio.sfxWin))     UnloadSound(g_audio.sfxWin);

    g_audio.ready = false;
    if (IsAudioDeviceReady()) {
        CloseAudioDevice();
    }
}

void AudioSetVolume(float volumePct) {
    if (volumePct < 0.0f)   volumePct = 0.0f;
    if (volumePct > 100.0f) volumePct = 100.0f;
    g_audio.volumeNorm = volumePct / 100.0f;

    if (!g_audio.ready) return;
    SetMasterVolume(g_audio.volumeNorm);
    if (g_audio.hasBgm) {
        /* Jaga BGM di 35% relatif terhadap SFX agar suara bola tetap dominan & nyaman */
        SetMusicVolume(g_audio.bgm, 0.35f);
    }
}

bool AudioHasBgm(void) {
    return g_audio.hasBgm;
}

void AudioPlayCueHit(float powerNorm) {
    if (!g_audio.ready || !IsSoundLoaded(g_audio.sfxCue)) return;
    if (powerNorm < 0.05f) powerNorm = 0.05f;
    if (powerNorm > 1.0f)  powerNorm = 1.0f;

    SetSoundVolume(g_audio.sfxCue, 0.25f + 0.75f * powerNorm);
    SetSoundPitch(g_audio.sfxCue,  0.94f + 0.12f * powerNorm);
    PlaySound(g_audio.sfxCue);
}

void AudioPlayBallHit(float impactSpeed) {
    if (!g_audio.ready || !IsSoundLoaded(g_audio.sfxBallBase)) return;
    if (impactSpeed < 0.07f) return;

    double now = GetTime();
    if (now - g_audio.lastBallTime < 0.022) return;
    g_audio.lastBallTime = now;

    float norm = impactSpeed / 3.8f;
    if (norm > 1.0f) norm = 1.0f;
    float vol = 0.08f + 0.92f * powf(norm, 0.85f);
    float jitter = (float)(GetRandomValue(-40, 40)) / 1000.0f;
    float pitch = 0.95f + 0.10f * norm + jitter;

    Sound slot = g_audio.sfxBallPool[g_audio.ballSlotIdx];
    g_audio.ballSlotIdx = (g_audio.ballSlotIdx + 1) % BALL_POLY_SLOTS;

    SetSoundVolume(slot, vol);
    SetSoundPitch(slot, pitch);
    PlaySound(slot);
}

void AudioPlayCushionHit(float impactSpeed) {
    if (!g_audio.ready || !IsSoundLoaded(g_audio.sfxCushionBase)) return;
    if (impactSpeed < 0.08f) return;

    double now = GetTime();
    if (now - g_audio.lastCushionTime < 0.025) return;
    g_audio.lastCushionTime = now;

    float norm = impactSpeed / 3.0f;
    if (norm > 1.0f) norm = 1.0f;
    float vol = 0.15f + 0.65f * sqrtf(norm);
    float pitch = 0.92f + 0.14f * norm;

    Sound slot = g_audio.sfxCushionPool[g_audio.cushionSlotIdx];
    g_audio.cushionSlotIdx = (g_audio.cushionSlotIdx + 1) % CUSHION_POLY_SLOTS;

    SetSoundVolume(slot, vol);
    SetSoundPitch(slot, pitch);
    PlaySound(slot);
}

void AudioPlayPocketDrop(void) {
    if (!g_audio.ready || !IsSoundLoaded(g_audio.sfxPocketBase)) return;
    Sound slot = g_audio.sfxPocketPool[g_audio.pocketSlotIdx];
    g_audio.pocketSlotIdx = (g_audio.pocketSlotIdx + 1) % POCKET_POLY_SLOTS;

    float jitter = (float)(GetRandomValue(-40, 40)) / 1000.0f;
    SetSoundVolume(slot, 0.85f);
    SetSoundPitch(slot, 1.0f + jitter);
    PlaySound(slot);
}

void AudioPlayUiClick(void) {
    if (!g_audio.ready || !IsSoundLoaded(g_audio.sfxUiClick)) return;
    SetSoundVolume(g_audio.sfxUiClick, 0.50f);
    SetSoundPitch(g_audio.sfxUiClick, 1.0f);
    PlaySound(g_audio.sfxUiClick);
}

void AudioPlayFoul(void) {
    if (!g_audio.ready || !IsSoundLoaded(g_audio.sfxFoul)) return;
    SetSoundVolume(g_audio.sfxFoul, 0.62f);
    PlaySound(g_audio.sfxFoul);
}

void AudioPlayWin(void) {
    if (!g_audio.ready || !IsSoundLoaded(g_audio.sfxWin)) return;
    SetSoundVolume(g_audio.sfxWin, 0.78f);
    PlaySound(g_audio.sfxWin);
}
