#include "ui_main/skeeto_mainui_slot_paint.h"

#include "platform/skeeto_background.h"
#include "ui_main/skeeto_mainui_editor.h"
#include "ui_main/skeeto_mainui_editor_host.h"
#include "ui_main/skeeto_mainui_sliders.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "shared/skeeto_ui_text.h"

#include <cstring>

void MainUiPaintSlot(const MainUiLayoutSlot& b, const MainUiSlotPaintState& paint, int id, int x, int y, int w, int h,
                     int hoverId, int fontOverride, const wchar_t* titleOverride) {
	const bool addonButton = b.action == 201 || (b.action == 917 && !strcmp(b.parameter, "Addons"));
	const int addonState = addonButton && !MainUiEditorActive() ? MainUiAddonsRead() : 0;
	const bool addonBadge = addonButton && !MainUiEditorActive() && addonState != 0 && w >= 32 && h >= 16;
	const bool enabled = b.action == 928 || b.action == 929
	                         ? SkeetoBackgroundGetPlayback().available
	                         : (!(b.action >= 900 && b.action <= 925) || b.action == 903) ||
	                               MainUiLayoutParamValid(b.action, b.parameter);
	bool hot = !paint.underlay.load(std::memory_order_relaxed) && (paint.mouseMode ? hoverId == id : paint.focus == id);
	COLORREF accent = MainUiSlotColor(b.color), color = !enabled              ? RGB(145, 155, 167)
	                                                    : hot || b.color >= 0 ? accent
	                                                                          : RGB(244, 245, 246);
	int alpha = MulDiv(hot ? 244 : 216, b.opacity < 0 ? paint.backdrop : b.opacity, 100);
	if (alpha > 0) {
		COLORREF backdrop = MainUiBackdropColor(color);
		SurfColor(GetRValue(backdrop), GetGValue(backdrop), GetBValue(backdrop), alpha);
		SurfFill(x, y, x + w, y + h);
	}
	if (hot) {
		SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), 255);
		SurfFill(x, y, x + 2, y + h);
	}
	int size = fontOverride < 0 ? b.font : fontOverride;
	int f = size == 0 ? 2 : size == 2 ? 3 : 1;
	int addonTitleWidth = 0, addonRadius = h / 5, addonGap = paint.fontPx[f] / 5;
	if (addonRadius < 4)
		addonRadius = 4;
	if (addonRadius > 10)
		addonRadius = 10;
	if (addonGap < 4)
		addonGap = 4;
	const wchar_t* addonCaption = addonBadge ? UiText(UiId::MainUiAddonsLoading, L"Loading...") : nullptr;
	int addonReserve = 0;
	if (addonBadge) {
		const int fontEpoch = SurfUiFontEpoch();
		// Font resizing reuses HFont: include the text revision to invalidate measured width.
		static unsigned long captionFont = 0;
		static unsigned captionRevision = 0;
		static int captionEpoch = 0, captionWidth = 0;
		static const wchar_t* caption = nullptr;
		if (captionFont != paint.fonts[2] || captionEpoch != fontEpoch || captionRevision != paint.textRevision ||
		    caption != addonCaption) {
			captionFont = paint.fonts[2];
			captionEpoch = fontEpoch;
			captionRevision = paint.textRevision;
			caption = addonCaption;
			captionWidth = SurfTextWFont(captionFont, caption);
		}
		addonReserve = addonState < 0 ? addonGap + 16 : addonGap * 2 + addonRadius * 2 + 3 + captionWidth;
		if (addonReserve > (w - 16) / 2)
			addonReserve = (w - 16) / 2;
	}
	bool arrow = (b.action >= 100 && b.action <= 108) || b.action == 200 || b.action == 204 || b.action == 206 ||
	             b.action == 903;
	if (b.action == 929 && !titleOverride) {
		MainUiDrawPlaybackSlider(id, paint.pressed, x, y, w, h, paint.fonts[2], color, accent, enabled);
	} else if (b.action == 910 && !titleOverride) {
		MainUiDrawCvarSlider(b, paint.textRevision, x, y, w, h, paint.fonts[2], color, accent);
	} else if (b.action == 900 && !titleOverride) {
		const wchar_t* name = nullptr;
		const wchar_t* details = nullptr;
		unsigned version = 0;
		MainUiServerPresentation(b, &name, &details, &version);
		if (h >= paint.fontPx[2] * 2 + 4) {
			int nf = f;
			if (paint.fontPx[nf] + paint.fontPx[2] + 4 > h)
				nf = 2;
			int top = y + (h - paint.fontPx[nf] - paint.fontPx[2] - 2) / 2;
			MainUiText(paint.fonts[nf], x + 8, top, color, name, w - 16, version);
			MainUiText(paint.fonts[2], x + 8, top + paint.fontPx[nf] + 2, RGB(180, 188, 197), details, w - 16, version);
		} else
			MainUiText(paint.fonts[f], x + 8, y + (h - paint.fontPx[f]) / 2, color, name, w - 16, version);
	} else
		MainUiText(paint.fonts[f], x + 8, y + (h - paint.fontPx[f]) / 2, color,
		           titleOverride ? titleOverride : MainUiSlotTitle(b), w - (arrow ? 28 : 16) - addonReserve, 0,
		           &addonTitleWidth);
	if (arrow) {
		SurfColor(GetRValue(accent), GetGValue(accent), GetBValue(accent), 160);
		SurfLine(x + w - 14, y + h / 2 - 4, x + w - 10, y + h / 2);
		SurfLine(x + w - 10, y + h / 2, x + w - 14, y + h / 2 + 4);
	}
	if (addonBadge) {
		int afterTitle = x + 8 + addonTitleWidth + addonGap, right = x + w - 8;
		if (addonState < 0)
			MainUiText(paint.fonts[2], afterTitle, y + (h - paint.fontPx[2]) / 2, RGB(180, 188, 197), L"?",
			           right - afterTitle);
		else {
			// Anchor to the fitted label's actual end, including renamed labels.
			// The measured width comes from MainUiText's existing cache. Keep the
			// fixed eight dots and caption within the actual button's right edge.
			static const int dx[8] = {10, 7, 0, -7, -10, -7, 0, 7}, dy[8] = {0, 7, 10, 7, 0, -7, -10, -7};
			int radius = addonRadius, dot = radius >= 6 ? 3 : 2, cx = afterTitle + radius + dot / 2, cy = y + h / 2;
			unsigned phase = (GetTickCount() / 90u) % 8u;
			if (cx + radius + dot <= right) {
				for (unsigned i = 0; i < 8; ++i) {
					int alpha = 96 + int((i + 8 - phase) % 8) * 22;
					SurfColor(255, 220, 96, alpha);
					int px = cx + dx[i] * radius / 10 - dot / 2, py = cy + dy[i] * radius / 10 - dot / 2;
					SurfFill(px, py, px + dot, py + dot);
				}
				int captionX = cx + radius + dot + addonGap;
				MainUiText(paint.fonts[2], captionX, y + (h - paint.fontPx[2]) / 2, RGB(255, 220, 96), addonCaption,
				           right - captionX);
			}
		}
	}
}
