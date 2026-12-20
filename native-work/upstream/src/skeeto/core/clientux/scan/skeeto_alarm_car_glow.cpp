#include "clientux/scan/skeeto_alarm_car_glow.h"
#include "clientux/scan/skeeto_clientux_scan.h"
#include "clientux/scan/skeeto_outline_slots.h"
#include "menu/pages/skeeto_interact_scan_menu.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_memread.h"
#include "settings/skeeto_scan_outline_settings.h"
#include "shared/skeeto_runtime.h"
#include "shared/skeeto_render_effects.h"
#include "hud/satellite/skeeto_hud.h"

#include <Windows.h>
#include <atomic>
#include <cstring>

extern void* g_engine;
extern int g_offTeam;
extern int g_offLifeState;
extern int g_offEffects;
extern int g_offModelIndex;
extern int g_offRenderMode;
extern int g_offClrRender;
extern bool g_hudPostMissionQuiet;
extern bool g_optPauseSampling;
extern std::atomic<unsigned> g_campaignMapEpoch;

bool g_alarmCarGlowRejected = false;
bool g_alarmCarGlowApproxArmed = false;

static constexpr int kAlarmCarKind = 8;
struct AlarmCarSlot {
	CampaignOutlineSlot glow;
	int glassHandle = 0; // Paired glass provides client-visible armed state.
};
static OutlineSlots<AlarmCarSlot> g_alarmCarSlots;
static ClientClass* g_alarmCarDynClass = nullptr;
static int g_alarmCarDisabledOff = -1;
static int g_alarmCarMoveParentOff = -1;
static bool g_alarmCarResolved = false;
static DWORD g_alarmCarNextAt = 0;
static int g_alarmCarCursor = 33;
static unsigned g_alarmCarSeenEpoch = 0;

void AlarmCarGlowClear(bool restore) {
	g_alarmCarSlots.RemoveIf([restore](AlarmCarSlot& slot) {
		if (restore) CampaignOutlineRestore(slot.glow); else CampaignOutlineForgetSlot(slot.glow);
		return true;
	});
}

static bool AlarmCarGlowPathHas(const char* path, const char* needle) {
	if (!path || !needle || !needle[0]) return false;
	for (const char* p = path; *p; ++p) {
		const char* a = p;
		const char* b = needle;
		while (*a && *b) {
			char ca = *a, cb = *b;
			if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
			if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
			if (ca != cb) break;
			++a; ++b;
		}
		if (!*b) return true;
	}
	return false;
}

// Valve ships a dedicated glass model for armed prop_car_alarm only:
// models/props_vehicles/cara_95sedan_glass_alarm.mdl (ordinary cars use *_glass.mdl).
// After the alarm fires the glass returns to the non-alarm model — same cue the
// workshop "glow glass" material replace relies on.
static bool AlarmCarGlowIsAlarmGlass(const char* path) {
	return AlarmCarGlowPathHas(path, "glass_alarm");
}

static bool AlarmCarGlowResolve() {
	if (g_alarmCarResolved) return !g_alarmCarGlowRejected;
	g_alarmCarResolved = true;
	if (!CampaignOutlineResolve()) {
		g_alarmCarGlowRejected = true;
		return false;
	}
	void* client = GetIface("client.dll", "VClient016");
	if (!client) { g_alarmCarGlowRejected = true; return false; }
	using GetClasses = ClientClass*(__thiscall*)(void*);
	auto fn = (GetClasses)VGet(client, 7);
	if (!fn || !IsExec((void*)fn)) { g_alarmCarGlowRejected = true; return false; }
	for (auto* cc = fn(client); cc; cc = cc->next) {
		if (!cc->name || !cc->table) continue;
		if (!g_alarmCarDynClass && !strcmp(cc->name, "CDynamicProp"))
			g_alarmCarDynClass = cc;
		if (!strcmp(cc->name, "CPhysicsProp")) {
			g_alarmCarDisabledOff = FindOffset(cc->table, "m_bDisabled");
		}
		if (!strcmp(cc->name, "CBaseEntity") && g_alarmCarMoveParentOff < 0)
			g_alarmCarMoveParentOff = FindOffset(cc->table, "moveparent");
	}
	g_alarmCarGlowApproxArmed = g_alarmCarDisabledOff < 0;
	if (!g_alarmCarDynClass || g_alarmCarMoveParentOff < 0 || !CampaignOutlineCarClass()) {
		g_alarmCarGlowRejected = true;
		Log("alarm car glow: reject dyn=%p moveparent=%d phys=%p",
			g_alarmCarDynClass, g_alarmCarMoveParentOff, CampaignOutlineCarClass());
		return false;
	}
	Log("alarm car glow: ready disabledOff=%d approx=%d",
		g_alarmCarDisabledOff, g_alarmCarGlowApproxArmed ? 1 : 0);
	return true;
}

// Stock prop_car_alarm.vmf: OnCarAlarmStart disables glass_alarm and enables the
// ordinary *_glass sibling. Client RecvTable has no car m_bDisabled; treat as
// armed only while glass_alarm is still drawable, and clear as soon as the
// ordinary glass sibling is shown (same cue the workshop glow-glass mod uses).
static bool AlarmCarGlowGlassDrawable(void* glass) {
	if (!glass) return false;
	if (g_offEffects >= 0) {
		int effects = 0;
		if (!EntRead(glass, g_offEffects, &effects)) return false;
		if (effects & kEfNoDraw) return false;
	}
	if (g_offRenderMode >= 0) {
		unsigned char mode = 0;
		if (EntRead(glass, g_offRenderMode, &mode) && mode == (unsigned char)kRenderNone)
			return false;
	}
	if (g_offClrRender >= 0) {
		unsigned int rgba = 0;
		if (EntRead(glass, g_offClrRender, &rgba) && ((rgba >> 24) & 0xff) == 0)
			return false;
	}
	return true;
}

static bool AlarmCarGlowIsOrdinaryCarGlass(const char* path) {
	return AlarmCarGlowPathHas(path, "props_vehicles")
		&& AlarmCarGlowPathHas(path, "glass")
		&& !AlarmCarGlowIsAlarmGlass(path);
}

static bool AlarmCarGlowGlassStillArmed(int glassHandle, int carHandle) {
	if (!glassHandle) return false;
	void* glass = EntFromHandleStrict(glassHandle);
	if (!AlarmCarGlowGlassDrawable(glass)) return false;
	int parentHandle = 0;
	if (!EntRead(glass, g_alarmCarMoveParentOff, &parentHandle) || parentHandle != carHandle)
		return false;
	short model = 0;
	if (g_offModelIndex < 0 || !EntRead(glass, g_offModelIndex, &model)) return false;
	return AlarmCarGlowIsAlarmGlass(TeamHudModelNameInner(model & 0xffff, true));
}

void AlarmCarGlowPump() {
	if (!g_optAlarmCarGlow) {
		if (g_alarmCarSlots.Size()) AlarmCarGlowClear(true);
		return;
	}
	const unsigned epoch = g_campaignMapEpoch.load(std::memory_order_relaxed);
	if (g_alarmCarSeenEpoch != epoch) {
		AlarmCarGlowClear(false);
		g_alarmCarSeenEpoch = epoch;
		g_alarmCarCursor = 33;
		g_alarmCarNextAt = 0;
	}
	if (!g_engine || !EngInGame()) {
		if (g_alarmCarSlots.Size()) AlarmCarGlowClear(false);
		return;
	}
	const DWORD now = GetTickCount();
	if (g_alarmCarNextAt && (LONG)(now - g_alarmCarNextAt) < 0) return;
	g_alarmCarNextAt = now + 200;
	if (!HandleLookupUsable()) return;
	void* local = EntGet(EngLocal());
	int team = 0;
	uint8_t life = 1;
	const bool loading = EngDrawingLoading();
	const bool playing = SkeetoFeaturesOn() && !loading && !g_hudPostMissionQuiet
		&& !g_optPauseSampling
		&& EntRead(local, g_offTeam, &team) && team == 2
		&& EntRead(local, g_offLifeState, &life) && life == 0;
	if (!playing) {
		if (g_alarmCarSlots.Size()) AlarmCarGlowClear(!loading);
		return;
	}
	if (!AlarmCarGlowResolve()) return;
	const int color = (int)AcidOutlineColorRgb(g_optAlarmCarGlowColor);
	const int range = AlarmCarGlowNormRange(g_optAlarmCarGlowRange);
	g_alarmCarGlowApproxArmed = true; // car m_bDisabled is not on the client RecvTable
	g_alarmCarSlots.RemoveIf([&](AlarmCarSlot& entry) {
		auto& slot = entry.glow;
		void* entity = EntFromHandleStrict(slot.handle);
		int current[4]{};
		bool keep = false;
		if (entity && EntReadBlock(entity, CampaignOutlineGlowTypeOffset(), current, sizeof(current))) {
			const bool stillOurs = current[3] == slot.written[3] || current[0] == slot.written[0];
			const bool released = current[0] == slot.before[0] && current[3] == slot.before[3];
			if ((stillOurs || released)
				&& AlarmCarGlowGlassStillArmed(entry.glassHandle, slot.handle)) {
				keep = true;
				if (current[1] != range)
					EntWrite(entity, CampaignOutlineGlowTypeOffset() + 4, range);
				if (current[2] != 0)
					EntWrite(entity, CampaignOutlineGlowTypeOffset() + 8, 0);
				if (current[3] != color)
					CampaignOutlineWriteColor(entity, color);
				if (current[0] != 3)
					CampaignOutlineInvokeSetGlowType((uint8_t*)entity + CampaignOutlineGlowOffset(), 3);
				slot.written[0] = 3;
				slot.written[1] = range;
				slot.written[2] = 0;
				slot.written[3] = color;
			}
		}
		if (!keep) CampaignOutlineRestore(slot);
		return !keep;
	});
	const int highest = EntHighestIndex();
	const int hi = highest < 2047 ? highest : 2047;
	for (int n = 0; n < 128 && hi >= 33; ++n) {
		if (g_alarmCarCursor > hi) g_alarmCarCursor = 33;
		const int index = g_alarmCarCursor++;
		if (EntClientClass(index) != g_alarmCarDynClass) continue;
		void* glass = EntGet(index);
		if (!glass || !AlarmCarGlowGlassDrawable(glass)) continue;
		short model = 0;
		if (g_offModelIndex < 0 || !EntRead(glass, g_offModelIndex, &model)) continue;
		const char* path = TeamHudModelNameInner(model & 0xffff, true);
		int parentHandle = 0;
		if (!EntRead(glass, g_alarmCarMoveParentOff, &parentHandle) || !parentHandle) continue;
		// Official instance enables ordinary glass the moment the alarm starts.
		if (AlarmCarGlowIsOrdinaryCarGlass(path)) {
			void* parentCar = EntFromHandle(parentHandle);
			const int carHandle = parentCar ? CampaignOutlineHandle(parentCar) : 0;
			g_alarmCarSlots.RemoveAt(g_alarmCarSlots.Find(carHandle ? carHandle : parentHandle),
				[](AlarmCarSlot& slot) { CampaignOutlineRestore(slot.glow); });
			continue;
		}
		if (!AlarmCarGlowIsAlarmGlass(path)) continue;
		void* car = EntFromHandle(parentHandle);
		const int carIdx = EntIndexFromHandle(parentHandle);
		if (!car || carIdx <= 0 || EntClientClass(carIdx) != CampaignOutlineCarClass()) continue;
		const int handle = CampaignOutlineHandle(car);
		if (!handle) continue;
		const int glassHandle = CampaignOutlineHandle(glass);
		g_alarmCarSlots.Add(handle, [&](AlarmCarSlot& slot) {
			slot.glassHandle = glassHandle;
			return CampaignOutlineAcquire(slot.glow, car, handle, kAlarmCarKind, color, range);
		});
	}
}
