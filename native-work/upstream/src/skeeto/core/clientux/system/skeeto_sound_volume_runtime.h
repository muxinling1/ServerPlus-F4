#pragma once
#include <Windows.h>
#include <atomic>
int* SoundVolumePercentPtr(int menuSelection);
void AudioMixerPushConVars();
void BackgroundPushVolumeConVar(int value);
void AudioMixerSyncFromConVars();
void InstallSoundVolumeInternalHook();
void InstallSoundStartVolumeHook();
void InstallGunfireVolumeHook();
void InstallMenuKeyEatOnce();
int* AudioMixerPercentPtr(int index);
bool GunFeelCopyNoted(char* out, int cap, DWORD* atOut);
void GunFeelStop();
extern std::atomic_bool g_soundStartHooked;
