#include "menu/pages/skeeto_feedback_picker.h"

#include "ui_main/skeeto_mainui_services.h"
#include "clientux/system/skeeto_catalog_precache.h"
#include "clientux/combat/skeeto_hit_feedback.h"
#include "clientux/combat/skeeto_hit_feedback_externs.h"
#include "bus/helpers/skeeto_engine_helpers.h"

#include <cstring>

// =============================================================================
// 击杀反馈 · 自由组合 — 状态定义与有界选择逻辑（沿用旧 2.2.23-1）。
// =============================================================================
int g_feedbackPickerRole = 0; // CI 图标 / CI 配音 / SI 图标 / SI 配音
int g_feedbackPickerItems[kDlcMaxStyles + 2]{};
int g_feedbackPickerCount = 0;
unsigned g_feedbackPickerGeneration = ~0u;
wchar_t g_feedbackPickerQuery[65]{};
std::atomic_uint g_feedbackPickerText{0};
std::atomic_int g_feedbackPickerPreview{0};

const char* FeedbackPickerChannel() { return g_feedbackPickerRole >= 2 ? "si" : "ci"; }
bool FeedbackPickerVoice() { return (g_feedbackPickerRole & 1) != 0; }

bool FeedbackPickerHasVisual(const DlcStyle& st) {
	auto visual = [](const DlcFx& fx) {
		return fx.overlay[0] || fx.OverlayFrameCount() > 0 || fx.particle[0] || fx.particleExtraCount > 0;
	};
	if (visual(st.hit) || visual(st.kill) || visual(st.headshot) || visual(st.melee) || visual(st.grenade)) return true;
	for (const auto& fx : st.streak) if (visual(fx)) return true;
	for (const auto& fx : st.meleeStreak) if (visual(fx)) return true;
	return false;
}

bool FeedbackPickerHasVoice(const DlcStyle& st) {
	auto sound = [](const DlcFx& fx) { return fx.sound[0] || fx.soundExtraCount > 0; };
	if (sound(st.kill) || sound(st.headshot) || sound(st.melee) || sound(st.grenade)) return true;
	for (const auto& fx : st.streak) if (sound(fx)) return true;
	for (const auto& fx : st.meleeStreak) if (sound(fx)) return true;
	return false;
}

bool FeedbackPickerMatches(const wchar_t* text) {
	const int n = (int)wcslen(g_feedbackPickerQuery), len = (int)wcslen(text);
	if (!n) return true;
	for (int i = 0; i + n <= len; ++i)
		if (CompareStringOrdinal(text + i, n, g_feedbackPickerQuery, n, TRUE) == CSTR_EQUAL) return true;
	return false;
}

void FeedbackPickerCollect() {
	g_feedbackPickerCount = 0;
	if (FeedbackPickerVoice()) g_feedbackPickerItems[g_feedbackPickerCount++] = -2;
	g_feedbackPickerItems[g_feedbackPickerCount++] = -1;
	const DlcCatalog* cat = DlcGetCatalog();
	// 专用配音包排在前面，选择角色就是一次直接的列表操作；混合包随后保留。
	for (int pass = 0; pass < (FeedbackPickerVoice() ? 2 : 1); ++pass) {
		for (int i = 0; i < cat->count; ++i) {
			const DlcStyle& st = *cat->styles[i];
			if (FeedbackPickerVoice()) {
				if (_stricmp(st.channel, FeedbackPickerChannel()) || !FeedbackPickerHasVoice(st)) continue;
				if (FeedbackPickerHasVisual(st) != (pass == 1)) continue;
			} else if (_stricmp(st.channel, FeedbackPickerChannel()) || !FeedbackPickerHasVisual(st)) continue;
			wchar_t name[96]{};
			MultiByteToWideChar(CP_UTF8, 0, st.name, -1, name, _countof(name));
			if (FeedbackPickerMatches(name)) g_feedbackPickerItems[g_feedbackPickerCount++] = i;
		}
	}
	g_feedbackPickerGeneration = DlcCatalogGeneration();
	g_menuSub = (std::min)(g_menuSub, (std::max)(0, (g_feedbackPickerCount - 1) / 9));
}

bool FeedbackPickerEditing() { return g_feedbackPickerText.load(std::memory_order_acquire) != 0; }
int FeedbackPickerPageCount() { return (std::max)(1, (g_feedbackPickerCount + 8) / 9); }

// 当前角色下真正可用的素材数量（去掉 off / follow 等内置占位项）。
int FeedbackPickerAvailableCount() {
	const int placeholders = FeedbackPickerVoice() ? 2 : 1; // 语音：follow + off；图标：仅 off
	return (std::max)(0, g_feedbackPickerCount - placeholders);
}

const char* FeedbackPickerSelected() {
	return FeedbackPickerVoice() ? DlcGetSoundSelected(FeedbackPickerChannel()) : DlcGetSelected(FeedbackPickerChannel());
}

const char* FeedbackPickerId(int item) {
	return item == -2 ? "follow" : item == -1 ? "off" : DlcGetCatalog()->styles[item]->id;
}

const wchar_t* FeedbackPickerName(int item, wchar_t* buffer, int capacity) {
	if (item == -2) return UiText(UiId::FeedbackPickerFollow, L"跟随图标素材包");
	if (item == -1) return FeedbackPickerVoice()
		? UiText(UiId::FeedbackPickerOff, L"关闭")
		: UiText(UiId::FeedbackPickerChannelOff, L"关闭此感染者通道");
	MultiByteToWideChar(CP_UTF8, 0, DlcGetCatalog()->styles[item]->name, -1, buffer, capacity);
	return buffer;
}

void FeedbackPickerChoiceLabel(int role, wchar_t* buffer, int capacity) {
	if (!buffer || capacity <= 0) return;
	buffer[0] = 0;
	const bool si = role >= 2;
	const bool voice = (role & 1) != 0;
	const char* channelSelection = DlcGetSelected(si ? "si" : "ci");
	if (!channelSelection[0] || !_stricmp(channelSelection, "off")) {
		wcsncpy_s(buffer, capacity, UiText(UiId::FeedbackPickerChannelDisabled, L"通道已关闭"), _TRUNCATE);
		return;
	}
	const char* source = si && (voice ? g_optSiSound : g_optSiVisual) ? "si" : "ci";
	const char* id = voice ? DlcGetSoundSelected(source) : DlcGetSelected(source);
	if (voice && !_stricmp(id, "follow")) {
		wcsncpy_s(buffer, capacity, UiText(UiId::FeedbackPickerFollow, L"跟随图标素材包"), _TRUNCATE);
		return;
	}
	if (voice && !_stricmp(id, "off")) {
		wcsncpy_s(buffer, capacity, UiText(UiId::FeedbackPickerOff, L"关闭"), _TRUNCATE);
		return;
	}
	if (!voice && (!_stricmp(id, "off") || !id[0])) {
		wcsncpy_s(buffer, capacity, UiText(UiId::FeedbackPickerOff, L"关闭"), _TRUNCATE);
		return;
	}
	const DlcStyle* choice = DlcFindStyle(id);
	if (voice && choice && _stricmp(choice->channel, source)) choice = nullptr;
	if (choice && voice && !FeedbackPickerHasVoice(*choice)) {
		wcsncpy_s(buffer, capacity, UiText(UiId::FeedbackPickerNoVoice, L"未选择配音"), _TRUNCATE);
		return;
	}
	if (choice) {
		MultiByteToWideChar(CP_UTF8, 0, choice->name, -1, buffer, capacity);
		return;
	}
	wcsncpy_s(buffer, capacity,
		id[0] && _stricmp(id, "off") ? UiText(UiId::FeedbackPickerMissing, L"未加载")
			: UiText(UiId::FeedbackPickerOff, L"关闭"),
		_TRUNCATE);
}

void FeedbackPickerCancelInput() {
	MainUiServicesCancelText(g_feedbackPickerText.exchange(0, std::memory_order_acq_rel));
}

bool FeedbackPickerOwnsFocus(HWND window) {
	return MainUiServicesTextOwnsWindow(g_feedbackPickerText.load(std::memory_order_relaxed), (std::uintptr_t)window);
}

void FeedbackPickerPump() {
	if (!g_menuVisible || g_menuPage != kMenuPageFeedbackPicker) {
		if (g_feedbackPickerText) FeedbackPickerCancelInput();
		return;
	}
	if (g_feedbackPickerGeneration != DlcCatalogGeneration()) FeedbackPickerCollect();
	if (!g_feedbackPickerText) return;
	if (FeedbackPickerOwnsFocus(GetForegroundWindow())) g_menuParked = false;
	wchar_t query[65]{};
	const MainUiTextResult result = MainUiServicesTakeText(g_feedbackPickerText, query, _countof(query));
	if (result == MainUiTextResult::None) return;
	g_feedbackPickerText = 0;
	if (result == MainUiTextResult::Accepted) {
		wcsncpy_s(g_feedbackPickerQuery, query, _TRUNCATE);
		g_menuSub = 0; FeedbackPickerCollect();
	}
	MenuMarkDirty();
}

void FeedbackPickerDigit(int digit) {
	if (g_menuPage != kMenuPageFeedbackPicker) return;
	if (g_feedbackPickerText) return;
	if (digit == 0) {
		FeedbackPickerCancelInput();
		g_menuPage = kMenuPageHitFeedback; g_menuSub = 0; return;
	}
	if (g_feedbackPickerGeneration != DlcCatalogGeneration()) {
		FeedbackPickerCollect();
		MenuMarkDirty();
		return; // Do not select a row that was not on the displayed page.
	}
	const int index = g_menuSub * 9 + digit - 1;
	if (digit < 1 || digit > 9 || index >= g_feedbackPickerCount) return;
	const char* channel = FeedbackPickerChannel();
	const char* id = FeedbackPickerId(g_feedbackPickerItems[index]);
	if (FeedbackPickerVoice()) {
		DlcSetSoundSelected(channel, id);
		if (g_feedbackPickerRole >= 2) g_optSiSound = true;
	} else {
		DlcSetSelected(channel, id);
		if (g_feedbackPickerRole >= 2) g_optSiVisual = true;
		if (g_engine && EngInGame() && !EngDrawingLoading()) PrecacheSelectedParticles("feedback-picker");
	}
	g_feedbackPickerPreview.store(0, std::memory_order_relaxed);
	HitFeedbackResetChannelStreak(channel, FeedbackPickerVoice());
	SaveSettings(); MenuMarkDirty();
}

bool FeedbackPickerKey(DWORD vk) {
	if (g_menuPage != kMenuPageFeedbackPicker) return false;
	if (FeedbackPickerEditing()) return true;
	if (vk == VK_LEFT || vk == VK_RIGHT) {
		const int next = g_menuSub + (vk == VK_RIGHT ? 1 : -1);
		if (next >= 0 && next < FeedbackPickerPageCount()) g_menuSub = next;
	} else if (vk == VK_UP || vk == VK_DOWN) {
		g_feedbackPickerRole = (g_feedbackPickerRole + (vk == VK_DOWN ? 1 : 3)) % 4;
		g_feedbackPickerPreview.store(0, std::memory_order_relaxed);
		g_menuSub = 0;
		FeedbackPickerCollect();
	} else if (vk == 'F') {
		if (!g_feedbackPickerText)
			g_feedbackPickerText = MainUiServicesText(g_feedbackPickerQuery, "Skeeto", 64);
	} else if (vk == 'C') {
		g_feedbackPickerQuery[0] = 0; g_menuSub = 0; FeedbackPickerCollect();
	} else if (vk == 'V') {
		g_feedbackPickerPreview.store(g_feedbackPickerRole + 1, std::memory_order_release);
	} else return false;
	MenuMarkDirty(); return true;
}

void FeedbackPickerPreviewPump() {
	const int request = g_feedbackPickerPreview.exchange(0, std::memory_order_acq_rel);
	if (!request || !g_menuVisible || g_menuParked || g_menuPage != kMenuPageFeedbackPicker || !SkeetoFeaturesOn()
		|| !g_engine || !EngInGame() || EngDrawingLoading()) return;
	const int role = request - 1;
	HitFeedbackPreviewFx(role >= 2 ? "si" : "ci", (role & 1) != 0);
}
