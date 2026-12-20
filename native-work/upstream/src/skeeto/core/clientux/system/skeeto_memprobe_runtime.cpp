#include "clientux/system/skeeto_memprobe_runtime.h"
#include "clientux/system/skeeto_memprobe_bus_externs.h"
#include "bus/helpers/skeeto_memread.h"
#include "view/skeeto_viewmodel_runtime.h"
#include <Windows.h>
#include <atomic>
#include <cstdio>

// skeeto_memprobe: page-query and guarded-read fault counters since the previous
// report. Sites are Skeeto RVAs; map them with skeeto.pdb of the same build.
static std::atomic_bool g_memProbeRequested{false};
static uint32_t g_memProbeFrames = 0;
void MemProbeReport() {
	const DWORD now = GetTickCount();
	const DWORD started = skmem::g_windowStart.load(std::memory_order_relaxed);
	const double secs = started ? (double)(now - started) / 1000.0 : 0.0;
	const uint32_t queries = skmem::g_queries.load(std::memory_order_relaxed);
	const uint32_t faults = skmem::g_faults.load(std::memory_order_relaxed);
	LARGE_INTEGER freq{};
	QueryPerformanceFrequency(&freq);
	const double tickUs = freq.QuadPart > 0 ? 1e6 / (double)freq.QuadPart : 0.0;
	char line[256];
	sprintf_s(line, "[memprobe] window %.1fs, %u paint frames, VirtualQuery %u (%.1f/frame), exec-cache hits %u, guarded faults %u, guard rearm %u, slot overflow %u",
		secs, g_memProbeFrames, queries, g_memProbeFrames ? (double)queries / g_memProbeFrames : 0.0,
		skmem::g_execCacheHits.exchange(0, std::memory_order_relaxed),
		faults, skmem::g_guardRearmed.load(std::memory_order_relaxed),
		skmem::g_slotOverflow.load(std::memory_order_relaxed));
	ConEcho(line);
	Log("%s", line);
	if (!started) ConEcho("[memprobe] first call opens the window; run it again after playing a while.");
	sprintf_s(line, "[back items] enabled=%d hook=%d failed=%d calls=%u filtered=%u wrong-thread=%u (process totals)",
		g_optClientHideBackItems ? 1 : 0, g_clientAddonHooked ? 1 : 0, g_clientAddonFailed ? 1 : 0,
		g_clientAddonCalls, g_clientAddonFiltered, g_clientAddonWrongThread.load(std::memory_order_relaxed));
	ConEcho(line);
	constexpr int kTop = 24;
    ViewModelFormatProcessStats(line, sizeof(line));
    ConEcho(line);
    ViewModelFormatMirrorStats(line, sizeof(line));
    ConEcho(line);
    ViewModelFormatScaleStats(line, sizeof(line));
    ConEcho(line);
	int top[kTop];
	uint64_t topCost[kTop];
	int topCount = 0;
	for (int i = 0; i < skmem::kProbeSlots; ++i) {
		const skmem::ProbeSlot& s = skmem::g_slots[i];
		if (!s.site.load(std::memory_order_relaxed)) continue;
		const uint32_t q = s.queries.load(std::memory_order_relaxed);
		const uint32_t f = s.faults.load(std::memory_order_relaxed);
		if (!q && !f) continue;
		const uint64_t cost = s.ticks.load(std::memory_order_relaxed) + (uint64_t)f * 1000000u;
		int at = topCount < kTop ? topCount++ : kTop;
		if (at == kTop) {
			if (cost <= topCost[kTop - 1]) continue;
			at = kTop - 1;
		}
		while (at > 0 && topCost[at - 1] < cost) {
			top[at] = top[at - 1];
			topCost[at] = topCost[at - 1];
			--at;
		}
		top[at] = i;
		topCost[at] = cost;
	}
	const uintptr_t base = (uintptr_t)g_self;
	for (int k = 0; k < topCount; ++k) {
		const skmem::ProbeSlot& s = skmem::g_slots[top[k]];
		const uintptr_t site = s.site.load(std::memory_order_relaxed);
		const uint32_t q = s.queries.load(std::memory_order_relaxed);
		const double totalUs = (double)s.ticks.load(std::memory_order_relaxed) * tickUs;
		sprintf_s(line, "[memprobe]  site %s%08X  queries %u  total %.0fus  avg %.2fus  faults %u",
			site >= base && site - base < 0x01000000u ? "skeeto+" : "abs ", (unsigned)(site >= base && site - base < 0x01000000u ? site - base : site),
			q, totalUs, q ? totalUs / q : 0.0, s.faults.load(std::memory_order_relaxed));
		ConEcho(line);
		Log("%s", line);
	}
	skmem::ResetCounters();
	g_memProbeFrames = 0;
}
void MemProbeGamePump() {
	++g_memProbeFrames;
	if (g_memProbeRequested.exchange(false, std::memory_order_acq_rel)) MemProbeReport();
}
void SkCmd_MemProbe(int*) {
	g_memProbeRequested.store(true, std::memory_order_release);
}
