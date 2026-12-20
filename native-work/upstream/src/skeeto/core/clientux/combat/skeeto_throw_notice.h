#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <Windows.h>
#include <atomic>

struct ClientClass;

void ThrowNoticeOnClientClass(ClientClass* clientClass);
void ThrowNoticeHudPump();
void ThrowNoticeHudPaint();
void ThrowNoticeHudClear();
void ThrowNoticeHudResetProjectiles();
void ThrowNoticeHudNudgeScreen(int dx, int dy);
void ThrowNoticeRestoreProxy();
bool ThrowNoticeHudFlashActive(DWORD now);

// CF throw voice state (owned by skeeto_throw_notice.cpp).
bool CfThrowVoiceReplacement(int emitter, int speaker, const char* sample, int flags,
	char (&replacement)[96], float& volume);
// True while the throw-voice consumer needs an engine sound hook installed,
// even when no standalone sound-volume slider is active.
bool CfThrowVoiceHooksWanted();
// Consume the matching stock callout only after a successful local emit.
bool CfThrowVoiceMuteVanilla(int emitter, int speaker, const char* sample, int flags);
extern bool g_optCfThrowVoice;
extern std::atomic<bool> g_cfThrowVoiceReady;