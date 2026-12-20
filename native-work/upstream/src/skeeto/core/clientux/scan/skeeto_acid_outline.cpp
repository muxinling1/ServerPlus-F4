#include "clientux/scan/skeeto_acid_outline.h"
#include "shared/skeeto_acid_externs.h"
#include "settings/skeeto_settings_registry.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_ui_text.h"
#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>

// =============================================================================
// Skeetoscript: client-side spit acid range estimate (insect_swarm / DT_Inferno)
// Scan+Paint on Paint thread only. Feature OFF => O(1) early-out, no scan/draw.
// =============================================================================
static constexpr int kAcidOutlineRadii[] = { 60, 75, 90, 105 };
static constexpr int kAcidOutlineRadiiN = 4;
static constexpr DWORD kAcidOutlineActiveScanMs = 200; // refresh known active acid at 5 Hz
static constexpr DWORD kAcidOutlineIdleScanMs = 300;   // less discovery work when no pool is known
static constexpr int kAcidOutlineMaxPools = 8;
static constexpr int kAcidOutlineMaxNodesTotal = 128;
static constexpr int kAcidOutlineSegs = 20;
static constexpr int kAcidOutlineSegCap = 600;
static constexpr float kAcidOutlineDistCap = 1500.f;
static constexpr float kAcidOutlineLift = 3.f;
static constexpr float kAcidOutlineTau = 6.28318530718f;
static_assert(kAcidOutlineColorCount == 12, "shared outline color wrap uses 0..11");
static constexpr int kAcidOutlineColors[kAcidOutlineColorCount][3] = {
	{ 20, 230, 80 },    // green (old 170,220,40 read as yellow in-game)
	{ 0, 220, 255 },    // cyan
	{ 70, 150, 255 },   // blue
	{ 255, 215, 45 },   // yellow
	{ 255, 130, 35 },   // orange
	{ 255, 70, 70 },    // red
	{ 245, 70, 220 },   // magenta
	{ 245, 245, 245 },  // white
	{ 170, 220, 40 },   // lime (previous default)
	{ 0, 200, 165 },    // teal
	{ 155, 85, 255 },   // purple
	{ 255, 115, 170 },  // pink
};

static int g_offAcidFireCount = -1;
static int g_offAcidFireX = -1;
static int g_offAcidFireY = -1;
static int g_offAcidFireZ = -1;
static int g_offAcidFireStride = 4;
static int g_offAcidOrigin = -1;
static bool g_acidOutlineResolveTried = false;
static bool g_acidOutlineResolveOk = false;
static bool g_acidOutlineProbed = false;

struct AcidOutlineNode { float x, y, z; };
struct AcidOutlineSeg { float ax, ay, az, bx, by, bz; };
struct AcidOutlinePool {
	int entIdx;
	int n;
	AcidOutlineNode nodes[64];
};
static AcidOutlinePool g_acidOutlinePools[kAcidOutlineMaxPools];
static int g_acidOutlinePoolN = 0;
static int g_acidOutlineNodeTotal = 0;
static DWORD g_acidOutlineScanAt = 0;
static AcidOutlineSeg g_acidOutlineSegs[kAcidOutlineSegCap];
static int g_acidOutlineSegN = 0;
static unsigned long long g_acidOutlineGeomHash = 0;
static int g_acidOutlineKnownIdx[kAcidOutlineMaxPools];
static int g_acidOutlineKnownN = 0;
static int g_acidOutlineDiscoverCursor = 1;
static ClientClass* g_acidOutlineSwarmCC = nullptr; // InsectSwarm only; pointer compare in discovery
static constexpr int kAcidOutlineDiscoverPassTicks = 5; // max-index discovery: 1s active, 1.5s idle

bool AcidOutlineWanted() {
	return g_optClientAcidOutline && SkeetoFeaturesOn();
}

void ClientUxAcidOutlineClear() {
	g_acidOutlinePoolN = 0;
	g_acidOutlineNodeTotal = 0;
	g_acidOutlineSegN = 0;
	g_acidOutlineGeomHash = 0;
	g_acidOutlineKnownN = 0;
	g_acidOutlineScanAt = 0;
	g_acidOutlineDiscoverCursor = 1;
}

bool AcidOutlineSetEnabled(bool on) {
	if (g_optClientAcidOutline == on) return false;
	g_optClientAcidOutline = on;
	if (!on) ClientUxAcidOutlineClear();
	return true;
}

int AcidOutlineNormRadius(int r) {
	int best = kAcidOutlineRadii[1], bestD = 1 << 30;
	for (int i = 0; i < kAcidOutlineRadiiN; ++i) {
		const int d = r - kAcidOutlineRadii[i];
		const int ad = d < 0 ? -d : d;
		if (ad < bestD) { bestD = ad; best = kAcidOutlineRadii[i]; }
	}
	return best;
}

int AcidOutlineNormColor(int color) {
	if (color < 0) return 0;
	if (color >= kAcidOutlineColorCount) return kAcidOutlineColorCount - 1;
	return color;
}

COLORREF AcidOutlineColorRgb(int color) {
	color = AcidOutlineNormColor(color);
	return RGB(kAcidOutlineColors[color][0], kAcidOutlineColors[color][1], kAcidOutlineColors[color][2]);
}

const wchar_t* AcidOutlineColorName(int color) {
	switch (AcidOutlineNormColor(color)) {
	case 1: return UiText(UiId::AcidOutlineColorCyan, L"青色");
	case 2: return UiText(UiId::AcidOutlineColorBlue, L"蓝色");
	case 3: return UiText(UiId::AcidOutlineColorYellow, L"黄色");
	case 4: return UiText(UiId::AcidOutlineColorOrange, L"橙色");
	case 5: return UiText(UiId::AcidOutlineColorRed, L"红色");
	case 6: return UiText(UiId::AcidOutlineColorMagenta, L"洋红");
	case 7: return UiText(UiId::AcidOutlineColorWhite, L"白色");
	case 8: return UiText(UiId::AcidOutlineColorLime, L"黄绿");
	case 9: return UiText(UiId::AcidOutlineColorTeal, L"青绿");
	case 10: return UiText(UiId::AcidOutlineColorPurple, L"紫色");
	case 11: return UiText(UiId::AcidOutlineColorPink, L"粉色");
	default: return UiText(UiId::AcidOutlineColorGreen, L"绿色");
	}
}

void MenuCycleAcidOutlineRadius(int dir) {
	int idx = 1;
	for (int i = 0; i < kAcidOutlineRadiiN; ++i) {
		if (kAcidOutlineRadii[i] == g_optClientAcidOutlineRadius) { idx = i; break; }
	}
	idx = (idx + (dir >= 0 ? 1 : kAcidOutlineRadiiN - 1)) % kAcidOutlineRadiiN;
	g_optClientAcidOutlineRadius = kAcidOutlineRadii[idx];
	g_acidOutlineGeomHash = 0;
	SaveSettings();
	Log("menu: clientAcidOutlineRadius=%d", g_optClientAcidOutlineRadius);
	EngClientCmd("play buttons/button14");
}

void MenuCycleAcidOutlineWidth() {
	int w = g_optClientAcidOutlineWidth;
	w = (w < 1 || w >= 4) ? 1 : w + 1;
	g_optClientAcidOutlineWidth = w;
	SaveSettings();
	Log("menu: clientAcidOutlineWidth=%d", g_optClientAcidOutlineWidth);
	EngClientCmd("play buttons/button14");
}

void MenuCycleAcidOutlineColor() {
	g_optClientAcidOutlineColor = (AcidOutlineNormColor(g_optClientAcidOutlineColor) + 1)
		% kAcidOutlineColorCount;
	SaveSettings();
	Log("menu: clientAcidOutlineColor=%d", g_optClientAcidOutlineColor);
	EngClientCmd("play buttons/button14");
}

static int AcidOutlineArrayOff(RecvTable* table, const char* baseName, int* strideOut) {
	if (!table || !baseName) return -1;
	char named[64];
	_snprintf_s(named, sizeof(named), _TRUNCATE, "%s[0]", baseName);
	int off = FindOffset(table, named);
	uint8_t* prop = FindRecvProp(table, named);
	if (off < 0) {
		off = FindOffset(table, baseName);
		prop = FindRecvProp(table, baseName);
	}
	if (off < 0) return -1;
	int stride = 4;
	if (prop) {
		const int s = *(int*)(prop + 0x30); // RecvProp::m_ElementStride
		if (s >= 4 && s <= 32) stride = s;
	}
	if (strideOut) *strideOut = stride;
	return off;
}

static void AcidOutlineTryResolveTable(RecvTable* table) {
	if (!table || g_acidOutlineResolveOk) return;
	int stride = 4;
	const int fireCount = FindOffset(table, "m_fireCount");
	const int fireX = AcidOutlineArrayOff(table, "m_fireXDelta", &stride);
	const int fireY = AcidOutlineArrayOff(table, "m_fireYDelta", nullptr);
	const int fireZ = AcidOutlineArrayOff(table, "m_fireZDelta", nullptr);
	const int origin = FindOffset(table, "m_vecOrigin");
	if (fireCount < 0 || fireX < 0 || fireY < 0 || fireZ < 0) return;
	if (fireCount > 0x4000 || fireX > 0x4000 || fireY > 0x4000 || fireZ > 0x4000) return;
	g_offAcidFireCount = fireCount;
	g_offAcidFireX = fireX;
	g_offAcidFireY = fireY;
	g_offAcidFireZ = fireZ;
	g_offAcidFireStride = stride;
	if (origin >= 0 && origin <= 0x4000) g_offAcidOrigin = origin;
	else if (g_offOrigin >= 0) g_offAcidOrigin = g_offOrigin;
	g_acidOutlineResolveOk = (g_offAcidOrigin >= 0);
}

static void AcidOutlineEnsureResolved() {
	if (g_acidOutlineResolveTried) return;
	g_acidOutlineResolveTried = true;
	void* bc = GetIface("client.dll", "VClient016");
	if (!bc) return;
	using Fn = ClientClass*(__thiscall*)(void*);
	auto getCc = (Fn)VGet(bc, 7);
	if (!getCc || !IsExec((void*)getCc)) return;
	ClientClass* insectCc = nullptr;
	ClientClass* infernoCc = nullptr;
	for (ClientClass* cc = getCc(bc); cc; cc = cc->next) {
		if (!cc->name || !cc->table) continue;
		const bool insect = strstr(cc->name, "InsectSwarm")
			|| (cc->table->name && strstr(cc->table->name, "InsectSwarm"));
		const bool inferno = strstr(cc->name, "Inferno")
			|| (cc->table->name && strstr(cc->table->name, "Inferno"));
		if (insect && !insectCc) insectCc = cc;
		if (inferno && !infernoCc) infernoCc = cc;
	}
	// Offsets may live on DT_Inferno; entity identity for spit must be InsectSwarm.
	ClientClass* offCc = insectCc ? insectCc : infernoCc;
	if (offCc) AcidOutlineTryResolveTable(offCc->table);
	if (g_acidOutlineResolveOk) {
		g_acidOutlineSwarmCC = insectCc; // may be null if only Inferno offsets resolved
		Log("[SpitOutline] resolved class=%s table=%s swarmCC=%p count=%d x=%d y=%d z=%d stride=%d origin=%d",
			offCc->name, offCc->table->name ? offCc->table->name : "?",
			(void*)g_acidOutlineSwarmCC,
			g_offAcidFireCount, g_offAcidFireX, g_offAcidFireY, g_offAcidFireZ,
			g_offAcidFireStride, g_offAcidOrigin);
	}
}

ClientClass* EntClientClass(int i) {
	if (i <= 0 || i >= 2048) return nullptr;
	void* net = EntNetworkable(i);
	if (!net || !IfaceAlive(net)) return nullptr;
	using Fn = ClientClass*(__thiscall*)(void*);
	auto fn = (Fn)VGet(net, 1);
	if (!fn || !IsExec((void*)fn)) return nullptr;
	__try {
		ClientClass* cc = fn(net);
		return (cc && PtrCommitted(cc)) ? cc : nullptr;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		skmem::NoteFault((uintptr_t)_ReturnAddress());
		return nullptr;
	}
}

// Cheap per-index gate for discovery: one vcall + pointer compare (no strstr).
static bool AcidOutlineIsSwarmEnt(int entIdx) {
	if (!g_acidOutlineSwarmCC) return false;
	ClientClass* cc = EntClientClass(entIdx);
	return cc == g_acidOutlineSwarmCC;
}

static bool AcidOutlineKnownHas(int entIdx) {
	for (int i = 0; i < g_acidOutlineKnownN; ++i)
		if (g_acidOutlineKnownIdx[i] == entIdx) return true;
	return false;
}

static unsigned long long AcidOutlineHashMix(unsigned long long h, unsigned long long v) {
	h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
	return h;
}

static unsigned long long AcidOutlineMakeGeomHash(int radius) {
	unsigned long long h = 0xcbf29ce484222325ULL;
	h = AcidOutlineHashMix(h, (unsigned long long)radius);
	h = AcidOutlineHashMix(h, (unsigned long long)g_acidOutlinePoolN);
	h = AcidOutlineHashMix(h, (unsigned long long)g_acidOutlineNodeTotal);
	for (int p = 0; p < g_acidOutlinePoolN; ++p) {
		const AcidOutlinePool& pool = g_acidOutlinePools[p];
		h = AcidOutlineHashMix(h, (unsigned long long)pool.entIdx);
		h = AcidOutlineHashMix(h, (unsigned long long)pool.n);
		// Mix every node (quantized). First-node-only hash missed expansions that
		// kept the same seed and count.
		for (int i = 0; i < pool.n; ++i) {
			h = AcidOutlineHashMix(h, (unsigned long long)(int)(pool.nodes[i].x + (pool.nodes[i].x >= 0.f ? 0.5f : -0.5f)));
			h = AcidOutlineHashMix(h, (unsigned long long)(int)(pool.nodes[i].y + (pool.nodes[i].y >= 0.f ? 0.5f : -0.5f)));
			h = AcidOutlineHashMix(h, (unsigned long long)(int)(pool.nodes[i].z + (pool.nodes[i].z >= 0.f ? 0.5f : -0.5f)));
		}
	}
	return h;
}

static bool AcidOutlineSegInsideOther(const AcidOutlineNode* nodes, int n, int self,
	float mx, float my, float radius) {
	const float r2 = radius * radius * 0.98f;
	for (int j = 0; j < n; ++j) {
		if (j == self) continue;
		const float dx = mx - nodes[j].x;
		const float dy = my - nodes[j].y;
		if (dx * dx + dy * dy < r2) return true;
	}
	return false;
}

static void AcidOutlineRebuildWorldSegs(float radius) {
	g_acidOutlineSegN = 0;
	if (g_acidOutlinePoolN <= 0 || g_acidOutlineNodeTotal <= 0 || radius <= 0.f) return;

	// Flatten nodes across pools for merge tests within the same spit cloud.
	AcidOutlineNode flat[kAcidOutlineMaxNodesTotal];
	int flatN = 0;
	for (int p = 0; p < g_acidOutlinePoolN && flatN < kAcidOutlineMaxNodesTotal; ++p) {
		const AcidOutlinePool& pool = g_acidOutlinePools[p];
		for (int i = 0; i < pool.n && flatN < kAcidOutlineMaxNodesTotal; ++i)
			flat[flatN++] = pool.nodes[i];
	}
	if (flatN <= 0) return;

	for (int i = 0; i < flatN && g_acidOutlineSegN < kAcidOutlineSegCap; ++i) {
		float prevWx = 0.f, prevWy = 0.f, prevWz = 0.f;
		bool havePrev = false;
		for (int s = 0; s <= kAcidOutlineSegs && g_acidOutlineSegN < kAcidOutlineSegCap; ++s) {
			const float a = kAcidOutlineTau * (float)s / (float)kAcidOutlineSegs;
			const float wx = flat[i].x + radius * cosf(a);
			const float wy = flat[i].y + radius * sinf(a);
			const float wz = flat[i].z + kAcidOutlineLift;
			if (havePrev) {
				const float mx = 0.5f * (prevWx + wx);
				const float my = 0.5f * (prevWy + wy);
				if (!AcidOutlineSegInsideOther(flat, flatN, i, mx, my, radius)) {
					AcidOutlineSeg& seg = g_acidOutlineSegs[g_acidOutlineSegN++];
					seg.ax = prevWx; seg.ay = prevWy; seg.az = prevWz;
					seg.bx = wx; seg.by = wy; seg.bz = wz;
				}
			}
			prevWx = wx; prevWy = wy; prevWz = wz;
			havePrev = true;
		}
	}
}

static bool AcidOutlineFillPool(int entIdx, AcidOutlinePool* out, int* ioNodeTotal) {
	if (!out || !ioNodeTotal) return false;
	void* e = EntGet(entIdx);
	if (!e || !EntReadable(e)) return false;
	if (!AcidOutlineIsSwarmEnt(entIdx)) return false;
	const char* cn = (g_acidOutlineSwarmCC && g_acidOutlineSwarmCC->name) ? g_acidOutlineSwarmCC->name : "?";
	const int fireCount = *(int*)((uint8_t*)e + g_offAcidFireCount);
	if (fireCount <= 0 || fireCount > 64) return false;
	const float* origin = (const float*)((uint8_t*)e + g_offAcidOrigin);
	if (!EntReadable((void*)origin)) return false;

	out->entIdx = entIdx;
	out->n = 0;
	for (int k = 0; k < fireCount && *ioNodeTotal < kAcidOutlineMaxNodesTotal; ++k) {
		const int* xd = (const int*)((uint8_t*)e + g_offAcidFireX + k * g_offAcidFireStride);
		const int* yd = (const int*)((uint8_t*)e + g_offAcidFireY + k * g_offAcidFireStride);
		const int* zd = (const int*)((uint8_t*)e + g_offAcidFireZ + k * g_offAcidFireStride);
		if (!EntReadable((void*)xd) || !EntReadable((void*)yd) || !EntReadable((void*)zd))
			break;
		out->nodes[out->n].x = origin[0] + (float)xd[0];
		out->nodes[out->n].y = origin[1] + (float)yd[0];
		out->nodes[out->n].z = origin[2] + (float)zd[0];
		++out->n;
		++(*ioNodeTotal);
	}
	if (out->n <= 0) return false;

	if (!g_acidOutlineProbed) {
		g_acidOutlineProbed = true;
		Log("[SpitOutline]: class=%s countOff=%d xOff=%d yOff=%d zOff=%d stride=%d originOff=%d fireCount=%d",
			cn ? cn : "?", g_offAcidFireCount, g_offAcidFireX, g_offAcidFireY, g_offAcidFireZ,
			g_offAcidFireStride, g_offAcidOrigin, fireCount);
		const int show = out->n < 3 ? out->n : 3;
		for (int s = 0; s < show; ++s) {
			const int* xs = (const int*)((uint8_t*)e + g_offAcidFireX + s * g_offAcidFireStride);
			const int* ys = (const int*)((uint8_t*)e + g_offAcidFireY + s * g_offAcidFireStride);
			const int* zs = (const int*)((uint8_t*)e + g_offAcidFireZ + s * g_offAcidFireStride);
			Log("[SpitOutline]: delta[%d]=(%d,%d,%d) node=(%.1f,%.1f,%.1f)",
				s, xs[0], ys[0], zs[0], out->nodes[s].x, out->nodes[s].y, out->nodes[s].z);
		}
	}
	return true;
}

void ClientUxAcidOutlineScanTick() {
	if (!AcidOutlineWanted()) {
		if (g_acidOutlinePoolN || g_acidOutlineNodeTotal || g_acidOutlineSegN)
			ClientUxAcidOutlineClear();
		return;
	}
	const DWORD now = GetTickCount();
	const DWORD scanInterval = g_acidOutlinePoolN > 0
		? kAcidOutlineActiveScanMs : kAcidOutlineIdleScanMs;
	if (g_acidOutlineScanAt && (LONG)(now - g_acidOutlineScanAt) < (LONG)scanInterval)
		return;
	g_acidOutlineScanAt = now;
	if (!g_run.load(std::memory_order_relaxed) || !g_engine || !EngInGame() || !g_entlist) {
		ClientUxAcidOutlineClear();
		g_acidOutlineScanAt = now;
		return;
	}

	AcidOutlineEnsureResolved();
	if (!g_acidOutlineResolveOk) {
		ClientUxAcidOutlineClear();
		g_acidOutlineScanAt = now;
		return;
	}

	int hi = EntHighestIndex();
	if (hi > 2048) hi = 2048;
	if (hi < 1) {
		ClientUxAcidOutlineClear();
		g_acidOutlineScanAt = now;
		return;
	}

	AcidOutlinePool localPools[kAcidOutlineMaxPools];
	int localN = 0;
	int localNodes = 0;

	// Re-validate remembered insect_swarm indices only (no full-table walk).
	for (int i = 0; i < g_acidOutlineKnownN && localN < kAcidOutlineMaxPools; ++i) {
		const int entIdx = g_acidOutlineKnownIdx[i];
		if (entIdx < 1 || entIdx > hi) continue;
		AcidOutlinePool pool{};
		if (!AcidOutlineFillPool(entIdx, &pool, &localNodes)) continue;
		localPools[localN++] = pool;
	}

	// Incremental discovery: scale slice so one full pass finishes in <= PassTicks (~1s).
	int cursor = g_acidOutlineDiscoverCursor;
	if (cursor < 1 || cursor > hi) cursor = 1;
	int slice = (hi + kAcidOutlineDiscoverPassTicks - 1) / kAcidOutlineDiscoverPassTicks;
	if (slice < 128) slice = 128;
	if (slice > 512) slice = 512;
	for (int step = 0; step < slice; ++step) {
		const int entIdx = cursor;
		++cursor;
		if (cursor > hi) cursor = 1;
		if (localN >= kAcidOutlineMaxPools) continue;
		bool already = false;
		for (int k = 0; k < localN; ++k) {
			if (localPools[k].entIdx == entIdx) { already = true; break; }
		}
		if (already) continue;
		// Cheap reject before FillPool property reads.
		if (!AcidOutlineIsSwarmEnt(entIdx)) continue;
		AcidOutlinePool pool{};
		if (!AcidOutlineFillPool(entIdx, &pool, &localNodes)) continue;
		localPools[localN++] = pool;
	}
	g_acidOutlineDiscoverCursor = cursor;

	g_acidOutlinePoolN = localN;
	g_acidOutlineNodeTotal = localNodes;
	for (int p = 0; p < localN; ++p)
		g_acidOutlinePools[p] = localPools[p];

	g_acidOutlineKnownN = localN;
	for (int p = 0; p < localN; ++p)
		g_acidOutlineKnownIdx[p] = localPools[p].entIdx;

	if (localN <= 0 || localNodes <= 0) {
		g_acidOutlineSegN = 0;
		g_acidOutlineGeomHash = 0;
		return;
	}

	const int radiusI = AcidOutlineNormRadius(g_optClientAcidOutlineRadius);
	const unsigned long long hash = AcidOutlineMakeGeomHash(radiusI);
	if (hash != g_acidOutlineGeomHash || g_acidOutlineSegN <= 0) {
		AcidOutlineRebuildWorldSegs((float)radiusI);
		g_acidOutlineGeomHash = hash;
	}
}

// Screen-space thick line: w parallel 1px lines offset across the minor axis.
static void SurfThickLine(int x0, int y0, int x1, int y1, int w) {
	if (w <= 1) { SurfLine(x0, y0, x1, y1); return; }
	const int adx = x1 > x0 ? x1 - x0 : x0 - x1;
	const int ady = y1 > y0 ? y1 - y0 : y0 - y1;
	const bool steep = ady > adx;
	const int lo = -(w - 1) / 2;
	for (int k = 0; k < w; ++k) {
		const int o = lo + k;
		if (steep) SurfLine(x0 + o, y0, x1 + o, y1);
		else SurfLine(x0, y0 + o, x1, y1 + o);
	}
}

void ClientUxAcidOutlinePaint() {
	if (!AcidOutlineWanted()) return;
	if (!g_run.load(std::memory_order_relaxed)) return;
	if (g_acidOutlineSegN <= 0) return;
	if (!g_acidOutlineResolveOk) return;

	float eye[3]{};
	const bool haveEye = LocalEyePos(eye);
	const float distCap2 = kAcidOutlineDistCap * kAcidOutlineDistCap;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 8 || sh < 8) return;

	const int segN = g_acidOutlineSegN < kAcidOutlineSegCap ? g_acidOutlineSegN : kAcidOutlineSegCap;
	// Hard per-frame cap: shadow + stroke = 2*w SurfLine per segment, <= 2400 lines total.
	int lineW = g_optClientAcidOutlineWidth < 1 ? 1 : (g_optClientAcidOutlineWidth > 4 ? 4 : g_optClientAcidOutlineWidth);
	const COLORREF rgb = AcidOutlineColorRgb(g_optClientAcidOutlineColor);
	if (segN > 0 && segN * 2 * lineW > 2400) {
		lineW = 2400 / (2 * segN);
		if (lineW < 1) lineW = 1;
	}
	for (int i = 0; i < segN; ++i) {
		const AcidOutlineSeg& seg = g_acidOutlineSegs[i];
		if (haveEye) {
			const float mx = 0.5f * (seg.ax + seg.bx) - eye[0];
			const float my = 0.5f * (seg.ay + seg.by) - eye[1];
			const float mz = 0.5f * (seg.az + seg.bz) - eye[2];
			if (mx * mx + my * my + mz * mz > distCap2) continue;
		}
		float sx0 = 0.f, sy0 = 0.f, sx1 = 0.f, sy1 = 0.f;
		const float a[3] = { seg.ax, seg.ay, seg.az };
		const float b[3] = { seg.bx, seg.by, seg.bz };
		if (!LocalPlayWorldToScreen(a, &sx0, &sy0, sw, sh)) continue;
		if (!LocalPlayWorldToScreen(b, &sx1, &sy1, sw, sh)) continue;
		const int x0 = (int)(sx0 + 0.5f), y0 = (int)(sy0 + 0.5f);
		const int x1 = (int)(sx1 + 0.5f), y1 = (int)(sy1 + 0.5f);
		SurfColor(20, 20, 20, 180);
		SurfThickLine(x0 + 1, y0 + 1, x1 + 1, y1 + 1, lineW);
		SurfColor(GetRValue(rgb), GetGValue(rgb), GetBValue(rgb), 230);
		SurfThickLine(x0, y0, x1, y1, lineW);
	}
}

void AcidSettingsResetDefaults() {
	g_optClientAcidOutline = false;
	g_optClientAcidOutlineRadius = 75;
	g_optClientAcidOutlineWidth = 3;
	g_optClientAcidOutlineColor = 0;
}

static void AcidSettingsSave(FILE* f) {
	if (!f) return;
	fprintf(f, "client_acid_outline=%d\n", g_optClientAcidOutline ? 1 : 0);
	fprintf(f, "client_acid_outline_radius=%d\n", g_optClientAcidOutlineRadius);
	fprintf(f, "client_acid_outline_width=%d\n", g_optClientAcidOutlineWidth);
	fprintf(f, "client_acid_outline_color=%d\n", g_optClientAcidOutlineColor);
}
static void AcidSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	if (!_stricmp(key, "client_acid_outline") && sscanf(value, "%d", &v) == 1)
		g_optClientAcidOutline = v != 0;
	else if (!_stricmp(key, "client_acid_outline_radius") && sscanf(value, "%d", &v) == 1)
		g_optClientAcidOutlineRadius = AcidOutlineNormRadius(v);
	else if (!_stricmp(key, "client_acid_outline_width") && sscanf(value, "%d", &v) == 1)
		g_optClientAcidOutlineWidth = v < 1 ? 1 : (v > 4 ? 4 : v);
	else if (!_stricmp(key, "client_acid_outline_color") && sscanf(value, "%d", &v) == 1)
		g_optClientAcidOutlineColor = AcidOutlineNormColor(v);
}
struct AcidSettingsReg {
	AcidSettingsReg() {
		SkeetoSettingsRegister({ "acid_outline", &AcidSettingsSave, &AcidSettingsLoad, &AcidSettingsResetDefaults });
	}
};
static AcidSettingsReg g_acidSettingsReg;
