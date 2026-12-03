#ifndef AUDIO_MGR_H
#define AUDIO_MGR_H

#include <stdbool.h>

void InitAudioManager(float initialVolumePct);
void UpdateAudioManager(void);
void UnloadAudioManager(void);

void AudioSetVolume(float volumePct);
bool AudioHasBgm(void);

void AudioPlayCueHit(float powerNorm);
void AudioPlayBallHit(float impactSpeed);
void AudioPlayCushionHit(float impactSpeed);
void AudioPlayPocketDrop(void);
void AudioPlayUiClick(void);
void AudioPlayFoul(void);
void AudioPlayWin(void);

#endif /* AUDIO_MGR_H */
