#include "hud/satellite/skeeto_stock_hud.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "settings/skeeto_hud_gate_settings.h"
#include "tab/skeeto_tab_avatar.h"

#include <cstring>

namespace {
// L4D2 Steam 2.2.4.3 x86 client.dll. See the native HUD evidence in the
// reverse-engineering guide for the separate TeamDisplayPlayer panel base.
constexpr DWORD kClientStamp = 0x6afcccab;
constexpr DWORD kClientImageSize = 0x963000;
constexpr int kImagePanelVtable = 0x65d98c;
constexpr int kTeamPanelVtable = 0x5d420c;
constexpr int kImagePaintSlot = 127;
constexpr int kImagePaintRva = 0x3fbd00;
constexpr int kPanelVPanelOffset = 0x48;
constexpr int kTeamPlayerIndexOffset = 0x264;
constexpr int kTeamNumberOffset = 0x2cc;
constexpr int kTeamHeadOffset = 0x2dc;
constexpr int kImageStateOffset = 0x150;
constexpr int kIPanelGetClientPanel = 55;

struct ImageState {
	void* image;
	char* imageName;
	char* fillName;
	char* colorName;
	bool scale;
	bool tile, tileX, tileY;
	float scaleAmount;
	uint32_t fill, tint;
	int rotation;
	bool frameImage;
};
static_assert(offsetof(ImageState, tint) == 0x1c && offsetof(ImageState, rotation) == 0x20);

using PaintFn = void(__thiscall*)(void*);
using NameFn = const char*(__thiscall*)(void*);
using ClientPanelFn = void*(__thiscall*)(void*, unsigned int, const char*);
using ColorFn = void(__thiscall*)(void*, int, int, int, int);
using TextureFn = void(__thiscall*)(void*, int);
using RectFn = void(__thiscall*)(void*, int, int, int, int);

static HMODULE s_client;
static void** s_paintSlot;
static PaintFn s_original;
static NameFn s_name;
static ClientPanelFn s_clientPanel;
static ColorFn s_color;
static TextureFn s_texture;
static RectFn s_rect;
static void* s_surface;
static void* s_ipanel;
static bool s_bindFailed;
static thread_local bool s_stockPaint;

static bool PaintSteamHead(void* self) {
	const auto* client = reinterpret_cast<const uint8_t*>(s_client);
	if (*static_cast<void**>(self) != client + kImagePanelVtable) return false;
	const char* name = s_name(self);
	if (!name || std::strcmp(name, "Head") != 0) return false;
	const auto* head = static_cast<const uint8_t*>(self);
	const unsigned int id = *reinterpret_cast<const unsigned int*>(head + kPanelVPanelOffset);
	const unsigned int parentId = HudVguiParent(id);
	if (!parentId) return false;
	const auto* parent = static_cast<const uint8_t*>(s_clientPanel(g_ipanel, parentId, "ClientDLL"));
	if (!parent || *reinterpret_cast<void* const*>(parent) != client + kTeamPanelVtable
		|| *reinterpret_cast<void* const*>(parent + kTeamHeadOffset) != self
		|| *reinterpret_cast<const int*>(parent + kTeamNumberOffset) != 2)
		return false;
	const auto& image = *reinterpret_cast<const ImageState*>(head + kImageStateOffset);
	if (!image.image || (image.fill >> 24) || image.tile || image.tileX || image.tileY
		|| image.rotation || image.frameImage || image.scaleAmount > 0.f)
		return false;
	const int player = *reinterpret_cast<const int*>(parent + kTeamPlayerIndexOffset);
	const int tex = TabAvatarStockPlayerTex(player);
	if (tex < 0) return false;
	int wide = 0, tall = 0;
	HudVguiGetSize(id, &wide, &tall);
	if (wide <= 0 || tall <= 0) return false;
	// PaintTraverse already set this panel's viewport, clipping and alpha.
	// Use its current Surface context without acquiring a Skeeto drawing lease.
	const uint32_t color = image.tint;
	s_color(g_surf, color & 255, (color >> 8) & 255, (color >> 16) & 255, color >> 24);
	s_texture(g_surf, tex);
	s_rect(g_surf, 0, 0, wide, tall);
	return true;
}

static void __fastcall HookedImagePaint(void* self, void*) {
	if (s_stockPaint && PaintSteamHead(self)) return;
	s_original(self);
}

static bool BindNativeAvatarPaint(HMODULE module) {
	const auto* base = reinterpret_cast<const uint8_t*>(module);
	const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
	const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS32*>(base + dos->e_lfanew);
	if (nt->FileHeader.TimeDateStamp != kClientStamp
		|| nt->OptionalHeader.SizeOfImage != kClientImageSize) return false;
	constexpr uint8_t indexAndTeamWrite[]{0x89, 0xbe, 0x9c, 0x02, 0, 0, 0x5f, 0x89, 0x9e, 0x04, 0x03, 0, 0};
	constexpr uint8_t headWrite[]{0x89, 0x86, 0xdc, 0x02, 0, 0};
	constexpr uint8_t imageTest[]{0x83, 0xbe, 0x50, 0x01, 0, 0, 0};
	if (memcmp(base + 0x2c92a5, indexAndTeamWrite, sizeof(indexAndTeamWrite))
		|| memcmp(base + 0x2c9608, headWrite, sizeof(headWrite))
		|| memcmp(base + 0x3fbd4e, imageTest, sizeof(imageTest))) return false;
	auto** vtable = reinterpret_cast<void**>(const_cast<uint8_t*>(base + kImagePanelVtable));
	void* expected = const_cast<uint8_t*>(base + kImagePaintRva);
	if (vtable[kImagePaintSlot] != expected) return false;
	s_name = reinterpret_cast<NameFn>(vtable[18]);
	s_original = reinterpret_cast<PaintFn>(expected);
	s_client = module;
	if (!VtProtectWrite(&vtable[kImagePaintSlot], reinterpret_cast<void*>(&HookedImagePaint), nullptr))
		return false;
	s_paintSlot = &vtable[kImagePaintSlot];
	return true;
}

static void StopNativeAvatarPaint() {
	s_bindFailed = false;
	if (!s_paintSlot) return;
	TabAvatarClearStockPlayers();
	if (GetModuleHandleA("client.dll") == s_client
		&& *s_paintSlot == reinterpret_cast<void*>(&HookedImagePaint)
		&& !VtProtectWrite(s_paintSlot, reinterpret_cast<void*>(s_original), nullptr))
		return;
	s_paintSlot = nullptr;
}
} // namespace

bool StockHudSteamAvatarBeforePaint(bool gamePanels) {
	if (!g_optStockHudSteamAvatars || g_optPauseSampling || HudHideOptions().team
		|| g_hudPostMissionQuiet || !g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) {
		StopNativeAvatarPaint();
		return false;
	}
	if (!gamePanels && !s_paintSlot) return false;
	if (!g_engine || !EngInGame() || EngDrawingLoading() || EngGameUiVisible()) {
		StopNativeAvatarPaint();
		return false;
	}
	if (!gamePanels) return false;
	if (!g_surf || !HudVguiReady()) return false;
	if (s_surface != g_surf || s_ipanel != g_ipanel) {
		s_clientPanel = reinterpret_cast<ClientPanelFn>(VGet(g_ipanel, kIPanelGetClientPanel));
		s_color = reinterpret_cast<ColorFn>(VGet(g_surf, kVmtSurfDrawSetColor));
		s_texture = reinterpret_cast<TextureFn>(VGet(g_surf, kVmtSurfDrawSetTexture));
		s_rect = reinterpret_cast<RectFn>(VGet(g_surf, kVmtSurfDrawTexturedRect));
		if (!IsExec(reinterpret_cast<void*>(s_clientPanel)) || !IsExec(reinterpret_cast<void*>(s_color))
			|| !IsExec(reinterpret_cast<void*>(s_texture)) || !IsExec(reinterpret_cast<void*>(s_rect)))
			return false;
		s_surface = g_surf;
		s_ipanel = g_ipanel;
	}
	if (!s_paintSlot) {
		if (s_bindFailed) return false;
		HMODULE module = GetModuleHandleA("client.dll");
		if (!module) return false;
		if (!BindNativeAvatarPaint(module)) {
			s_bindFailed = true;
			return false;
		}
	}
	s_stockPaint = *s_paintSlot == reinterpret_cast<void*>(&HookedImagePaint);
	return s_stockPaint;
}

void StockHudSteamAvatarAfterPaint() {
	s_stockPaint = false;
}
