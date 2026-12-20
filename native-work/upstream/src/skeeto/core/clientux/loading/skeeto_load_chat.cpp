#include "clientux/loading/skeeto_load_chat.h"

#include "settings/skeeto_fast_load_settings.h"
#include "bus/skeeto_host.h"
#include "platform/skeeto_native_chat.h"
#include "shared/skeeto_ui_text.h"

#include <cwchar>

static bool LoadChatSay(DWORD ms) {
	using FindFn = void*(__cdecl*)();
	auto find = (FindFn)NativeHudChatFinder();
	if (!find || !IsExec((void*)find)) return false;
	void* chat = nullptr;
	__try { chat = find(); }
	__except (EXCEPTION_EXECUTE_HANDLER) { return false; }
	void* fn = nullptr;
	if (!chat || !NativeHudChatPrintf(chat, &fn)) return false;
	// Chat draws this byte string as ANSI. A Chinese sentence becomes garbage there,
	// so both language entries of this one line stay ASCII.
	wchar_t wide[96];
	swprintf_s(wide, UiText(UiId::FastLoadChatTimeResult, L"[Skeeto] Finished loading in %.2fs"), ms / 1000.0);
	char text[96];
	if (!WideCharToMultiByte(CP_ACP, 0, wide, -1, text, (int)sizeof(text), nullptr, nullptr)) return false;
	using Fn = void(__cdecl*)(void*, int, const char*, ...);
	__try { reinterpret_cast<Fn>(fn)(chat, 0, "%s", text); }
	__except (EXCEPTION_EXECUTE_HANDLER) { return false; }
	return true;
}
// Paint thread. Off: one flag check. After the loading image drops, retry the
// chat print until it lands, the player is back at the menu, or 8 seconds pass.
void LoadChatTimePump(bool loading, bool ingame, bool connected) {
	static bool armed = false, pending = false;
	static DWORD start = 0, shownMs = 0, pendingAt = 0;
	if (!g_fastLoadSettings.chatTime || !g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) {
		armed = pending = false;
		return;
	}
	if (loading) {
		if (!armed) { armed = true; start = GetTickCount(); }
		pending = false;
		return;
	}
	if (armed) {
		armed = false;
		pending = true;
		shownMs = GetTickCount() - start;
		pendingAt = GetTickCount();
	}
	if (!pending) return;
	if (!connected && !ingame) { pending = false; return; }
	if ((LONG)(GetTickCount() - pendingAt) > 8000) { pending = false; return; }
	if (ingame && LoadChatSay(shownMs)) pending = false;
}
