#include "platform/skeeto_vgui_panel.h"

#include "bus/skeeto_host.h"

#include <cstring>

extern void* g_surf;
void* HudVguiPaintInterface();
void HudVguiRequestRepair();

void* g_ipanel = nullptr;
bool g_hvPanelFaulted = false;

static constexpr int kIPanelSetPos = 2;
static constexpr int kIPanelGetPos = 3;
static constexpr int kIPanelSetSize = 4;
static constexpr int kIPanelGetSize = 5;
static constexpr int kIPanelSetVisible = 14;
static constexpr int kIPanelGetChild = 18;
static constexpr int kIPanelGetParent = 20;
static constexpr int kIPanelGetName = 36;
static constexpr int kIPanelGetClassName = 37;
static constexpr int kVmtEngineGetPanel = 1;

bool HudVguiReady() {
	if (!g_ipanel)
		g_ipanel = GetIface("vgui2.dll", "VGUI_Panel009");
	if (!g_ipanel) return false;
	// Factory-owned interface; revalidate a changed vtable immediately, otherwise
	// at most once a second. No VirtualQuery chain for every parked panel/Paint.
	static void* s_iface = nullptr;
	static void* s_vtable = nullptr;
	static DWORD s_at = 0;
	const DWORD now = GetTickCount();
	__try {
		void* vt = *(void**)g_ipanel;
		if (s_iface == g_ipanel && s_vtable == vt && now - s_at < 1000u) return true;
		if (!IfaceAlive(g_ipanel)) return false;
		s_iface = g_ipanel; s_vtable = vt; s_at = now;
		return true;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return false;
	}
}

void* HudVguiMethod(int slot) {
	// Observe the actual slot on every call so other plugins may replace it.
	// Executable-page validation is only repeated when its address changes.
	static void* s_methods[40]{};
	static bool s_valid[40]{};
	if (!g_ipanel || slot < 0 || slot >= 40) return nullptr;
	__try {
		void* fn = VGet(g_ipanel, slot);
		if (fn != s_methods[slot]) {
			s_methods[slot] = fn;
			s_valid[slot] = fn && IsExec(fn);
		}
		if (s_valid[slot]) return fn;
	} __except (EXCEPTION_EXECUTE_HANDLER) {}
	g_hvPanelFaulted = true;
	return nullptr;
}

unsigned int HudVguiEnginePanel(int type) {
	void* ev = HudVguiPaintInterface();
	if (!ev || !IfaceAlive(ev)) return 0;
	using Fn = unsigned int(__thiscall*)(void*, int);
	auto fn = (Fn)VGet(ev, kVmtEngineGetPanel);
	if (!fn || !IsExec((void*)fn)) return 0;
	__try {
		return fn(ev, type);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return 0;
	}
}

unsigned int HudVguiEmbedded() {
	if (!g_surf)
		g_surf = GetIface("vguimatsurface.dll", "VGUI_Surface031");
	if (!g_surf || !IfaceAlive(g_surf)) return 0;
	using Fn = unsigned int(__thiscall*)(void*);
	auto fn = (Fn)VGet(g_surf, kSurfGetEmbeddedPanel);
	if (!fn || !IsExec((void*)fn)) return 0;
	__try {
		return fn(g_surf);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		return 0;
	}
}

static const char* HudVguiSafeStr(const char* n) {
	if (!n || !PtrCommitted(n)) return "";
	if ((unsigned char)n[0] < 32 && n[0] != 0) return "";
	return n;
}

const char* HudVguiName(unsigned int p) {
	if (!p || !g_ipanel) return "";
	using Fn = const char*(__thiscall*)(void*, unsigned int);
	auto fn = (Fn)HudVguiMethod(kIPanelGetName);
	if (!fn) return "";
	__try {
		return HudVguiSafeStr(fn(g_ipanel, p));
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return "";
	}
}

const char* HudVguiClass(unsigned int p) {
	if (!p || !g_ipanel) return "";
	using Fn = const char*(__thiscall*)(void*, unsigned int);
	auto fn = (Fn)HudVguiMethod(kIPanelGetClassName);
	if (!fn) return "";
	__try {
		return HudVguiSafeStr(fn(g_ipanel, p));
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return "";
	}
}

int HudVguiChildCount(unsigned int p) {
	if (!p || !g_ipanel) return 0;
	using Fn = int(__thiscall*)(void*, unsigned int);
	auto fn = (Fn)HudVguiMethod(kIPanelGetChildCount);
	if (!fn) return 0;
	int n = 0;
	__try {
		n = fn(g_ipanel, p);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return 0;
	}
	if (n < 0 || n > 1024) return 0;
	return n;
}

unsigned int HudVguiChild(unsigned int p, int i) {
	if (!p || !g_ipanel || i < 0) return 0;
	using Fn = unsigned int(__thiscall*)(void*, unsigned int, int);
	auto fn = (Fn)HudVguiMethod(kIPanelGetChild);
	if (!fn) return 0;
	__try {
		return fn(g_ipanel, p, i);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return 0;
	}
}

int HudVguiFillKids(unsigned int root, unsigned int* out, int maxOut) {
	if (!root || !out || maxOut <= 0) return 0;
	const int c = HudVguiChildCount(root);
	if (c <= 0) return 0;
	const int n = c > maxOut ? maxOut : c;
	int got = 0;
	for (int i = 0; i < n; ++i) {
		const unsigned int ch = HudVguiChild(root, i);
		if (!ch) continue;
		out[got++] = ch;
	}
	return got;
}

unsigned int HudVguiParent(unsigned int p) {
	if (!p || !g_ipanel) return 0;
	using Fn = unsigned int(__thiscall*)(void*, unsigned int);
	auto fn = (Fn)HudVguiMethod(kIPanelGetParent);
	if (!fn) return 0;
	__try {
		return fn(g_ipanel, p);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return 0;
	}
}

void HudVguiSetVisible(unsigned int p, bool vis) {
	if (!p || !g_ipanel) return;
	using Fn = void(__thiscall*)(void*, unsigned int, bool);
	auto fn = (Fn)HudVguiMethod(kIPanelSetVisible);
	if (!fn) return;
	__try {
		fn(g_ipanel, p, vis);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return;
	}
}

void HudVguiGetPos(unsigned int p, int* x, int* y) {
	if (!p || !g_ipanel || !x || !y) return;
	using Fn = void(__thiscall*)(void*, unsigned int, int&, int&);
	auto fn = (Fn)HudVguiMethod(kIPanelGetPos);
	if (!fn) return;
	__try {
		fn(g_ipanel, p, *x, *y);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return;
	}
}

void HudVguiSetPos(unsigned int p, int x, int y) {
	if (!p || !g_ipanel) return;
	using Fn = void(__thiscall*)(void*, unsigned int, int, int);
	auto fn = (Fn)HudVguiMethod(kIPanelSetPos);
	if (!fn) return;
	__try {
		fn(g_ipanel, p, x, y);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return;
	}
}

void HudVguiSetSize(unsigned int p, int w, int h) {
	if (!p || !g_ipanel) return;
	using Fn = void(__thiscall*)(void*, unsigned int, int, int);
	auto fn = (Fn)HudVguiMethod(kIPanelSetSize);
	if (!fn) return;
	__try {
		fn(g_ipanel, p, w, h);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return;
	}
}

void HudVguiGetSize(unsigned int p, int* w, int* h) {
	if (!p || !g_ipanel || !w || !h) return;
	using Fn = void(__thiscall*)(void*, unsigned int, int&, int&);
	auto fn = (Fn)HudVguiMethod(kIPanelGetSize);
	if (!fn) return;
	__try {
		fn(g_ipanel, p, *w, *h);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return;
	}
}

bool HudVguiIsVisible(unsigned int p) {
	if (!p || !g_ipanel) return false;
	using Fn = bool(__thiscall*)(void*, unsigned int);
	auto fn = (Fn)HudVguiMethod(kIPanelIsVisible);
	if (!fn) return false;
	__try {
		return fn(g_ipanel, p);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return false;
	}
}

static uint32_t HudVguiIdentityHash(uint32_t h, const char* s) {
	// Engine-owned strings are normally short and stable, but a stale VPANEL may
	// return a dangling pointer. Keep both the read and the walk bounded.
	for (int i = 0; s && *s && i < 128; ++s, ++i) {
		unsigned char c = (unsigned char)*s;
		if (c >= 'A' && c <= 'Z') c = (unsigned char)(c - 'A' + 'a');
		h = (h ^ c) * 16777619u;
	}
	return (h ^ 0xFFu) * 16777619u;
}

uint32_t HudVguiPanelIdentity(unsigned int p) {
	if (!p) return 0;
	__try {
		const char* name = HudVguiName(p);
		if (g_hvPanelFaulted) return 0;
		uint32_t h = HudVguiIdentityHash(2166136261u, name);
		const char* cls = HudVguiClass(p);
		if (g_hvPanelFaulted) return 0;
		h = HudVguiIdentityHash(h, cls);
		return ((name && name[0]) || (cls && cls[0])) ? h : 0;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		g_hvPanelFaulted = true;
		return 0;
	}
}

static unsigned int g_hvChapterVisibleCalls = 0;
static unsigned int g_hvChapterIdentityDrops = 0;
static unsigned int g_hvIdentityDropsTotal = 0;

HudVguiBagDiagnostics HudVguiBagCounters() {
	return {g_hvChapterVisibleCalls, g_hvChapterIdentityDrops, g_hvIdentityDropsTotal};
}

void HudVguiResetChapterBagCounters() {
	g_hvChapterVisibleCalls = 0;
	g_hvChapterIdentityDrops = 0;
}

void HudVguiBagClear(HudVguiBag* b) {
	if (!b) return;
	memset(b, 0, sizeof(*b));
}

static void HudVguiBagDropAt(HudVguiBag* b, int at) {
	if (!b || at < 0 || at >= b->n) return;
	for (int i = at; i + 1 < b->n; ++i) {
		b->pan[i] = b->pan[i + 1];
		b->identity[i] = b->identity[i + 1];
		b->x[i] = b->x[i + 1];
		b->y[i] = b->y[i + 1];
		b->w[i] = b->w[i + 1];
		b->h[i] = b->h[i + 1];
		b->saved[i] = b->saved[i + 1];
		b->parked[i] = b->parked[i + 1];
		b->wasVisible[i] = b->wasVisible[i + 1];
	}
	--b->n;
	const int last = b->n;
	b->pan[last] = 0;
	b->identity[last] = 0;
	b->x[last] = b->y[last] = b->w[last] = b->h[last] = 0;
	b->saved[last] = false;
	b->parked[last] = false;
	b->wasVisible[last] = false;
}

static bool HudVguiBagValidateAt(HudVguiBag* b, int at) {
	const uint32_t current = HudVguiPanelIdentity(b->pan[at]);
	if (!g_hvPanelFaulted && current && current == b->identity[at]) return true;
	HudVguiBagDropAt(b, at);
	++g_hvChapterIdentityDrops;
	++g_hvIdentityDropsTotal;
	HudVguiRequestRepair();
	return false;
}

void HudVguiBagAdd(HudVguiBag* b, unsigned int p) {
	if (!b || !p || b->n >= kHudVguiBagMax) return;
	for (int i = 0; i < b->n; ++i)
		if (b->pan[i] == p) return;
	const uint32_t identity = HudVguiPanelIdentity(p);
	if (!identity) return;
	b->pan[b->n] = p;
	b->identity[b->n] = identity;
	++b->n;
}

bool HudVguiBagCheckCached(HudVguiBag* b, int at) {
	const unsigned int p = b->pan[at];
	const uint32_t expected = b->identity[at];
	const uint32_t current = HudVguiPanelIdentity(p);
	if (g_hvPanelFaulted) { HudVguiBagDropAt(b, at); return false; }
	if (current && current == expected) return true;
	HudVguiBagDropAt(b, at);
	++g_hvChapterIdentityDrops;
	++g_hvIdentityDropsTotal;
	HudVguiRequestRepair();
	Log("hud vgui stale/aliased panel dropped pan=%u expected=%08X current=%08X",
		p, (unsigned)expected, (unsigned)current);
	return false;
}

bool HudVguiBagKeepOwned(HudVguiBag* b) {
	for (int i = 0; i < b->n;) {
		if (!b->saved[i] && !b->parked[i]) HudVguiBagDropAt(b, i);
		else ++i;
	}
	return b->n > 0;
}

void HudVguiApplyBag(HudVguiBag* b, bool hide) {
	if (!b) return;
	for (int i = 0; i < b->n;) {
		const unsigned int p = b->pan[i];
		if (!p) { HudVguiBagDropAt(b, i); continue; }
		if (!hide && !b->parked[i] && !b->saved[i]) { ++i; continue; }
		int cx = 0, cy = 0;
		HudVguiGetPos(p, &cx, &cy);
		if (g_hvPanelFaulted) { HudVguiBagDropAt(b, i); return; }
		const bool visible = HudVguiIsVisible(p);
		if (g_hvPanelFaulted) { HudVguiBagDropAt(b, i); return; }
		if (hide) {
			// Do not adopt a panel already parked by the game or another mod.
			if (!b->saved[i] && (cx <= -2000 || cy <= -2000)) { ++i; continue; }
			const bool move = cx > -2000 || cy > -2000;
			// The rotating canary is cheap for stable parked panels. Every actual
			// mutation additionally verifies identity, even between canary ticks.
			if ((!b->saved[i] || move || visible) && !HudVguiBagValidateAt(b, i)) {
				if (g_hvPanelFaulted) return;
				continue;
			}
			if (!b->saved[i]) {
				b->wasVisible[i] = visible;
				b->saved[i] = true;
			}
			if (move) {
				// Retain the latest native layout rather than the first map's layout.
				b->x[i] = cx; b->y[i] = cy;
				HudVguiSetPos(p, -8000, -8000);
				if (g_hvPanelFaulted) { HudVguiBagDropAt(b, i); return; }
			}
			if (visible) {
				HudVguiSetVisible(p, false);
				++g_hvChapterVisibleCalls;
				if (g_hvPanelFaulted) { HudVguiBagDropAt(b, i); return; }
			}
			b->parked[i] = true;
		} else {
			if (!HudVguiBagValidateAt(b, i)) {
				if (g_hvPanelFaulted) return;
				continue;
			}
			// Restore only state we still own. A native/mod relayout takes priority;
			// SetSize was never part of hiding and must not run during restoration.
			if (b->saved[i] && cx == -8000 && cy == -8000) {
				HudVguiSetPos(p, b->x[i], b->y[i]);
				if (g_hvPanelFaulted) { HudVguiBagDropAt(b, i); return; }
				if (visible != b->wasVisible[i]) {
					HudVguiSetVisible(p, b->wasVisible[i]);
					++g_hvChapterVisibleCalls;
					if (g_hvPanelFaulted) { HudVguiBagDropAt(b, i); return; }
				}
			}
			b->parked[i] = false;
			b->saved[i] = false;
		}
		++i;
	}
}

bool HudVguiBagIdle(const HudVguiBag* b, bool hide) {
	if (!b) return true;
	if (!hide) {
		for (int i = 0; i < b->n; ++i) {
			if (b->parked[i] || b->saved[i]) return false;
		}
		return true;
	}
	if (b->n <= 0) return true;
	for (int i = 0; i < b->n; ++i) {
		if (b->pan[i] && !b->parked[i]) return false;
	}
	return true;
}
