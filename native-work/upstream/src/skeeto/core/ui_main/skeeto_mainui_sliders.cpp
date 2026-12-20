#include "ui_main/skeeto_mainui_sliders.h"

#include "platform/skeeto_background.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "shared/skeeto_fcvar_bits.h"
#include "ui_main/skeeto_mainui_editor_host.h"
#include "ui_main/skeeto_mainui_layout.h"
#include "bus/helpers/skeeto_surf_helpers.h"

#include <cmath>
#include <float.h>
#include <cstdio>
#include <cstring>
#include <cwchar>

static int g_mainUiPlaybackDragId = -1;
static double g_mainUiPlaybackFraction = 0;

struct MainUiSliderCache {
	unsigned revision = 0, version = 0;
	DWORD readAt = 0, lastSendAt = 0;
	MainUiCvarSpec spec{};
	float value = 0, lastSent = 0;
	bool valid = false, available = false, sent = false, initialized = false;
	wchar_t number[48]{};
};
static MainUiSliderCache g_mainUiCvarCache[kMainUiLayoutMax]{};
static MainUiSliderCache* MainUiCvarCache(const MainUiLayoutSlot& slot, unsigned revision) {
	const uintptr_t offset = (uintptr_t)&slot - (uintptr_t)g_mainUiAppliedLayout.slots;
	if (offset >= sizeof(g_mainUiAppliedLayout.slots) || offset % sizeof(MainUiLayoutSlot))
		return nullptr;
	const int index = (int)(offset / sizeof(MainUiLayoutSlot));
	if (index >= g_mainUiAppliedLayout.count)
		return nullptr;
	auto& cache = g_mainUiCvarCache[index];
	if (cache.revision != revision || !cache.initialized) {
		MainUiCvarSpec spec{};
		bool valid = MainUiCvarParse(slot.parameter, &spec);
		if (!cache.initialized || valid != cache.valid || strcmp(cache.spec.name, spec.name) ||
		    cache.spec.minimum != spec.minimum || cache.spec.maximum != spec.maximum || cache.spec.step != spec.step) {
			unsigned version = cache.version + 1;
			cache = MainUiSliderCache{};
			cache.version = version;
			cache.spec = spec;
			cache.valid = valid;
			wcscpy_s(cache.number, L"--");
		}
		cache.revision = revision;
		cache.initialized = true;
	}
	if (!cache.valid)
		return &cache;
	DWORD now = GetTickCount();
	if (!cache.readAt || (DWORD)(now - cache.readAt) >= 250u) {
		cache.readAt = now;
		void* var = CvarFind(cache.spec.name);
		float current = 0;
		bool available = var && !(CvarFlagsOf(var) & (kFCvarCheat | kFCvarDevOnly | kFCvarHidden)) &&
		                 CvarReadPair(var, nullptr, &current) && _finite(current);
		if (available != cache.available || available && current != cache.value || !cache.version) {
			cache.sent = false;
			cache.available = available;
			cache.value = current;
			++cache.version;
			if (available)
				swprintf_s(cache.number, L"%.4g", double(current));
			else
				wcscpy_s(cache.number, L"--");
		}
	}
	return &cache;
}

void MainUiSetCvarSlider(const MainUiLayoutSlot& slot, unsigned revision, float fraction, int direction, bool throttled,
                         bool final) {
	auto* c = MainUiCvarCache(slot, revision);
	if (!c || !c->available)
		return;
	const auto& spec = c->spec;
	double raw = direction ? double(c->value) + direction * spec.step
	                       : spec.minimum + double(fraction) * (spec.maximum - spec.minimum);
	double steps = floor((raw - spec.minimum) / spec.step + .5);
	float value = (float)(spec.minimum + steps * spec.step);
	if (value < spec.minimum)
		value = spec.minimum;
	if (value > spec.maximum)
		value = spec.maximum;
	if (c->sent && c->lastSent == value)
		return;
	if (value == c->value)
		return;
	DWORD now = GetTickCount();
	if (throttled && !final && c->lastSendAt && (DWORD)(now - c->lastSendAt) < 50u)
		return;
	char command[128]{};
	snprintf(command, sizeof(command), "%s %.9g", spec.name, double(value));
	EngClientCmd(command);
	c->sent = true;
	c->lastSent = value;
	c->lastSendAt = now;
	c->value = value;
	c->readAt = now;
	++c->version;
	swprintf_s(c->number, L"%.4g", double(value));
}

void MainUiPlaybackDrag(const MainUiButton* buttons, int count, int action, int x, bool final) {
	const auto state = SkeetoBackgroundGetPlayback();
	if (!state.seekable) {
		g_mainUiPlaybackDragId = -1;
		return;
	}
	for (int i = 0; i < count; ++i) {
		const auto& b = buttons[i];
		if (b.action != action)
			continue;
		int pad = (b.x1 - b.x0) / 24;
		if (pad < 4)
			pad = 4;
		int span = b.x1 - b.x0 - 2 * pad;
		if (span <= 0)
			return;
		double fraction = double(x - b.x0 - pad) / span;
		if (fraction < 0)
			fraction = 0;
		if (fraction > 1)
			fraction = 1;
		g_mainUiPlaybackFraction = fraction;
		g_mainUiPlaybackDragId = action;
		if (final) {
			SkeetoBackgroundSeek((LONGLONG)(fraction * state.duration));
			g_mainUiPlaybackDragId = -1;
		}
		return;
	}
}

void MainUiPlaybackCancelDrag() {
	g_mainUiPlaybackDragId = -1;
}

void MainUiDrawPlaybackSlider(int id, int pressed, int x, int y, int w, int h, unsigned long font, COLORREF color,
                              COLORREF accent, bool enabled) {
	const auto state = SkeetoBackgroundGetPlayback();
	int pad = w / 24;
	if (pad < 4)
		pad = 4;
	int span = w - 2 * pad;
	LONGLONG position = state.position;
	if (g_mainUiPlaybackDragId == id && pressed == id)
		position = (LONGLONG)(g_mainUiPlaybackFraction * state.duration);
	struct TimeText {
		LONGLONG current = -2, total = -2;
		unsigned version = 0;
		wchar_t text[64]{};
	};
	static TimeText times[2]{};
	auto& time = times[g_mainUiPlaybackDragId == id && pressed == id ? 1 : 0];
	const LONGLONG current = state.available ? position / 10000000 : -1,
	               total = state.available ? state.duration / 10000000 : -1;
	if (time.current != current || time.total != total) {
		time.current = current;
		time.total = total;
		++time.version;
		if (state.available)
			swprintf_s(time.text, L"%02lld:%02lld / %02lld:%02lld", current / 60, current % 60, total / 60, total % 60);
		else
			wcscpy_s(time.text, L"--:-- / --:--");
	}
	MainUiText(font, x + pad, y + 2, color, time.text, span, time.version);
	float fraction = state.duration > 0 ? (float)((double)position / state.duration) : 0;
	if (fraction < 0)
		fraction = 0;
	if (fraction > 1)
		fraction = 1;
	int rail = y + h - 8, cursor = x + pad + (int)(span * fraction);
	SurfColor(75, 85, 98, 255);
	SurfFill(x + pad, rail, x + pad + span, rail + 3);
	SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), enabled ? 255 : 90);
	SurfFill(x + pad, rail, cursor, rail + 3);
	if (state.seekable) {
		SurfColor(244, 245, 246, 255);
		SurfFill(cursor - 2, rail - 3, cursor + 2, rail + 6);
	}
}

void MainUiDrawCvarSlider(const MainUiLayoutSlot& b, unsigned revision, int x, int y, int w, int h, unsigned long font,
                          COLORREF color, COLORREF accent) {
	auto* c = MainUiCvarCache(b, revision);
	int pad = w / 24;
	if (pad < 4)
		pad = 4;
	int numberWidth = w / 3;
	if (numberWidth < 28)
		numberWidth = 28;
	MainUiText(font, x + pad, y + 2, color, MainUiSlotTitle(b), w - 2 * pad - numberWidth - 8);
	if (c)
		MainUiText(font, x + w - pad - numberWidth, y + 2, c->available ? color : RGB(145, 155, 167), c->number,
		           numberWidth, c->version);
	int railY = y + h - 7, span = w - 2 * pad;
	float fraction = c && c->available ? (c->value - c->spec.minimum) / (c->spec.maximum - c->spec.minimum) : 0;
	if (fraction < 0)
		fraction = 0;
	if (fraction > 1)
		fraction = 1;
	SurfColor(75, 85, 98, 255);
	SurfFill(x + pad, railY, x + pad + span, railY + 2);
	SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), 255);
	SurfFill(x + pad, railY, x + pad + (int)(span * fraction), railY + 2);
	SurfColor(244, 245, 246, 255);
	int cursor = x + pad + (int)(span * fraction);
	SurfFill(cursor - 2, railY - 3, cursor + 2, railY + 5);
}
