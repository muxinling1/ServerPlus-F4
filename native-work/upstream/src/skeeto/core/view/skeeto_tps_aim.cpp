#include "view/skeeto_tps_aim.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "view/skeeto_tps_aim_externs.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "bus/skeeto_proxy_bridge.h"
#include "view/skeeto_tps_aim_aac.h"
#include "view/skeeto_freecam_fpb.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "hud/satellite/skeeto_hud.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "shared/skeeto_trace_types.h"
#include "bus/helpers/skeeto_surf_helpers.h"
#include "view/skeeto_xhair_style.h"
#include "view/skeeto_xhair_palette.h"
#include "shared/skeeto_ui_text.h"
#include "settings/skeeto_settings_registry.h"

#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstddef>

bool g_optClientTpsAim = false;
static bool g_optClientTpsAimAac = false;
static std::atomic<bool> g_tpsAimResetRequested{false};
static std::atomic<bool> g_tpsAimReportRequested{false};
static std::atomic<int> g_tpsAimEventUser{0};
static std::atomic<bool> g_tpsAimCenterVisible{false};
static std::atomic<bool> g_shoulderMarkerActive{false};

bool TpsAimAacEnabled() { return g_optClientTpsAimAac; }
void TpsAimSetEnabled(bool on) {
    if (g_optClientTpsAim != on) {
        g_optClientTpsAim = on;
        g_tpsAimResetRequested.store(true, std::memory_order_release);
    }
}
void TpsAimSetAac(bool on) {
    if (g_optClientTpsAimAac != on) {
        g_optClientTpsAimAac = on;
        g_tpsAimResetRequested.store(true, std::memory_order_release);
    }
}
bool TpsAimToggleEnabled() {
    TpsAimSetEnabled(!g_optClientTpsAim);
    return g_optClientTpsAim;
}
bool TpsAimToggleAac() {
    TpsAimSetAac(!g_optClientTpsAimAac);
    return g_optClientTpsAimAac;
}
void TpsAimRequestReset() {
    g_tpsAimResetRequested.store(true, std::memory_order_release);
}
void TpsAimRequestReport() {
    g_tpsAimReportRequested.store(true, std::memory_order_release);
}
bool TpsAimCenterOverlayActive() {
    return g_tpsAimCenterVisible.load(std::memory_order_acquire);
}
void TpsAimOnPlayerLifecycle(int userid) {
    const int own = g_tpsAimEventUser.load(std::memory_order_acquire);
    if (own > 0 && userid == own)
        TpsAimRequestReset();
}

// TPS_AIM_GEOMETRY_BEGIN
// Pure geometry: no entity selection, recoil/spread compensation or engine calls.
// The x86 harness exercises these exact functions with independently derived rays.
static bool TpsAimFinite3(const float* v) {
	return v && std::isfinite(v[0]) && std::isfinite(v[1]) && std::isfinite(v[2]);
}
// The shoulder preference can survive a return to first person. Require the
// rendered camera to be outside FPB's entire eye/prediction uncertainty range.
static bool TpsAimCameraSeparated(const float* camera,const float* eye) {
	constexpr float reach=skeeto_fpb::viewcompat::kMotionReach;
	float distance2=0;
	for (int i=0;i<3;++i) {
		const float d=camera[i]-eye[i];
		distance2+=d*d;
	}
	return distance2>reach*reach && distance2<4096.f*4096.f;
}
static bool TpsAimCameraFromMatrix(const float m[4][4], float* camera, float* forward) {
	if (!m || !camera || !forward) return false;
	const int rows[3]={0,1,3};
	for (int row:rows) for (int j=0;j<4;++j) if (!std::isfinite(m[row][j])) return false;
	double cof[3][3]{};
	for (int i=0;i<3;++i) {
		const int a=rows[(i+1)%3], b=rows[(i+2)%3];
		cof[i][0]=(double)m[a][1]*m[b][2]-(double)m[a][2]*m[b][1];
		cof[i][1]=(double)m[a][2]*m[b][0]-(double)m[a][0]*m[b][2];
		cof[i][2]=(double)m[a][0]*m[b][1]-(double)m[a][1]*m[b][0];
	}
	const double det=m[0][0]*cof[0][0]+m[0][1]*cof[0][1]+m[0][2]*cof[0][2];
	const double length=sqrt((double)m[3][0]*m[3][0]+(double)m[3][1]*m[3][1]+(double)m[3][2]*m[3][2]);
	if (!std::isfinite(det) || fabs(det)<1.e-8 || !std::isfinite(length) || length<1.e-8) return false;
	for (int j=0;j<3;++j) {
		camera[j]=(float)(-(m[0][3]*cof[0][j]+m[1][3]*cof[1][j]+m[3][3]*cof[2][j])/det);
		forward[j]=(float)(m[3][j]/length);
	}
	return TpsAimFinite3(camera) && TpsAimFinite3(forward);
}
static bool TpsAimAnglesToPoint(const float* eye, const float* point, const float* raw, float* out) {
	if (!TpsAimFinite3(eye) || !TpsAimFinite3(point) || !TpsAimFinite3(raw) || !out) return false;
	const double x=(double)point[0]-eye[0], y=(double)point[1]-eye[1], z=(double)point[2]-eye[2];
	if (x*x+y*y+z*z<=1.0) return false;
	constexpr double deg=57.2957795130823208768;
	float pitch=(float)(-atan2(z,sqrt(x*x+y*y))*deg);
	if (pitch<-89.f) pitch=-89.f;
	if (pitch>89.f) pitch=89.f;
	out[0]=pitch; out[1]=(float)atan2(y,x)* (float)deg; out[2]=raw[2];
	return TpsAimFinite3(out);
}
static bool TpsAimPointAheadOfEye(const float* eye,const float* point,const float* cameraForward) {
	if (!TpsAimFinite3(eye) || !TpsAimFinite3(point) || !TpsAimFinite3(cameraForward)) return false;
	// Judge unreachable cover relative to the DISPLAYED camera, not raw input.
	// Native shoulder lag can legitimately leave that camera behind a rapid turn.
	double ahead=0; for (int i=0;i<3;++i) ahead+=((double)point[i]-eye[i])*cameraForward[i];
	return ahead>1.0;
}
static bool TpsAimPreserveMovement(float oldYaw, float newYaw, float* forward, float* side) {
	if (!forward || !side || !std::isfinite(oldYaw) || !std::isfinite(newYaw)
		|| !std::isfinite(*forward) || !std::isfinite(*side)) return false;
	const double radians=((double)newYaw-oldYaw)*0.01745329251994329577;
	const double c=cos(radians), s=sin(radians);
	const float f=(float)(c* *forward-s* *side), r=(float)(s* *forward+c* *side);
	if (!std::isfinite(f) || !std::isfinite(r)) return false;
	*forward=f; *side=r;
	return true;
}
// Retail x86 client C0A8E1E8...AF1F: CInput stride 0x58, normal command prefix.
// The untouched suffix (impulse/weapon selection/mouse deltas/etc.) stays owned by CInput.
struct TpsAimCommandPrefix {
	uint32_t vtable;
	int number, tick;
	float angles[3], forward, side, up;
	unsigned buttons;
};
static_assert(offsetof(TpsAimCommandPrefix,angles)==0x0C
	&& offsetof(TpsAimCommandPrefix,forward)==0x18
	&& offsetof(TpsAimCommandPrefix,buttons)==0x24
	&& sizeof(TpsAimCommandPrefix)==0x28,"retail TPS user-command prefix");
static bool TpsAimShapeCommand(TpsAimCommandPrefix* cmd, const float* eye, const float* point,
	const float* guardedAngles=nullptr) {
	if (!cmd || cmd->number<=0 || !std::isfinite(cmd->up)) return false;
	TpsAimCommandPrefix shaped=*cmd;
	if (guardedAngles) {
		if (!TpsAimFinite3(guardedAngles)) return false;
		memcpy(shaped.angles,guardedAngles,sizeof(shaped.angles));
	} else if (!TpsAimAnglesToPoint(eye,point,cmd->angles,shaped.angles)) return false;
	if (!TpsAimPreserveMovement(cmd->angles[1],shaped.angles[1],&shaped.forward,&shaped.side)) return false;
	// Commit only after all checks; preserve every unrelated field byte-for-byte.
	memcpy(cmd->angles,shaped.angles,sizeof(shaped.angles));
	cmd->forward=shaped.forward; cmd->side=shaped.side;
	return true;
}
static bool TpsAimCommitCommand(TpsAimCommandPrefix* cmd, const float* eye, const float* point,
	bool nativeReturn, void (*keepView)(const float*), bool* applied, const float* guardedAngles=nullptr) {
	if (applied) *applied=false;
	if (!cmd || (nativeReturn && !keepView)) return nativeReturn;
	float raw[3]; memcpy(raw,cmd->angles,sizeof(raw));
	if (!TpsAimShapeCommand(cmd,eye,point,guardedAngles)) return nativeReturn;
	// Retail CInput's true branch writes cmd->angles to the visible engine view.
	// Perform that branch with the ORIGINAL view, then suppress its second write.
	// ExtraMouseSample (command 0) never reaches here: its prediction branch differs.
	if (nativeReturn) keepView(raw);
	if (applied) *applied=true;
	return false;
}
// TPS_AIM_GEOMETRY_END

// Shared ClientMode CreateMove owner state (TPS aim + FreeCam). Declared before
// FreeCam so view hooks can reuse the same resolved mode pointer.
std::atomic<void*> g_tpsAimOriginal{nullptr};
void** g_tpsAimSlot = nullptr;
void* g_tpsAimMode = nullptr;
uint8_t* g_tpsAimClient = nullptr;
bool g_tpsAimResolved = false, g_tpsAimRejected = false, g_tpsAimHooked = false;

// Native shoulder aiming. One optional ClientMode VMT slot; no worker or new
// render hook. Paint records the ACTUALLY DISPLAYED camera (including native
// lag/collision), normal CreateMove traces that center ray afresh for every cmd.
// Do not call CAMThink reentrantly or derive a fictitious camera from raw angles.
enum class TpsAimState { Off, Waiting, Unsupported, Conflict, FirstPerson, Paused, Active, NoRay, Guarding, Recovering, Obstructed };
static TpsAimState g_tpsAimState=TpsAimState::Off;
using TpsAimThirdFn=bool(__thiscall*)(void*,int);
static TpsAimThirdFn g_tpsAimThird=nullptr;
static void** g_tpsAimInputCell=nullptr;
static DWORD g_tpsAimTryAt=0;
static DWORD g_tpsAimUserAt=0;
static unsigned g_tpsAimTries=0;
struct TpsAimPose { float camera[3]{}, forward[3]{}; DWORD at=0; void* pawn=nullptr; bool valid=false; };
static TpsAimPose g_tpsAimPose;
struct TpsAimLastCommand {
	void* pointer=nullptr; TpsAimCommandPrefix raw{}, shaped{}; DWORD at=0; bool valid=false;
	float eye[3]{}, point[3]{};
};
static TpsAimLastCommand g_tpsAimLast;
static TpsAimAacState g_tpsAimAac;
static unsigned g_tpsAimAacLimited=0, g_tpsAimAacBlocked=0;
static unsigned g_tpsAimCommands=0, g_tpsAimApplied=0, g_tpsAimTraces=0;
static std::atomic<unsigned> g_tpsAimInputThread{0}, g_tpsAimForeignCalls{0};
static bool __fastcall Hooked_TpsAimCreateMove(void* self,void*,float sample,void* command);
static bool TpsAimReadable(const void* p,size_t bytes) {
	return skmem::SpanProbeAt(p, bytes, (uintptr_t)_ReturnAddress());
}
static void TpsAimClear() {
	g_tpsAimPose=TpsAimPose{}; g_tpsAimLast=TpsAimLastCommand{};
	if (g_optClientTpsAimAac) {
		if (!g_tpsAimAac.interrupted) g_tpsAimAac.Suspend(GetTickCount());
	} else g_tpsAimAac=TpsAimAacState{};
	g_tpsAimCenterVisible.store(false,std::memory_order_release);
}
static bool TpsAimSwapSlot(void** slot,void* expected,void* next) {
	if (!TpsAimReadable(slot,sizeof(void*))) return false;
	DWORD old=0;
	if (!VirtualProtect(slot,sizeof(void*),PAGE_EXECUTE_READWRITE,&old)) return false;
	const bool changed=InterlockedCompareExchangePointer((void* volatile*)slot,next,expected)==expected;
	DWORD unused=0; VirtualProtect(slot,sizeof(void*),old,&unused);
	return changed;
}
static void TpsAimUnhook() {
	if (g_tpsAimHooked) {
		// Restore only our own slot. A subsequent plugin owns its replacement.
		TpsAimSwapSlot(g_tpsAimSlot,(void*)&Hooked_TpsAimCreateMove,g_tpsAimOriginal.load(std::memory_order_acquire));
		g_tpsAimHooked=false;
	}
	// Keep the upstream pointer alive: another plugin may retain our detour.
	TpsAimClear();
}
// g_pClientMode[0] at client+0x7B1B8C (unchanged across 0x6a440ecf → 0x6afcccab).
// Do NOT call into GetClientMode's mid-thunk at +0x228310 — that is the post-call
// `mov eax,[eax*4+array]; ret` tail and crashes when entered as a function (menu crash).
static void* TpsAimPrimaryMode() {
	if (!g_tpsAimClient) return nullptr;
	void* mode = nullptr;
	if (!skmem::Copy(&mode, g_tpsAimClient + 0x7B1B8C, sizeof(mode))) return nullptr;
	return TpsAimReadable(mode, sizeof(void*)) ? mode : nullptr;
}
bool TpsAimIsPrimaryMode(void* self) {
	if (!self) return false;
	void* primary = TpsAimPrimaryMode();
	if (primary) return self == primary;
	return self == g_tpsAimMode;
}
static bool ShoulderRequested() {
	if (!g_cvar) return false;
	static void* shoulder=nullptr;
	if (!shoulder) shoulder=CvarFind("c_thirdpersonshoulder");
	return shoulder && ConVarReadIntBounded(shoulder,0,1)==1;
}
static bool TpsAimReadCamera(TpsAimPose& pose) {
	using MatrixFn=const float*(__thiscall*)(void*);
	auto fn=(MatrixFn)VGet(g_engine,37);
	const float* matrix=fn && IsExec((void*)fn) ? fn(g_engine) : nullptr;
	if (!TpsAimReadable(matrix,16*sizeof(float))) return false;
	float m[4][4]; memcpy(m,matrix,sizeof(m));
	return TpsAimCameraFromMatrix(m,pose.camera,pose.forward);
}
static void* TpsAimLocalPawn(float* eye) {
	const int offsets[]={g_offTeam,g_offLifeState,g_offOrigin,g_offViewOffset,
		g_offObserverMode,g_offTpsMountedGun,g_offTpsMountedWeapon,g_offTongueOwner,g_offPounceAttacker,
		g_offJockeyAttacker,g_offCarryAttacker,g_offPummelAttacker,g_offHanging,g_offIsIncapacitated,
		g_offTpsMoveType,g_offTpsWaterLevel};
	size_t need=0;
	for (int off:offsets) {
		if (off<0 || off>0x4000) return nullptr;
		const size_t end=(size_t)off+12; if (end>need) need=end;
	}
	const int index=EngLocal();
	if (index<1 || index>32) return nullptr;
	void* me=EntGet(index);
	if (!TpsAimReadable(me,need)) return nullptr;
	const uint8_t* b=(const uint8_t*)me;
	if (*(const int*)(b+g_offTeam)!=2 || *(b+g_offLifeState)!=0
		|| *(const int*)(b+g_offObserverMode)!=0 || *(b+g_offTpsMountedGun)
		|| *(b+g_offTpsMountedWeapon) || *(b+g_offHanging) || *(b+g_offIsIncapacitated)
		|| *(b+g_offTpsMoveType)!=2 || *(b+g_offTpsWaterLevel)>1) return nullptr;
	const int control[]={g_offTongueOwner,g_offPounceAttacker,g_offJockeyAttacker,g_offCarryAttacker,g_offPummelAttacker};
	for (int off:control) if (EntIndexFromHandle(*(const int*)(b+off))>0) return nullptr;
	const float* origin=(const float*)(b+g_offOrigin);
	const float* view=(const float*)(b+g_offViewOffset);
	if (!TpsAimFinite3(origin) || !TpsAimFinite3(view)) return nullptr;
	for (int i=0;i<3;++i) eye[i]=origin[i]+view[i];
	return TpsAimFinite3(eye) ? me : nullptr;
}
static bool TpsAimSceneReady() {
	return g_engine && g_entlist && g_trace && EngInGame() && !EngDrawingLoading() && !EngGameUiVisible()
		&& !g_hudTransitionQuiet.load(std::memory_order_relaxed) && !g_hudPostMissionQuiet
		&& !g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)
		&& !g_idleViewArmed && !g_idleViewCapturePending;
}
static bool TpsAimCenterPoint(void* me,const float* eye,float* point,bool* obstructed=nullptr) {
	if (obstructed) *obstructed=false;
	if (!g_tpsAimPose.valid || g_tpsAimPose.pawn!=me || GetTickCount()-g_tpsAimPose.at>100u) return false;
	// Keep the displayed center line, but do not aim back at camera-side cover.
	// Only the portion in front of the shooter's eye plane can be a target.
	float depth=0.f;
	for (int i=0;i<3;++i) depth+=(eye[i]-g_tpsAimPose.camera[i])*g_tpsAimPose.forward[i];
	const float nearDepth=depth+1.03125f; // Existing >1-unit forward gate plus BSP epsilon.
	const float begin=nearDepth>0.f?nearDepth:0.f;
	if (!std::isfinite(begin) || begin>=8192.f) return false;
	float start[3],farPoint[3];
	for (int i=0;i<3;++i) {
		start[i]=g_tpsAimPose.camera[i]+g_tpsAimPose.forward[i]*begin;
		farPoint[i]=g_tpsAimPose.camera[i]+g_tpsAimPose.forward[i]*8192.f;
	}
	auto valid=[](const TraceResultPod& hit) {
		return std::isfinite(hit.fraction) && hit.fraction>=0.f && hit.fraction<=1.f
			&& TpsAimFinite3(hit.endpos);
	};
	TraceResultPod tr{}; ++g_tpsAimTraces;
	if (!EngTraceLine(start,farPoint,kMaskShot,me,&tr) || !valid(tr)) return false;
	if (tr.startsolid || tr.allsolid) {
		// One bounded retry for a center line beginning in nearby geometry.
		// BSP supplies an exit fraction; an actor is skipped for target selection
		// only. The physical shot below never inherits that extra skip.
		if (!tr.allsolid && std::isfinite(tr.fractionleftsolid)
			&& tr.fractionleftsolid>0.f && tr.fractionleftsolid<1.f) {
			const float exit=begin+(8192.f-begin)*tr.fractionleftsolid+0.03125f;
			if (exit>=8192.f) return false;
			for (int i=0;i<3;++i) start[i]=g_tpsAimPose.camera[i]+g_tpsAimPose.forward[i]*exit;
			tr={}; ++g_tpsAimTraces;
			if (!EngTraceLine(start,farPoint,kMaskShot,me,&tr)) return false;
		} else {
			void* overlap=tr.ent;
			if (!overlap || overlap==me || overlap==EntGet(0)) return false;
			tr={}; ++g_tpsAimTraces;
			if (!EngTraceLineSkip2(start,farPoint,kMaskShot,me,overlap,&tr)) return false;
		}
		if (!valid(tr) || tr.startsolid || tr.allsolid) return false;
	}
	if (!TpsAimPointAheadOfEye(eye,tr.endpos,g_tpsAimPose.forward)) return false;
	TraceResultPod shot{}; ++g_tpsAimTraces;
	if (!EngTraceLine(eye,tr.endpos,kMaskShot,me,&shot) || !valid(shot)
		|| shot.startsolid || shot.allsolid) return false;
	float miss2=0.f;
	for (int i=0;i<3;++i) { const float d=shot.endpos[i]-tr.endpos[i]; miss2+=d*d; }
	const bool sameTarget=tr.ent && tr.ent==shot.ent && tr.ent!=EntGet(0);
	if (obstructed) *obstructed=shot.fraction<1.f && miss2>1.f && !sameTarget;
	// Preserve the center-line target for AAC's camera angle calculation. The
	// existing third-person marker traces the actual shaped ray from the eyes.
	memcpy(point,tr.endpos,3*sizeof(float)); return true;
}
// TPS_AIM_AAC_COMMIT_BEGIN
static bool TpsAimAacCommit(TpsAimCommandPrefix* cmd,const float* eye,const float* point,
	bool nativeReturn,uint32_t now,bool* applied,bool* limited) {
	*applied=false; *limited=false;
	float desired[3],camera[3],guarded[3];
	if (!TpsAimAnglesToPoint(eye,point,cmd->angles,desired)
		|| !TpsAimAnglesToPoint(g_tpsAimPose.camera,point,cmd->angles,camera)) {
		g_tpsAimAac.Suspend(now); return nativeReturn;
	}
	TpsAimAacState next=g_tpsAimAac;
	if (!next.Shape(cmd->number,now,camera,desired,guarded,limited)) {
		if (!next.interrupted) next.Suspend(now);
		g_tpsAimAac=next; return nativeReturn;
	}
	const bool result=TpsAimCommitCommand(cmd,eye,point,nativeReturn,EngSetViewAngles,applied,guarded);
	if (*applied) g_tpsAimAac=next;
	else g_tpsAimAac.Suspend(now);
	return result;
}
// TPS_AIM_AAC_COMMIT_END
// TPS_AIM_HOOK_BEGIN
static bool __fastcall Hooked_TpsAimCreateMove(void* self,void*,float sample,void* command) {
	using Fn=bool(__thiscall*)(void*,float,void*);
	Fn original=(Fn)g_tpsAimOriginal.load(std::memory_order_acquire);
	if (!original) return true; // Unreachable after publication; never dereference an absent upstream.
	const bool nativeReturn=original(self,sample,command);
	if (EngDrawingLoading()
		|| g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)) return nativeReturn;
	const bool primary = TpsAimIsPrimaryMode(self);
	if (primary && (g_optClientTpsAim || (g_optFreeCam && g_freeCamFlying))) {
		g_tpsAimMode = self;
		g_tpsAimInputThread.store(GetCurrentThreadId(),std::memory_order_relaxed);
		if (GetCurrentThreadId()!=g_paintTid) g_tpsAimForeignCalls.fetch_add(1,std::memory_order_relaxed);
	}
	// Never touch entities/cvars on an unexpected caller thread or secondary split-screen object.
	if (GetCurrentThreadId()!=g_paintTid || !primary) return nativeReturn;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) {
		TpsAimClear(); return nativeReturn;
	}
	// Free camera owns body lock + mouse steal while flying (including ExtraMouseSample).
	if (g_optFreeCam && g_freeCamFlying) {
		if (!FreeCamSceneReady()) {
			FreeCamEndSession();
			TpsAimClear();
			return nativeReturn;
		}
		TpsAimClear();
		FreeCamApplyCreateMove(command);
		return nativeReturn;
	}
	if (!g_optClientTpsAim) {
		TpsAimClear(); return nativeReturn;
	}
	if (!TpsAimReadable(command,0x58)) { TpsAimClear(); return nativeReturn; }
	TpsAimCommandPrefix* cmd=(TpsAimCommandPrefix*)command;
	if (cmd->number<=0) return nativeReturn; // ExtraMouseSample prediction path is intentionally untouched.
	++g_tpsAimCommands;
	if (g_tpsAimResetRequested.load(std::memory_order_acquire) || !TpsAimSceneReady()) {
		TpsAimClear(); g_tpsAimState=TpsAimState::Paused; return nativeReturn;
	}
	if (!ShoulderRequested() || !g_tpsAimPose.valid) {
		TpsAimClear(); return nativeReturn;
	}
	const DWORD now=GetTickCount();
	if (g_optClientTpsAimAac && g_tpsAimAac.interrupted
		&& uint32_t(now-g_tpsAimAac.interruptedAt)<TpsAimAacState::kRecoveryMs) {
		++g_tpsAimAacBlocked; g_tpsAimLast.valid=false;
		g_tpsAimState=TpsAimState::Recovering; return nativeReturn;
	}
	float eye[3]; void* me=TpsAimLocalPawn(eye);
	if (!me) { TpsAimClear(); g_tpsAimState=TpsAimState::Paused; return nativeReturn; }
	if (!TpsAimCameraSeparated(g_tpsAimPose.camera,eye)) {
		TpsAimClear(); g_tpsAimState=TpsAimState::FirstPerson; return nativeReturn;
	}
	void* setView=VGet(g_engine,20);
	if (!setView || !IsExec(setView)) {
		if (g_optClientTpsAimAac) g_tpsAimAac.Suspend(now);
		g_tpsAimLast.valid=false;
		g_tpsAimState=g_optClientTpsAimAac?TpsAimState::Recovering:TpsAimState::Paused; return nativeReturn;
	}
	// A repeated call of the SAME already-shaped command must not rotate movement twice.
	if (g_tpsAimLast.valid && g_tpsAimLast.pointer==command
		&& !memcmp(cmd,&g_tpsAimLast.shaped,sizeof(*cmd))) {
		if (nativeReturn) EngSetViewAngles(g_tpsAimLast.raw.angles);
		return false;
	}
	float point[3]; bool obstructed=false;
	if (!TpsAimCenterPoint(me,eye,point,&obstructed)) {
		if (g_optClientTpsAimAac) g_tpsAimAac.Suspend(now);
		g_tpsAimLast.valid=false;
		g_tpsAimState=TpsAimState::NoRay; return nativeReturn;
	}
	TpsAimCommandPrefix raw=*cmd;
	bool applied=false,limited=false;
	const bool result=g_optClientTpsAimAac
		?TpsAimAacCommit(cmd,eye,point,nativeReturn,now,&applied,&limited)
		:TpsAimCommitCommand(cmd,eye,point,nativeReturn,EngSetViewAngles,&applied);
	if (applied) {
		g_tpsAimLast.pointer=command; g_tpsAimLast.raw=raw; g_tpsAimLast.shaped=*cmd;
		g_tpsAimLast.at=now; g_tpsAimLast.valid=true;
		memcpy(g_tpsAimLast.eye,eye,sizeof(eye)); memcpy(g_tpsAimLast.point,point,sizeof(point));
		++g_tpsAimApplied; if (limited) ++g_tpsAimAacLimited;
		g_tpsAimState=limited?TpsAimState::Guarding:obstructed?TpsAimState::Obstructed:TpsAimState::Active;
	} else {
		if (g_optClientTpsAimAac) ++g_tpsAimAacBlocked;
		g_tpsAimLast.valid=false;
		g_tpsAimState=g_optClientTpsAimAac?TpsAimState::Recovering:TpsAimState::NoRay;
	}
	return result;
}
// TPS_AIM_HOOK_END
bool TpsAimResolve() {
	if (g_tpsAimRejected) return false;
	if (!g_tpsAimResolved) {
		uint8_t* base=(uint8_t*)GetModuleHandleA("client.dll");
		if (!TpsAimReadable(base,4096)) return false;
		const auto dos=(const IMAGE_DOS_HEADER*)base;
		if (dos->e_magic!=IMAGE_DOS_SIGNATURE || dos->e_lfanew<0 || dos->e_lfanew>3000) { g_tpsAimRejected=true; return false; }
		const auto nt=(const IMAGE_NT_HEADERS*)(base+dos->e_lfanew);
		static const unsigned char cm[]={0x55,0x8b,0xec,0x6a,0xff,0xe8,0x36,0x07,0xfa,0xff,0x83,0xc4,0x04,0x85,0xc0,0x75,0x06,0xb0,0x01,0x5d};
		static const unsigned char third[]={0x55,0x8b,0xec,0x56,0x8b,0xf1,0xe8,0x45,0xe6,0x14,0x00,0x84,0xc0,0x74,0x07,0x33,0xc0,0x5e,0x5d,0xc2};
		static const unsigned char moveProxy[]={0x55,0x8b,0xec,0x8b,0x45,0x08,0x8a,0x48,0x04,0x8b,0x45,0x0c,0x88,0x88,0x44,0x01,0x00,0x00};
		const bool peOk=nt->Signature==IMAGE_NT_SIGNATURE && nt->FileHeader.Machine==IMAGE_FILE_MACHINE_I386
			&& nt->FileHeader.TimeDateStamp==0x6afcccab && nt->OptionalHeader.SizeOfImage==0x963000;
		const bool cmOk=TpsAimReadable(base+0xC2DA0,sizeof(cm)) && !memcmp(base+0xC2DA0,cm,sizeof(cm));
		const bool thirdOk=TpsAimReadable(base+0x12E0C0,sizeof(third)) && !memcmp(base+0x12E0C0,third,sizeof(third));
		const bool moveOk=TpsAimReadable(base+0x45BB0,sizeof(moveProxy)) && !memcmp(base+0x45BB0,moveProxy,sizeof(moveProxy));
		if (!peOk || !cmOk || !thirdOk || !moveOk) {
			g_tpsAimRejected=true; g_tpsAimState=TpsAimState::Unsupported;
			Log("tps-aim: unsupported pe=%d cm=%d third=%d move=%d stamp=0x%08x",
				peOk?1:0, cmOk?1:0, thirdOk?1:0, moveOk?1:0,
				(unsigned)nt->FileHeader.TimeDateStamp);
			return false;
		}
		g_tpsAimClient=base; g_tpsAimThird=(TpsAimThirdFn)(base+0x12E0C0);
		// movetype's RecvProp offset is ZERO; RecvProxy_MoveType writes entity+0x144.
		// Read the proven destination only after this exact proxy has passed its guard.
		g_offTpsMoveType=0x144;
		g_tpsAimInputCell=(void**)(base+0x735E3C); g_tpsAimResolved=true;
	}
	// Prefer a settled in-game ClientMode. IsInGame can be true while the loading image is
	// still up; hooking CreateMove across that rebuild races freed mode/CInput objects
	// (crash dumps: engine+319F33 / execute@random during join).
	if (!EngInGame() || EngDrawingLoading()
		|| g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)) return false;
	void* mode=TpsAimPrimaryMode();
	if (!mode) return false;
	void** vt=*(void***)mode;
	if (!TpsAimReadable(vt,28*sizeof(void*)) || !IsExec(vt[27])) return false;
	// Slot 27 must still be the fingerprinted CreateMove (or our hook / a chain on it).
	void* const nativeCm=(void*)(g_tpsAimClient+0xC2DA0);
	void* original=g_tpsAimOriginal.load(std::memory_order_acquire);
	void* const hook=(void*)&Hooked_TpsAimCreateMove;
	if (vt[27]!=nativeCm && vt[27]!=hook && vt[27]!=original) {
		// Foreign owner we did not chain through — stop rather than fight it.
		if (original && vt[27]!=original) {
			g_tpsAimState=TpsAimState::Conflict; g_tpsAimRejected=true; return false;
		}
	}
	if (original) {
		g_tpsAimMode=mode;
		if (&vt[27]!=g_tpsAimSlot) {
			// Different vtable (e.g. mode class switch): drop prior slot, rebind.
			if (g_tpsAimHooked) TpsAimUnhook();
			g_tpsAimSlot=&vt[27];
			if (vt[27]!=hook) {
				g_tpsAimOriginal.store(vt[27],std::memory_order_release);
				original=vt[27];
			}
		} else if (vt[27]==hook) {
			g_tpsAimHooked=true; return true;
		} else if (vt[27]!=original) {
			// Same slot stolen by someone else after us.
			g_tpsAimState=TpsAimState::Conflict; g_tpsAimRejected=true; return false;
		}
	} else {
		g_tpsAimMode=mode; g_tpsAimSlot=&vt[27];
		g_tpsAimOriginal.store(vt[27],std::memory_order_release);
		original=vt[27];
	}
	HMODULE pinned=nullptr;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
		(LPCSTR)&Hooked_TpsAimCreateMove,&pinned)) return false;
	if (!TpsAimSwapSlot(g_tpsAimSlot,original,hook)) {
		g_tpsAimState=TpsAimState::Conflict; g_tpsAimRejected=true; return false;
	}
	g_tpsAimHooked=true;
	Log("tps-aim: hooked mode=%p vt=%p cm=%p", mode, vt, original);
	return true;
}
const wchar_t* TpsAimStateText() {
	if (!g_optClientTpsAim) return UiText(UiId::TpsAimOff,L"已关闭");
	switch (g_tpsAimState) {
	case TpsAimState::Unsupported: return UiText(UiId::TpsAimUnsupported,L"当前游戏版本不受支持，未修改输入");
	case TpsAimState::Conflict: return UiText(UiId::TpsAimConflict,L"输入接口发生变化，已停止修正");
	case TpsAimState::FirstPerson: return UiText(UiId::TpsAimFirstPerson,L"等待第三人称肩后视角");
	case TpsAimState::Paused: return UiText(UiId::TpsAimPaused,L"当前人物或场景不适用");
	case TpsAimState::Active: return UiText(UiId::TpsAimActive,L"正在修正瞄准方向");
	case TpsAimState::Obstructed: return UiText(UiId::TpsAimObstructed,L"方向已修正，眼位射线有遮挡");
	case TpsAimState::Guarding: return UiText(UiId::TpsAimGuarding,L"AAC 保护：瞄准方向正在平缓过渡");
	case TpsAimState::Recovering: return UiText(UiId::TpsAimRecovering,L"AAC 保护：短暂保留原生输入");
	case TpsAimState::NoRay: return UiText(UiId::TpsAimNoRay,L"准星射线暂不可用，保留原生输入");
	default: return UiText(UiId::TpsAimWaiting,L"等待游戏与输入接口就绪");
	}
}
void TpsAimPaintPump() {
	if (GetCurrentThreadId()!=g_paintTid) return;
	// The independent marker also runs without the CreateMove hook. Share its
	// matrix sample with correction and publish only the result to XhairTick.
	TpsAimPose frame{};
	const bool marker=g_xhairSettings.thirdPersonEnabled && !g_xhairSettings.hideAll
		&& SkeetoFeaturesOn() && !g_freeCamFlying && g_engine && EngInGame()
		&& !EngDrawingLoading() && !g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)
		&& ShoulderRequested();
	float markerEye[3];
	if (marker) frame.valid=TpsAimReadCamera(frame);
	g_shoulderMarkerActive.store(frame.valid && LocalEyePos(markerEye)
		&& TpsAimCameraSeparated(frame.camera,markerEye),std::memory_order_release);
	const bool report=g_tpsAimReportRequested.exchange(false,std::memory_order_acq_rel);
	bool centerVisible=false;
	// Shared CreateMove with FreeCam: when neither consumer wants the mode, tear down
	// only — no EngDrawingLoading / ClientMode probes on the cold path.
	if (!ClientModeMoveWanted()) {
		if (g_tpsAimHooked || g_tpsAimPose.valid) TpsAimUnhook();
		g_tpsAimEventUser.store(0,std::memory_order_release); g_tpsAimUserAt=0;
		g_tpsAimState=TpsAimState::Off;
		g_tpsAimCenterVisible.store(false,std::memory_order_release);
		if (report) {
			char line[320]; snprintf(line,sizeof(line),"[Skeeto TPS] enabled=%d hook=%d state=%d camera=%d commands=%u corrected=%u traces=%u paint_tid=%u input_tid=%u foreign=%u offsets=%d/%d/%d/%d",
				g_optClientTpsAim?1:0,g_tpsAimHooked?1:0,(int)g_tpsAimState,g_tpsAimPose.valid?1:0,
				g_tpsAimCommands,g_tpsAimApplied,g_tpsAimTraces,(unsigned)g_paintTid,
				g_tpsAimInputThread.load(std::memory_order_relaxed),g_tpsAimForeignCalls.load(std::memory_order_relaxed),
				g_offTpsMoveType,g_offTpsWaterLevel,g_offTpsMountedGun,g_offTpsMountedWeapon); ConEcho(line);
		}
		return;
	}
	const bool loading=EngDrawingLoading()
		|| g_mapEnterGameThreadResetPending.load(std::memory_order_acquire);
	if (loading) {
		if (g_tpsAimHooked || g_tpsAimPose.valid) TpsAimUnhook();
		g_tpsAimEventUser.store(0,std::memory_order_release); g_tpsAimUserAt=0;
		g_tpsAimState=TpsAimState::Waiting;
	} else {
		if (g_tpsAimResetRequested.exchange(false,std::memory_order_acq_rel)) TpsAimClear();
		const DWORD now=GetTickCount();
		// Publish only an identity to Event; at most one bounded player-info query/s.
		if (g_optClientTpsAim && g_engine && EngInGame() && (!g_tpsAimUserAt || now-g_tpsAimUserAt>=1000u)) {
			g_tpsAimUserAt=now; PlayerInfo pi{};
			if (EngPlayerInfo(EngLocal(),&pi)) g_tpsAimEventUser.store(pi.userid,std::memory_order_release);
		}
		// After PE/fingerprint resolve, keep retrying until CreateMove is hooked — ClientMode
		// may appear well after the first minute of Paint (menu/HUD rebuild). Cap only the
		// cold PE probe so a wrong build still stops quickly. Never install across loading.
		if (!g_tpsAimHooked && !g_tpsAimRejected
			&& (g_tpsAimResolved || g_tpsAimOriginal.load(std::memory_order_acquire) || g_tpsAimTries<60)
			&& (!g_tpsAimTryAt || now-g_tpsAimTryAt>=1000u)) {
			g_tpsAimTryAt=now;
			if (!g_tpsAimResolved) ++g_tpsAimTries;
			TpsAimResolve();
		}
		if (g_tpsAimHooked && *g_tpsAimSlot!=(void*)&Hooked_TpsAimCreateMove) {
			g_tpsAimHooked=false; g_tpsAimRejected=true; TpsAimClear(); g_tpsAimState=TpsAimState::Conflict;
		}
		if (!g_optClientTpsAim) {
			TpsAimClear();
			g_tpsAimState=TpsAimState::Off;
		} else if (g_tpsAimHooked) {
			g_tpsAimPose.valid=false;
			if (g_optFreeCam && g_freeCamFlying) {
				TpsAimClear();
				g_tpsAimState=TpsAimState::Paused;
			} else if (!TpsAimSceneReady()) { TpsAimClear(); g_tpsAimState=TpsAimState::Paused; }
			else if (!g_tpsAimResolved || !ShoulderRequested()) { TpsAimClear(); g_tpsAimState=TpsAimState::FirstPerson; }
			else if (g_optClientTpsAimAac && g_tpsAimAac.interrupted
				&& uint32_t(now-g_tpsAimAac.interruptedAt)<TpsAimAacState::kRecoveryMs)
				g_tpsAimState=TpsAimState::Recovering;
			else {
				float eye[3]; void* me=TpsAimLocalPawn(eye);
				if (!me) { TpsAimClear(); g_tpsAimState=TpsAimState::Paused; }
				else if (!(marker ? frame.valid : TpsAimReadCamera(frame))) {
					TpsAimClear(); g_tpsAimState=TpsAimState::NoRay;
				} else if (!TpsAimCameraSeparated(frame.camera,eye)) {
					TpsAimClear(); g_tpsAimState=TpsAimState::FirstPerson;
				} else {
					frame.at=now; frame.pawn=me; frame.valid=true;
					g_tpsAimPose=frame;
					centerVisible=!g_optClientTpsAimAac || !g_tpsAimAac.interrupted;
				}
			}
		}
	}
	g_tpsAimCenterVisible.store(centerVisible,std::memory_order_release);
	if (report) {
		char line[320]; snprintf(line,sizeof(line),"[Skeeto TPS] enabled=%d hook=%d state=%d camera=%d commands=%u corrected=%u traces=%u paint_tid=%u input_tid=%u foreign=%u offsets=%d/%d/%d/%d",
			g_optClientTpsAim?1:0,g_tpsAimHooked?1:0,(int)g_tpsAimState,g_tpsAimPose.valid?1:0,
			g_tpsAimCommands,g_tpsAimApplied,g_tpsAimTraces,(unsigned)g_paintTid,
			g_tpsAimInputThread.load(std::memory_order_relaxed),g_tpsAimForeignCalls.load(std::memory_order_relaxed),
			g_offTpsMoveType,g_offTpsWaterLevel,g_offTpsMountedGun,g_offTpsMountedWeapon); ConEcho(line);
		snprintf(line,sizeof(line),"[Skeeto TPS AAC] enabled=%d limited=%u blocked=%u recovering=%d remaining=%.5f step=%.2f recovery_ms=%u",
			g_optClientTpsAim && g_optClientTpsAimAac?1:0,g_tpsAimAacLimited,g_tpsAimAacBlocked,g_tpsAimAac.interrupted?1:0,
			g_tpsAimAac.remaining,TpsAimAacState::kMaxStep,(unsigned)TpsAimAacState::kRecoveryMs); ConEcho(line);
		if (g_tpsAimLast.valid) {
			int sw=0,sh=0; float sx=0,sy=0;
			const bool projected=SurfGetScreenSize(&sw,&sh) && LocalPlayWorldToScreen(g_tpsAimLast.point,&sx,&sy,sw,sh);
			snprintf(line,sizeof(line),"[Skeeto TPS ray] cmd=%d raw=%.5f/%.5f corrected=%.5f/%.5f eye=%.3f/%.3f/%.3f target=%.3f/%.3f/%.3f target_center_error=%.4f/%.4f px projection=%d",
				g_tpsAimLast.shaped.number,g_tpsAimLast.raw.angles[0],g_tpsAimLast.raw.angles[1],
				g_tpsAimLast.shaped.angles[0],g_tpsAimLast.shaped.angles[1],
				g_tpsAimLast.eye[0],g_tpsAimLast.eye[1],g_tpsAimLast.eye[2],
				g_tpsAimLast.point[0],g_tpsAimLast.point[1],g_tpsAimLast.point[2],
				projected?sx-sw*.5f:0.f,projected?sy-sh*.5f:0.f,projected?1:0); ConEcho(line);
			// Report the actual guarded direction at the desired target's depth.
			float forward[3],aim[3]; AngleVectors(g_tpsAimLast.shaped.angles[0],g_tpsAimLast.shaped.angles[1],forward);
			float distance2=0.f; for (int i=0;i<3;++i) {
				const float d=g_tpsAimLast.point[i]-g_tpsAimLast.eye[i]; distance2+=d*d;
			}
			const float distance=sqrtf(distance2);
			for (int i=0;i<3;++i) aim[i]=g_tpsAimLast.eye[i]+forward[i]*distance;
			const bool aimProjected=LocalPlayWorldToScreen(aim,&sx,&sy,sw,sh);
			snprintf(line,sizeof(line),"[Skeeto TPS AAC ray] aim_center_error=%.4f/%.4f px projection=%d",
				aimProjected?sx-sw*.5f:0.f,aimProjected?sy-sh*.5f:0.f,aimProjected?1:0); ConEcho(line);
		}
	}
}
void SurfDrawTpsAimCenter() {
	if (!g_tpsAimCenterVisible.load(std::memory_order_acquire) || SkeetoXhairSuppressed()
		|| g_xhairSettings.thirdPersonEnabled || !MenuEnsureSurf()) return;
	// Reuse the chosen static style, so the screenshot and game rendering agree.
	// Without a static/texture selection, native third person has no stock reticle:
	// provide a small center cross. The global crosshair visibility switch still wins.
	if (g_xhairSettings.enabled) { SurfDrawHudXhair(); return; }
	if (g_xhairSettings.textureEnabled) return;
	int sw=0,sh=0;
	if (!SurfGetScreenSize(&sw,&sh) || sw<80 || sh<80) return;
	const int x=sw/2,y=sh/2,arm=sh/180>3?sh/180:3;
	SurfColor(0,0,0,210);
	for (int d=-1;d<=1;++d) { SurfLine(x-arm-1,y+d,x+arm+1,y+d); SurfLine(x+d,y-arm-1,x+d,y+arm+1); }
	SurfColor(255,255,255,230); SurfLine(x-arm,y,x+arm,y); SurfLine(x,y-arm,x,y+arm);
}

bool XhairThirdPersonActive() {
	return g_shoulderMarkerActive.load(std::memory_order_acquire);
}

// Third-person fallback for the engine spread ring. The engine ring itself is
// centered and cannot be safely repositioned, so trace the real view ray on
// every Paint and draw a compact marker at its projected hit point.
// Disabled/first-person paths return before Trace/Surface work. No entity scan,
// no worker, no engine command; Paint/game thread only.
void SurfDrawThirdPersonAimMarker() {
	if (SkeetoXhairSuppressed()) return;
	if (!g_xhairSettings.thirdPersonEnabled || !XhairThirdPersonActive()) return;
	if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()) return;
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return;
	if (g_xhairHideScene.load(std::memory_order_relaxed)) return;
	if (!MenuEnsureSurf()) return;

	int sw = 0, sh = 0;
	if (!SurfGetScreenSize(&sw, &sh) || sw < 80 || sh < 80) return;

	float eye[3]{};
	if (!LocalEyePos(eye)) return;
	float angles[3]{};
	EngGetViewAngles(angles);
	if (g_optClientTpsAim && g_tpsAimLast.valid
		&& (g_tpsAimState==TpsAimState::Active || g_tpsAimState==TpsAimState::Guarding || g_tpsAimState==TpsAimState::Obstructed)
		&& g_tpsAimPose.pawn==EntGet(EngLocal()) && GetTickCount()-g_tpsAimLast.at<=100u)
		memcpy(angles,g_tpsAimLast.shaped.angles,sizeof(angles));
	float forward[3]{};
	AngleVectors(angles[0], angles[1], forward);
	float farPoint[3] = {
		eye[0] + forward[0] * 8192.f,
		eye[1] + forward[1] * 8192.f,
		eye[2] + forward[2] * 8192.f
	};
	float aimWorld[3] = { farPoint[0], farPoint[1], farPoint[2] };
	TraceResultPod tr{};
	void* local = EntGet(EngLocal());
	if (EngTraceLine(eye, farPoint, kMaskShot, local, &tr)
		&& tr.endpos[0] == tr.endpos[0] && tr.endpos[1] == tr.endpos[1]
		&& tr.endpos[2] == tr.endpos[2]) {
		aimWorld[0] = tr.endpos[0];
		aimWorld[1] = tr.endpos[1];
		aimWorld[2] = tr.endpos[2];
	}

	float sx = 0.f, sy = 0.f;
	if (!LocalPlayWorldToScreen(aimWorld, &sx, &sy, sw, sh)) return;
	const int cx = (int)(sx + 0.5f);
	const int cy = (int)(sy + 0.5f);
	const int ci = (g_xhairSettings.thirdPersonColor >= 0 && g_xhairSettings.thirdPersonColor < kXhairColorCount)
		? g_xhairSettings.thirdPersonColor : 1;
	const COLORREF rgb = kXhairColorRgb[ci];
	const int alpha = XhairRingAlphaEngine();
	// Size is a percentage on top of the resolution scale, so a 1080p player and a 4K player see the
	// same apparent marker. The old marker was a fixed 10px hairline, which read as too thin in game.
	int s = g_xhairSettings.thirdPersonSize;
	if (s < 60) s = 60;
	if (s > 320) s = 320;
	// Resolution-relative base: about 12 px of arm at 1080p, so the marker keeps the same apparent size
	// on other resolutions. The old marker was a fixed 10px hairline, which read as too thin in game.
	const XhairTpTune& tu = XhairTpT();
	// The tune values are design pixels, the same convention the static crosshair uses.
	const int base = (sh / 90) < 8 ? 8 : (sh / 90);
	const int arm = (base * tu.length * s) / 1000;
	const int thick = (base * tu.thick * s) / 1000;
	const int gapPx = (base * tu.gap * s) / 1000;
	const int dotSide = (base * tu.dot * s) / 1000;
	const int drawArm = arm < 2 ? 2 : arm;
	const int t = thick < 1 ? 1 : thick;
	const int half = t / 2;
	const int style = (g_xhairSettings.thirdPersonStyle >= 0 && g_xhairSettings.thirdPersonStyle < kXhairTpStyleCount) ? g_xhairSettings.thirdPersonStyle : 0;

	// Thickness is stacked symmetrically around the axis: stacking it to one side (as the first version
	// did) shifted the whole marker off the aim point and made it look crooked.
	auto armH = [&](int x0, int x1, int y) {
		for (int k = -half; k <= half; ++k) SurfLine(x0, y + k, x1, y + k);
	};
	auto armV = [&](int x, int y0, int y1) {
		for (int k = -half; k <= half; ++k) SurfLine(x + k, y0, x + k, y1);
	};
	auto dotAt = [&](int side) {
		if (side < 1) return;
		const int o = side / 2;
		SurfFill(cx - o, cy - o, cx - o + side, cy - o + side);
	};

	// One shape routine, drawn twice: a darker wider pass first, then the bright one on top.
	auto drawMarker = [&](int grow) {
		const int a = drawArm + grow;
		const int gp = gapPx > grow ? gapPx - grow : 0;
		if (style == 2) {          // plain centre dot
			dotAt(dotSide + grow * 2);
		} else if (style == 3) {   // four corners
			armH(cx - a, cx - gp, cy - a);
			armV(cx - a, cy - a, cy - gp);
			armH(cx + gp, cx + a, cy - a);
			armV(cx + a, cy - a, cy - gp);
			armH(cx - a, cx - gp, cy + a);
			armV(cx - a, cy + gp, cy + a);
			armH(cx + gp, cx + a, cy + a);
			armV(cx + a, cy + gp, cy + a);
		} else {                   // cross, optionally with a centre dot
			armH(cx - a, cx - gp, cy);
			armH(cx + gp, cx + a, cy);
			armV(cx, cy - a, cy - gp);
			armV(cx, cy + gp, cy + a);
			if (style == 1) dotAt(dotSide + grow * 2);
		}
	};

	SurfColor(0, 0, 0, alpha);
	drawMarker(1);
	SurfColor(GetRValue(rgb), GetGValue(rgb), GetBValue(rgb), alpha);
	drawMarker(0);
}


static void TpsAimSettingsSave(FILE* f) {
    if (!f) return;
    fprintf(f, "client_thirdperson_aim_aac=%d\n", g_optClientTpsAimAac ? 1 : 0);
    fprintf(f, "client_thirdperson_aim_fix=%d\n", g_optClientTpsAim ? 1 : 0);
}
static void TpsAimSettingsLoad(const char* key, const char* value) {
    if (!key || !value) return;
    int v = 0;
    if (!_stricmp(key, "client_thirdperson_aim_aac") && sscanf(value, "%d", &v) == 1) {
        if (g_optClientTpsAimAac != (v != 0))
            g_tpsAimResetRequested.store(true, std::memory_order_release);
        g_optClientTpsAimAac = v != 0;
        return;
    }
    if (!_stricmp(key, "client_thirdperson_aim_fix") && sscanf(value, "%d", &v) == 1) {
        g_optClientTpsAim = v != 0;
    }
}
struct TpsAimSettingsReg {
    TpsAimSettingsReg() {
        SkeetoSettingsRegister({ "tps_aim", &TpsAimSettingsSave, &TpsAimSettingsLoad, &TpsAimSettingsResetDefaults });
    }
};
static TpsAimSettingsReg g_tpsAimSettingsReg;

void TpsAimSettingsResetDefaults() {
    g_optClientTpsAim = false;
    g_optClientTpsAimAac = false;
    g_tpsAimResetRequested.store(true, std::memory_order_release);
}

void SkCmd_TpsAim(int* cmd) {
    const char* arg = CmdArg(cmd, 1);
    if (CmdArgC(cmd) > 2 || (arg[0] && strcmp(arg, "0") && strcmp(arg, "1") && _stricmp(arg, "status"))) {
        ConEcho("[Skeeto] skeeto_tps_aim 0|1|status");
        return;
    }
    if (!strcmp(arg, "0") || !strcmp(arg, "1")) {
        TpsAimSetEnabled(arg[0] == '1');
        RequestDeferredSettingsSave(GetTickCount() + 400u);
        MenuMarkDirty();
    }
    TpsAimRequestReport();
}

bool TpsAimMenuKey(int digit) {
	if (g_menuPage != kMenuPageTpsAim) return false;
	if (digit == 0) {
		g_menuPage = kMenuPageSkeetoScript;
		g_menuSub = 1;
		MenuMarkDirty();
		return true;
	}
	if (digit == 1) TpsAimToggleEnabled();
	else if (digit == 2) TpsAimToggleAac();
	else return false;
	SaveSettings();
	MenuMarkDirty();
	EngClientCmd("play buttons/button14");
	return true;
}
