#include "view/skeeto_freecam_fpb.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/skeeto_proxy_bridge.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "shared/skeeto_runtime.h"
#include "view/skeeto_freecam.h"
#include "shared/skeeto_local_draw_gate.h"
#include "shared/skeeto_ui_text.h"
#include "clientux/system/skeeto_script_extras.h"
#include "clientux/system/skeeto_netvars.h"
#include "settings/skeeto_settings_registry.h"
#include "view/skeeto_tps_aim.h"

#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <intrin.h>

using CreateInterfaceFn = void* (*)(const char*, int*);

extern HWND g_gameHwnd;
extern std::atomic<int> g_dbgLocalEnt;
bool EngGameUiVisible();
bool AfkWrite(uint8_t* p, const uint8_t* src, int n);
const char* CmdArg(const int* cmd, int i);
int CmdArgC(const int* cmd);

static bool EnsureDirectory(const wchar_t* path) {
	if (!path || !path[0]) return false;
	if (CreateDirectoryW(path, nullptr)) return true;
	if (GetLastError() != ERROR_ALREADY_EXISTS) return false;
	const DWORD attrs = GetFileAttributesW(path);
	return attrs != INVALID_FILE_ATTRIBUTES && (attrs & FILE_ATTRIBUTE_DIRECTORY) != 0;
}


bool g_optFreeCam = false;
bool g_optFreeCamHideVm = true;
int g_freeCamSpeed = 1000;
skeeto_fpb::Settings g_fpb{};
skeeto_fpb::ProfileStore g_fpbProfiles{};
wchar_t g_fpbPath[SKT_PATH_CAP]{};
skeeto_fpb::StudioInfo g_fpbStudio{};
skeeto_fpb::dynamic::Track g_fpbTrack{};
skeeto_fpb::viewcompat::CameraLatch g_fpbViewLatch{};
skeeto_fpb::freecamerabody::Transition g_fpbCamTransition{};
skeeto_fpb::viewcompat::Mode g_fpbViewMode = skeeto_fpb::viewcompat::Mode::Unknown;
bool g_fpbWorldBody = false;
bool g_fpbGateOpen = false;
float g_fpbViewHoriz = -1.f, g_fpbViewEyeZ = -1.f;
int g_fpbShoulderCached = -1;
char g_fpbStatus[128] = "关闭：原生可见性保持不变";
uint32_t g_fpbCamEpoch = 1;

enum class FreeCamState { Off, Waiting, Unsupported, Conflict, Idle, Flying, Paused };
static FreeCamState g_freeCamState = FreeCamState::Off;
bool g_freeCamFlying = false;
static bool g_freeCamPaused = false;
static bool g_freeCamHaveAim = false;
static float g_freeCamLockedAim[3]{};
static skeeto_freecam::Camera g_freeCam{};
static skeeto_freecam::Input g_freeCamInput{};
static skeeto_freecam::MouseQueue g_freeCamMouse{};
static void** g_freeCamViewSlot = nullptr;
static void** g_freeCamVmSlot = nullptr;
static std::atomic<void*> g_freeCamViewOriginal{nullptr};
static std::atomic<void*> g_freeCamVmOriginal{nullptr};
static bool g_freeCamViewHooked = false, g_freeCamVmHooked = false;
static bool g_freeCamViewRejected = false, g_freeCamVmRejected = false;
static DWORD g_freeCamTryAt = 0;
static unsigned g_freeCamTries = 0;
static bool g_freeCamDrawOpen = false;
static bool g_freeCamDrawRejected = false;
static HMODULE g_freeCamDrawMod = nullptr;

struct FreeCamCmd {
	uint32_t vtable;
	int number, tick;
	float angles[3], forward, side, up;
	unsigned buttons;
	unsigned char impulse, pad[3];
	int weaponselect, weaponsubtype, random_seed;
	short mousedx, mousedy;
};
static_assert(offsetof(FreeCamCmd, angles) == 0x0C
	&& offsetof(FreeCamCmd, buttons) == 0x24
	&& offsetof(FreeCamCmd, mousedx) == 0x38
	&& sizeof(FreeCamCmd) == 0x3C, "retail free-cam usercmd prefix");

// CViewSetup origin/angles on the verified L4D2 layout (four bytes earlier than SDK2013).
static constexpr unsigned kFreeCamViewOrigin = 60;
static constexpr unsigned kFreeCamViewAngles = 72;

// Local DrawModel JZ gate is shared with FPB via skeeto_local_draw_gate.h.
static bool FreeCamReadable(const void* p, size_t bytes) {
	return skmem::SpanProbeAt(p, bytes, (uintptr_t)_ReturnAddress());
}
static void FreeCamSetDrawLocal(bool enable);

static bool FreeCamWanted() {
	return g_optFreeCam && g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
}
bool FreeCamSceneReady() {
	return EngInGame() && !EngDrawingLoading() && !g_hudPostMissionQuiet
		&& !g_mapEnterGameThreadResetPending.load(std::memory_order_acquire);
}
bool ClientModeMoveWanted() {
	return (g_optClientTpsAim || FreeCamWanted()) && g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
}
static void FreeCamHaltMotion() {
	g_freeCam.Halt();
	g_freeCamInput = {};
	g_freeCamMouse.Drop();
}
void FreeCamSetFlying(bool on) {
	if (!on) {
		g_freeCamFlying = false;
		g_freeCamHaveAim = false;
		FreeCamHaltMotion();
		g_freeCam.ready = false;
		FreeCamSetDrawLocal(false);
		if (g_freeCamState == FreeCamState::Flying || g_freeCamState == FreeCamState::Paused)
			g_freeCamState = FreeCamWanted() ? FreeCamState::Idle : FreeCamState::Off;
		return;
	}
	if (!FreeCamWanted() || !FreeCamSceneReady()) return;
	g_freeCamFlying = true;
	g_freeCamHaveAim = false;
	FreeCamHaltMotion();
	g_freeCam.ready = false;
	g_freeCamState = FreeCamState::Waiting;
}
// End out-of-body flight across disconnect / load / map-enter. Option may stay on.
void FreeCamEndSession() {
	if (g_freeCamFlying || g_freeCamDrawOpen || g_freeCam.ready || g_freeCamHaveAim)
		FreeCamSetFlying(false);
	else
		FreeCamHaltMotion();
}
void FreeCamToggleFlying() {
	FreeCamSetFlying(!g_freeCamFlying);
}
const wchar_t* FreeCamStateText() {
	if (!g_optFreeCam) return UiText(UiId::FreeCamOff, L"已关闭");
	switch (g_freeCamState) {
	case FreeCamState::Unsupported: return UiText(UiId::FreeCamUnsupported, L"当前游戏版本不受支持，未改视角");
	case FreeCamState::Conflict: return UiText(UiId::FreeCamConflict, L"ClientMode 接口变化，已停止");
	case FreeCamState::Waiting: return UiText(UiId::FreeCamWaiting, L"等待 ClientMode 钩子就绪");
	case FreeCamState::Idle: return UiText(UiId::FreeCamIdle, L"已就绪 — 绑定 skeeto_freecam 或「立即切换」");
	case FreeCamState::Flying: return UiText(UiId::FreeCamFlying, L"飞行中");
	case FreeCamState::Paused: return UiText(UiId::FreeCamPaused, L"已暂停（菜单 / 失焦）");
	default: return UiText(UiId::FreeCamOff, L"已关闭");
	}
}
static void __fastcall Hooked_FreeCamOverrideView(void* self, void*, void* setup);
static bool __fastcall Hooked_FreeCamShouldDrawViewModel(void* self, void*);
static bool FreeCamSwapSlot(void** slot, void* expected, void* next) {
	if (!slot || !FreeCamReadable(slot, sizeof(void*))) return false;
	DWORD old = 0;
	if (!VirtualProtect(slot, sizeof(void*), PAGE_EXECUTE_READWRITE, &old)) return false;
	const bool ok = InterlockedCompareExchangePointer((void* volatile*)slot, next, expected) == expected;
	DWORD unused = 0;
	VirtualProtect(slot, sizeof(void*), old, &unused);
	return ok;
}
static void FreeCamUnhookView() {
	if (g_freeCamViewHooked && g_freeCamViewSlot) {
		FreeCamSwapSlot(g_freeCamViewSlot, (void*)&Hooked_FreeCamOverrideView,
			g_freeCamViewOriginal.load(std::memory_order_acquire));
		g_freeCamViewHooked = false;
	}
}
static void FreeCamUnhookVm() {
	if (g_freeCamVmHooked && g_freeCamVmSlot) {
		FreeCamSwapSlot(g_freeCamVmSlot, (void*)&Hooked_FreeCamShouldDrawViewModel,
			g_freeCamVmOriginal.load(std::memory_order_acquire));
		g_freeCamVmHooked = false;
	}
}

static bool FreeCamReadView(void* setup, skeeto_freecam::Vec3* origin, skeeto_freecam::Vec3* angles) {
	if (!setup || !origin || !angles) return false;
	int w = 0, h = 0;
	float fov = 0.f, fovVm = 0.f, zNear = 0.f, zFar = 0.f;
	if (!FreeCamReadable(setup, 92)) return false;
	memcpy(&w, (char*)setup + 16, 4);
	memcpy(&h, (char*)setup + 24, 4);
	memcpy(&fov, (char*)setup + 52, 4);
	memcpy(&fovVm, (char*)setup + 56, 4);
	memcpy(origin, (char*)setup + kFreeCamViewOrigin, 12);
	memcpy(angles, (char*)setup + kFreeCamViewAngles, 12);
	memcpy(&zNear, (char*)setup + 84, 4);
	memcpy(&zFar, (char*)setup + 88, 4);
	return w >= 64 && w <= 32768 && h >= 64 && h <= 32768
		&& std::isfinite(fov) && fov >= 35.f && fov <= 160.f
		&& std::isfinite(fovVm) && fovVm > 20.f && fovVm < 180.f
		&& skeeto_freecam::Finite(*origin) && skeeto_freecam::Finite(*angles)
		&& std::fabs(angles->x) <= 90.f && std::fabs(angles->y) <= 720.f
		&& std::isfinite(zNear) && zNear > 0.f && zNear < 100.f
		&& std::isfinite(zFar) && zFar > zNear + 100.f && zFar < 2000000.f;
}
static bool FreeCamWriteView(void* setup, const skeeto_freecam::Vec3& origin, const skeeto_freecam::Vec3& angles) {
	if (!setup || !FreeCamReadable(setup, 92)) return false;
	memcpy((char*)setup + kFreeCamViewOrigin, &origin, 12);
	memcpy((char*)setup + kFreeCamViewAngles, &angles, 12);
	return true;
}
static void FreeCamSetDrawLocal(bool enable) {
	if (GetCurrentThreadId() != g_paintTid) return;
	if (!enable) {
		if (!g_freeCamDrawOpen) return;
		skeeto_local_draw::Release(skeeto_local_draw::Owner::FreeCam, g_paintTid, AfkWrite, IsExec);
		g_freeCamDrawOpen = false;
		g_freeCamDrawMod = nullptr;
		g_freeCamDrawRejected = skeeto_local_draw::Rejected();
		return;
	}
	if (g_freeCamDrawOpen) return;
	if (skeeto_local_draw::Acquire(skeeto_local_draw::Owner::FreeCam, g_paintTid, AfkWrite, IsExec)) {
		g_freeCamDrawOpen = true;
		g_freeCamDrawMod = GetModuleHandleA("client.dll");
		g_freeCamDrawRejected = false;
	} else {
		g_freeCamDrawRejected = skeeto_local_draw::Rejected();
	}
}

// ---- First-person body (Lux Advanced): shared DrawModel gate + Studio draw decorate ----
// Visual-Effects path: open the local DrawModel JZ, decorate ONLY the Studio DrawModel[25]
// temporary bone matrices. Never hook TerrorPlayer BuildTransformations / never write 0x6c0.
using FpbStudioFn = void(__thiscall*)(void*, void*, const void*, float(*)[3][4], float*, float*, const float*, int);
static void** g_fpbStudioSlot = nullptr;
static FpbStudioFn g_fpbStudioOriginal = nullptr;
static bool g_fpbStudioHooked = false;
static bool g_fpbStudioFailed = false;
static bool g_fpbDecorate = false;
static void* g_fpbLocalEnt = nullptr;
static float g_fpbViewOffset[3]{};
static bool g_fpbHaveViewOffset = false;
static skeeto_fpb::dynamic::Vec3 g_fpbMotionVelocity{};
void FpbResetTrack() {
	g_fpbTrack.Reset();
	g_fpbCamEpoch++;
}
bool FpbLoadProfiles() {
	g_fpbProfiles.Clear();
	if (!g_fpbPath[0]) return false;
	HANDLE file = CreateFileW(g_fpbPath, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) {
		const DWORD err = GetLastError();
		return err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND;
	}
	LARGE_INTEGER size{};
	DWORD read = 0;
	char buf[256 * 1024 + 1];
	const bool ok = GetFileSizeEx(file, &size) && size.QuadPart >= 0 && size.QuadPart <= 256 * 1024
		&& ReadFile(file, buf, (DWORD)size.QuadPart, &read, nullptr) && read == (DWORD)size.QuadPart;
	CloseHandle(file);
	if (!ok) return false;
	buf[read] = 0;
	skeeto_fpb::ProfileStore parsed{};
	if (!skeeto_fpb::ParseProfiles(buf, read, &parsed)) return false;
	g_fpbProfiles = parsed;
	return true;
}
bool FpbSaveProfiles() {
	if (!g_fpbPath[0]) return false;
	char buf[256 * 1024];
	size_t length = 0;
	if (!skeeto_fpb::FormatProfiles(g_fpbProfiles, buf, sizeof(buf), &length) || !length)
		return false;
	wchar_t parent[SKT_PATH_CAP], temporary[SKT_PATH_CAP];
	const size_t pathLength = std::wcslen(g_fpbPath);
	if (pathLength + 5 > _countof(temporary)) return false;
	std::memcpy(temporary, g_fpbPath, pathLength * sizeof(wchar_t));
	std::memcpy(temporary + pathLength, L".tmp", 5 * sizeof(wchar_t));
	std::memcpy(parent, g_fpbPath, (pathLength + 1) * sizeof(wchar_t));
	wchar_t* filename = std::wcsrchr(parent, L'\\');
	if (!filename) return false;
	*filename = 0;
	wchar_t* folder = std::wcsrchr(parent, L'\\');
	if (!folder) return false;
	*folder = 0;
	if (!EnsureDirectory(parent)) return false;
	*folder = L'\\';
	if (!EnsureDirectory(parent)) return false;
	HANDLE file = CreateFileW(temporary, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
	if (file == INVALID_HANDLE_VALUE) return false;
	DWORD written = 0;
	bool ok = WriteFile(file, buf, (DWORD)length, &written, nullptr)
		&& written == length && FlushFileBuffers(file);
	if (!CloseHandle(file)) ok = false;
	if (ok) ok = MoveFileExW(temporary, g_fpbPath, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
	if (!ok) DeleteFileW(temporary);
	return ok;
}
static void __fastcall Hooked_FpbStudio(void* self, void*, void* results, const void* info,
	float (*bones)[3][4], float* flex, float* delayed, const float* origin, int flags);

static bool FpbWanted() {
	return g_fpb.enabled && g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
}
static bool FpbShoulderThirdPerson() {
	return CvarGetIntRange("c_thirdpersonshoulder", 0, 1, 0) != 0;
}
static bool FpbStudioPeOk(HMODULE mod) {
	if (!mod) return false;
	const auto dos = (const IMAGE_DOS_HEADER*)mod;
	if (dos->e_magic != IMAGE_DOS_SIGNATURE || dos->e_lfanew <= 0 || dos->e_lfanew > 4096)
		return false;
	const auto pe = (const IMAGE_NT_HEADERS32*)((const uint8_t*)mod + dos->e_lfanew);
	if (pe->Signature != IMAGE_NT_SIGNATURE
		|| pe->FileHeader.Machine != IMAGE_FILE_MACHINE_I386
		|| pe->OptionalHeader.Magic != IMAGE_NT_OPTIONAL_HDR32_MAGIC)
		return false;
	// Same SizeOfImage profiles L4D2-Visual-Effects accepts; stamp is the
	// 2026-11-25 retail studiorender.dll (0x6AF27334).
	const DWORD stamp = pe->FileHeader.TimeDateStamp;
	const DWORD image = pe->OptionalHeader.SizeOfImage;
	return stamp == 0x6AF27334u && (image == 0x453000u || image == 0x653000u);
}
static void FpbRemoveStudioHook() {
	if (!g_fpbStudioHooked || !g_fpbStudioSlot) return;
	void* cur = nullptr;
	if (skmem::Copy(&cur, g_fpbStudioSlot, sizeof(cur)) && cur == (void*)&Hooked_FpbStudio)
		VtProtectWrite(g_fpbStudioSlot, (void*)g_fpbStudioOriginal, nullptr);
	g_fpbStudioHooked = false;
	g_fpbStudioSlot = nullptr;
	g_fpbStudioOriginal = nullptr;
}
static bool FpbInstallStudioHook() {
	if (g_fpbStudioFailed || g_fpbStudioHooked) return g_fpbStudioHooked;
	HMODULE studio = GetModuleHandleA("studiorender.dll");
	if (!studio || !FpbStudioPeOk(studio)) {
		g_fpbStudioFailed = true;
		return false;
	}
	auto factory = (CreateInterfaceFn)GetProcAddress(studio, "CreateInterface");
	if (!factory) { g_fpbStudioFailed = true; return false; }
	void* obj = factory("VStudioRender026", nullptr);
	if (!obj || !FreeCamReadable(obj, sizeof(void*))) { g_fpbStudioFailed = true; return false; }
	void** table = nullptr;
	if (!skmem::Copy(&table, obj, sizeof(table)) || !table
		|| !FreeCamReadable(table, 26 * sizeof(void*))) {
		g_fpbStudioFailed = true;
		return false;
	}
	void** slot = table + 25;
	void* upstream = nullptr;
	if (!skmem::Copy(&upstream, slot, sizeof(upstream)) || !IsExec(upstream)) {
		g_fpbStudioFailed = true;
		return false;
	}
	if (!VtProtectWrite(slot, (void*)&Hooked_FpbStudio, nullptr)) {
		g_fpbStudioFailed = true;
		return false;
	}
	g_fpbStudioSlot = slot;
	g_fpbStudioOriginal = (FpbStudioFn)upstream;
	g_fpbStudioHooked = true;
	Log("fpb: hooked Studio DrawModel slot=25");
	return true;
}
static bool FpbSampleLiveCamera(skeeto_fpb::dynamic::CameraPose& pose) {
	if (!g_engine || !EngInGame() || EngDrawingLoading()) return false;
	using MatFn = const float*(__thiscall*)(void*);
	static MatFn s_clip = nullptr, s_view = nullptr;
	static bool s_resolved = false;
	if (!s_resolved) {
		s_resolved = true;
		s_clip = (MatFn)VGet(g_engine, 37);
		s_view = (MatFn)VGet(g_engine, 38);
		if (!IsExec((void*)s_clip) || !IsExec((void*)s_view)) {
			s_clip = nullptr;
			s_view = nullptr;
		}
	}
	if (!s_clip || !s_view) return false;
	const float* clip = s_clip(g_engine);
	const float* view = s_view(g_engine);
	if (!clip || !view || !FreeCamReadable(clip, 64) || !FreeCamReadable(view, 64)) return false;
	float clipCopy[16], viewCopy[16];
	std::memcpy(clipCopy, clip, 64);
	std::memcpy(viewCopy, view, 64);
	return skeeto_fpb::dynamic::CameraFromMatrices(viewCopy, clipCopy, pose);
}
static void __fastcall Hooked_FpbStudio(void* self, void*, void* results, const void* info,
	float (*bones)[3][4], float* flex, float* delayed, const float* origin, int flags) {
	FpbStudioFn original = g_fpbStudioOriginal;
	if (!original) return;
	if (!g_fpbDecorate || !info || !bones || !origin || !g_fpbLocalEnt
		|| skeeto_fpb::freecamerabody::PassOriginalStudio(g_freeCamFlying)) {
		original(self, results, info, bones, flex, delayed, origin, flags);
		return;
	}
	// DrawModelInfo_t: +0 = studiohdr_t* (raw MDL), +24 = IClientRenderable*.
	void* raw = nullptr;
	void* renderable = nullptr;
	if (!skmem::Copy(&raw, info, sizeof(raw)) || !raw
		|| !skmem::Copy(&renderable, (const uint8_t*)info + 24, sizeof(renderable))
		|| renderable != (void*)((uintptr_t)g_fpbLocalEnt + 4)) {
		original(self, results, info, bones, flex, delayed, origin, flags);
		return;
	}
	int count = 0;
	uint32_t magic = 0;
	if (!skmem::Copy(&magic, raw, sizeof(magic)) || magic != 0x54534449u
		|| !skmem::Copy(&count, (const uint8_t*)raw + 0x9c, sizeof(count))
		|| count <= 0 || count > skeeto_fpb::kMaxBones) {
		original(self, results, info, bones, flex, delayed, origin, flags);
		return;
	}
	const bool wantParts = g_fpb.hideHead || g_fpb.hideArms;
	const bool wantDynamic = g_fpb.dynamicAnchor;
	const bool wantOffset = g_fpb.forward != 0.f || g_fpb.right != 0.f || g_fpb.up != 0.f;
	if (!wantParts && !wantDynamic && !wantOffset) {
		original(self, results, info, bones, flex, delayed, origin, flags);
		return;
	}
	skeeto_fpb::dynamic::CameraPose cam{};
	const bool haveCam = FpbSampleLiveCamera(cam);
	// Paint opens the gate before Studio sees the current render camera.
	// An ambiguous FPB-only draw must not show the untouched local model;
	// positively identified third-person views still use Source's original draw.
	if (g_fpb.thirdPersonCompat && g_fpbGateOpen) {
		using skeeto_fpb::viewcompat::Mode;
		const Mode view = haveCam && g_fpbHaveViewOffset
			? skeeto_fpb::viewcompat::ClassifyEye(cam, origin, g_fpbViewOffset, g_fpbMotionVelocity)
			: Mode::Unknown;
		if (view == Mode::Unknown) return;
		if (view == Mode::Third) {
			original(self, results, info, bones, flex, delayed, origin, flags);
			return;
		}
	}
	float temp[skeeto_fpb::kMaxBones][3][4];
	if (!skmem::Copy(temp, bones, count * sizeof(temp[0]))) {
		original(self, results, info, bones, flex, delayed, origin, flags);
		return;
	}
	for (int i = 0; i < count; ++i) {
		if (!skeeto_fpb::MatrixOk(temp[i])) {
			original(self, results, info, bones, flex, delayed, origin, flags);
			return;
		}
	}
	if (g_fpbStudio.raw != raw || g_fpbStudio.count != count) {
		if (!skeeto_fpb::LoadStudio(raw, count, g_fpbStudio)) {
			original(self, results, info, bones, flex, delayed, origin, flags);
			return;
		}
		g_fpbTrack.Reset();
	}
	bool changed = false;
	float shift[3]{};
	if (wantDynamic && haveCam) {
		const auto rig = skeeto_fpb::dynamic::DiscoverRig(g_fpbStudio, g_fpb.fallbackEyeHeight);
		const auto* mod = skeeto_fpb::FindProfile(g_fpbProfiles, g_fpbStudio.modelName, g_fpbStudio.checksum);
		const auto resolved = skeeto_fpb::dynamic::Compute(
			g_fpbStudio, rig, temp, cam, g_fpb, mod, g_fpbCamEpoch, GetTickCount64(), g_fpbTrack);
		if (resolved.ok && rig.anchor >= 0 && rig.anchor < count) {
			const auto pivot = skeeto_fpb::dynamic::Location(temp[rig.anchor]);
			if (skeeto_fpb::dynamic::Transform(temp, count, pivot, resolved.translation, resolved.yawRadians)) {
				shift[0] = resolved.translation.x;
				shift[1] = resolved.translation.y;
				shift[2] = resolved.translation.z;
				changed = true;
			}
		}
	}
	if (!changed && wantOffset) {
		if (haveCam && skeeto_fpb::dynamic::ManualOffset(cam, g_fpb.forward, g_fpb.right, g_fpb.up, shift)) {
			skeeto_fpb::ApplyOffset(temp, count, shift);
			changed = true;
		}
	}
	if (wantParts) {
		skeeto_fpb::ApplyParts(temp, count, g_fpbStudio.plan, g_fpb.hideHead, g_fpb.hideArms);
		changed = true;
	}
	float adjOrigin[3] = { origin[0], origin[1], origin[2] };
	if (changed && (shift[0] != 0.f || shift[1] != 0.f || shift[2] != 0.f)) {
		adjOrigin[0] += shift[0];
		adjOrigin[1] += shift[1];
		adjOrigin[2] += shift[2];
	}
	original(self, results, info, changed ? temp : bones, flex, delayed, changed ? adjOrigin : origin, flags);
}
static void FpbSetGate(bool enable) {
	if (GetCurrentThreadId() != g_paintTid) return;
	if (!enable) {
		if (!g_fpbGateOpen) return;
		skeeto_local_draw::Release(skeeto_local_draw::Owner::Fpb, g_paintTid, AfkWrite, IsExec);
		g_fpbGateOpen = false;
		return;
	}
	if (g_fpbGateOpen) return;
	if (skeeto_local_draw::Acquire(skeeto_local_draw::Owner::Fpb, g_paintTid, AfkWrite, IsExec))
		g_fpbGateOpen = true;
	else if (skeeto_local_draw::Rejected()) {
		static bool logged = false;
		if (!logged) { logged = true; Log("fpb: local DrawModel gate rejected"); }
	}
}
void FpbEndSession() {
	g_fpbDecorate = false;
	g_fpbLocalEnt = nullptr;
	g_fpbWorldBody = false;
	g_fpbStudio = {};
	g_fpbTrack.Reset();
	g_fpbViewLatch.Reset();
	g_fpbCamTransition.Reset();
	g_fpbViewMode = skeeto_fpb::viewcompat::Mode::Unknown;
	g_fpbViewHoriz = g_fpbViewEyeZ = -1.f;
	g_fpbShoulderCached = -1;
	g_fpbCamEpoch++;
	std::snprintf(g_fpbStatus, sizeof(g_fpbStatus), "关闭：原生可见性保持不变");
	FpbSetGate(false);
	FpbRemoveStudioHook();
}
static bool FpbForcedThirdPerson(const void* ent) {
	const int attackerOffsets[] = {g_offTongueOwner, g_offPounceAttacker, g_offJockeyAttacker,
		g_offCarryAttacker, g_offPummelAttacker};
	for (int offset : attackerOffsets) {
		int handle = 0;
		if (EntRead(ent, offset, &handle) && EntIndexFromHandle(handle) > 0)
			return true;
	}

	// The second float in m_staggerTimer is the end time on the client clock.
	float end = 0.f;
	if (g_offStaggerTimer < 0 || g_offStaggerTimer > skmem::kEntFieldMaxOff - 4
		|| !EntRead(ent, g_offStaggerTimer + 4, &end) || !(end > 0.f)) return false;
	const float now = EngClientCurTime();
	const float remaining = end - now;
	return now > 0.f && remaining > 0.f && remaining <= 5.f;
}

static skeeto_fpb::viewcompat::Observation ObservePlayerView(const void* ent, std::optional<bool> shoulder,
	float* offset, bool& haveOffset, skeeto_fpb::dynamic::Vec3& motion) {
	skeeto_fpb::dynamic::CameraPose cam{};
	float origin[3]{};
	const bool haveCam = FpbSampleLiveCamera(cam);
	const bool haveOrigin = g_offOrigin >= 0 && g_offOrigin <= 0x4000
		&& EntReadBlock(ent, g_offOrigin, origin, sizeof(origin));
	skeeto_fpb::viewcompat::Observation evidence{};
	haveOffset = EntReadBlock(ent, g_offViewOffset, offset, 3*sizeof(float));
	motion = {};
	int flags = 0;
	float velocity[3]{};
	constexpr int kOnGround = 1;
	if (haveOffset
		&& EntReadBlock(ent, g_offAbsVelocity, velocity, sizeof(velocity))) {
		const bool airborne = EntRead(ent, g_offFlags, &flags) && !(flags & kOnGround);
		motion = { velocity[0], velocity[1], airborne ? velocity[2] : 0.f };
	}
	if (haveCam && haveOrigin) {
		evidence = skeeto_fpb::viewcompat::Classify(cam, origin, shoulder);
		if (haveOffset)
			evidence.evidence = skeeto_fpb::viewcompat::ClassifyEye(
				cam, origin, offset, motion);
	}
	// A shoulder toggle can outlive the actual camera after bot takeover.
	if (shoulder && *shoulder && (!haveOffset || evidence.evidence != skeeto_fpb::viewcompat::Mode::First))
		evidence.evidence = skeeto_fpb::viewcompat::Mode::Third;
	return evidence;
}

bool SamplePlayingCamera(const void* ent, bool& third, bool& shoulder) {
	if (!ent || g_freeCamFlying || FpbForcedThirdPerson(ent) || ScriptExtrasLocalOnLadder()) return false;
	float offset[3]{};
	bool haveOffset = false;
	skeeto_fpb::dynamic::Vec3 motion{};
	shoulder = FpbShoulderThirdPerson();
	const auto view = ObservePlayerView(ent, shoulder, offset, haveOffset, motion);
	if (!haveOffset || view.horizontal < 0.f || view.evidence == skeeto_fpb::viewcompat::Mode::Unknown) return false;
	third = view.evidence == skeeto_fpb::viewcompat::Mode::Third;
	return true;
}

void FpbPaintPump() {
	if (GetCurrentThreadId() != g_paintTid) return;
	if (!FpbWanted() || !FreeCamSceneReady()) {
		g_fpbDecorate = false;
		g_fpbLocalEnt = nullptr;
		g_fpbWorldBody = false;
		if (g_fpbGateOpen) FpbSetGate(false);
		if (!FpbWanted()) {
			g_fpbStudio = {};
			g_fpbTrack.Reset();
			g_fpbViewLatch.Reset();
			g_fpbCamTransition.Reset();
			if (g_fpbStudioHooked) FpbRemoveStudioHook();
			std::snprintf(g_fpbStatus, sizeof(g_fpbStatus), "关闭：原生可见性保持不变");
		} else {
			std::snprintf(g_fpbStatus, sizeof(g_fpbStatus), "等待有效游戏场景");
		}
		return;
	}
	if (g_fpbCamTransition.Update(g_freeCamFlying))
		g_fpbViewLatch.Reset();
	const int localIdx = g_dbgLocalEnt.load(std::memory_order_relaxed);
	const int life = g_dbgLifeState.load(std::memory_order_relaxed);
	const int team = g_dbgLocalTeam.load(std::memory_order_relaxed);
	const int obs = g_dbgObsMode.load(std::memory_order_relaxed);
	void* ent = (localIdx > 0) ? EntGet(localIdx) : nullptr;
	const bool aliveSurvivor = ent && team == 2 && life == 0 && obs <= 0;
	if (!aliveSurvivor) {
		g_fpbDecorate = false;
		g_fpbLocalEnt = nullptr;
		g_fpbWorldBody = false;
		FpbSetGate(false);
		std::snprintf(g_fpbStatus, sizeof(g_fpbStatus), "非正常存活本机求生者：不修改原生绘制");
		return;
	}
	// Forced camera transitions can start while the view matrix still resembles first person.
	if (!g_freeCamFlying && FpbForcedThirdPerson(ent)) {
		if (g_fpbDecorate) FpbResetTrack();
		g_fpbDecorate = false;
		g_fpbLocalEnt = nullptr;
		g_fpbWorldBody = false;
		FpbSetGate(false);
		g_fpbViewMode = g_fpbViewLatch.Update(
			skeeto_fpb::viewcompat::Mode::Third, GetTickCount64(), g_fpbCamEpoch);
		g_fpbViewHoriz = g_fpbViewEyeZ = -1.f;
		std::snprintf(g_fpbStatus, sizeof(g_fpbStatus), "被控或硬直：恢复原生模型");
		return;
	}
	if (g_fpb.hideOnLadder && ScriptExtrasLocalOnLadder()) {
		g_fpbDecorate = false;
		g_fpbLocalEnt = nullptr;
		g_fpbWorldBody = false;
		FpbSetGate(false);
		std::snprintf(g_fpbStatus, sizeof(g_fpbStatus), "爬梯：隐藏第一人称身体");
		return;
	}
	const bool shoulderOn = FpbShoulderThirdPerson();
	const bool shoulderStarted = shoulderOn && g_fpbShoulderCached != 1;
	g_fpbShoulderCached = shoulderOn ? 1 : 0;
	const std::optional<bool> shoulder = shoulderOn;
	const auto bodyMode = skeeto_fpb::freecamerabody::Choose(
		g_freeCamFlying, g_fpb.thirdPersonCompat, shoulder);
	if (bodyMode == skeeto_fpb::freecamerabody::Mode::NativeThirdPerson) {
		g_fpbDecorate = false;
		g_fpbLocalEnt = nullptr;
		g_fpbWorldBody = false;
		FpbSetGate(false);
		std::snprintf(g_fpbStatus, sizeof(g_fpbStatus), "FreeCamera：原生第三人称绘制");
		return;
	}
	if (bodyMode == skeeto_fpb::freecamerabody::Mode::NormalView && g_fpb.thirdPersonCompat) {
		const auto evidence = ObservePlayerView(ent, shoulder, g_fpbViewOffset, g_fpbHaveViewOffset, g_fpbMotionVelocity);
		if (shoulderStarted) g_fpbViewLatch.Reset();
		g_fpbViewHoriz = evidence.horizontal;
		g_fpbViewEyeZ = evidence.eyeHeight;
		g_fpbViewMode = g_fpbViewLatch.Update(evidence.evidence, GetTickCount64(), g_fpbCamEpoch);
		if (g_fpbViewMode != skeeto_fpb::viewcompat::Mode::First) {
			g_fpbDecorate = false;
			g_fpbLocalEnt = nullptr;
			g_fpbWorldBody = false;
			FpbSetGate(false);
			std::snprintf(g_fpbStatus, sizeof(g_fpbStatus),
				g_fpbViewMode == skeeto_fpb::viewcompat::Mode::Third
					? "第三人称：恢复原生模型" : "视角未确认：保持原生模型");
			return;
		}
	} else if (g_fpbViewMode != skeeto_fpb::viewcompat::Mode::Unknown) {
		g_fpbViewLatch.Reset();
		g_fpbViewMode = skeeto_fpb::viewcompat::Mode::Unknown;
		g_fpbViewHoriz = g_fpbViewEyeZ = -1.f;
	}
	FpbInstallStudioHook();
	g_fpbLocalEnt = ent;
	g_fpbDecorate = true;
	g_fpbWorldBody = (bodyMode == skeeto_fpb::freecamerabody::Mode::WorldAnchored);
	FpbSetGate(true);
	std::snprintf(g_fpbStatus, sizeof(g_fpbStatus),
		g_fpbWorldBody ? "FreeCamera：本机模型保留世界原位（原生骨骼）"
			: "本机原生 DrawModel 分支已放行");
}

void FreeCamApplyCreateMove(void* command) {
	if (!command || !FreeCamReadable(command, sizeof(FreeCamCmd))) return;
	FreeCamCmd* cmd = (FreeCamCmd*)command;
	if (cmd->number < 0) return;
	if (!g_freeCamHaveAim) {
		g_freeCamLockedAim[0] = cmd->angles[0];
		g_freeCamLockedAim[1] = cmd->angles[1];
		g_freeCamLockedAim[2] = cmd->angles[2];
		g_freeCamHaveAim = true;
	}
	// Flight keys come from the physical keyboard, never from usercmd buttons.
	// Reading IN_DUCK/IN_JUMP would briefly leak crouch/jump to the server body.
	const bool focused = GetForegroundWindow() == g_gameHwnd;
	if (!g_freeCamPaused && focused) {
		g_freeCamMouse.Push(cmd->mousedx, cmd->mousedy);
		const auto down = [](int vk) { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
		skeeto_freecam::Input in{};
		in.forward = (float)((int)down('W') - (int)down('S'));
		in.side = (float)((int)down('D') - (int)down('A'));
		in.up = (float)((int)down(VK_SPACE)
			- (int)(down(VK_SHIFT) || down(VK_LSHIFT) || down(VK_RSHIFT)
				|| down(VK_CONTROL) || down(VK_LCONTROL) || down(VK_RCONTROL)));
		g_freeCamInput = in;
	} else {
		g_freeCamInput = {};
		g_freeCamMouse.Drop();
	}
	cmd->angles[0] = g_freeCamLockedAim[0];
	cmd->angles[1] = g_freeCamLockedAim[1];
	cmd->angles[2] = g_freeCamLockedAim[2];
	cmd->forward = cmd->side = cmd->up = 0.f;
	cmd->buttons = 0;
	cmd->impulse = 0;
	cmd->weaponselect = 0;
	cmd->mousedx = cmd->mousedy = 0;
	EngSetViewAngles(g_freeCamLockedAim);
}
static void __fastcall Hooked_FreeCamOverrideView(void* self, void*, void* setup) {
	using Fn = void(__thiscall*)(void*, void*);
	Fn original = (Fn)g_freeCamViewOriginal.load(std::memory_order_acquire);
	if (original) original(self, setup);
	if (GetCurrentThreadId() != g_paintTid || !TpsAimIsPrimaryMode(self)) return;
	g_tpsAimMode = self;
	if (EngDrawingLoading()
		|| g_mapEnterGameThreadResetPending.load(std::memory_order_acquire)) return;
	if (!FreeCamWanted() || !g_freeCamFlying || !setup) return;
	// Leave the native view alone outside an active in-game scene, and while paused.
	if (!FreeCamSceneReady()) {
		FreeCamEndSession();
		return;
	}
	if (g_freeCamPaused) {
		FreeCamHaltMotion();
		g_freeCamState = FreeCamState::Paused;
		return;
	}
	skeeto_freecam::Vec3 origin{}, angles{};
	if (!FreeCamReadView(setup, &origin, &angles)) return;
	g_freeCam.speed = (float)skeeto_freecam::ClampSpeed(g_freeCamSpeed);
	if (!g_freeCam.ready) g_freeCam.Start(origin, angles);
	if (!g_freeCam.ready) return;
	g_freeCam.Frame(g_freeCamInput, g_freeCamMouse, skeeto_freecam::Camera::Clock::now());
	if (!FreeCamWriteView(setup, g_freeCam.origin, g_freeCam.angles)) {
		FreeCamSetFlying(false);
		g_freeCamState = FreeCamState::Conflict;
		return;
	}
	g_freeCamState = FreeCamState::Flying;
}
static bool __fastcall Hooked_FreeCamShouldDrawViewModel(void* self, void*) {
	using Fn = bool(__thiscall*)(void*);
	Fn original = (Fn)g_freeCamVmOriginal.load(std::memory_order_acquire);
	const bool native = original ? original(self) : true;
	if (GetCurrentThreadId() != g_paintTid || !TpsAimIsPrimaryMode(self)) return native;
	g_tpsAimMode = self;
	if (FreeCamWanted() && g_freeCamFlying && g_optFreeCamHideVm) return false;
	return native;
}
static bool FreeCamResolveView() {
	if (g_freeCamViewRejected || !g_tpsAimResolved || !g_tpsAimClient || !g_tpsAimMode) return false;
	void** vt = *(void***)g_tpsAimMode;
	if (!FreeCamReadable(vt, 31 * sizeof(void*)) || !IsExec(vt[19])) return false;
	void* original = g_freeCamViewOriginal.load(std::memory_order_acquire);
	if (original && (&vt[19] != g_freeCamViewSlot || vt[19] != original)) {
		g_freeCamViewRejected = true;
		g_freeCamState = FreeCamState::Conflict;
		return false;
	}
	if (!original) {
		g_freeCamViewSlot = &vt[19];
		g_freeCamViewOriginal.store(vt[19], std::memory_order_release);
	}
	HMODULE pinned = nullptr;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
		(LPCSTR)&Hooked_FreeCamOverrideView, &pinned)) return false;
	if (!FreeCamSwapSlot(g_freeCamViewSlot, g_freeCamViewOriginal.load(std::memory_order_acquire),
		(void*)&Hooked_FreeCamOverrideView)) {
		g_freeCamViewRejected = true;
		g_freeCamState = FreeCamState::Conflict;
		return false;
	}
	g_freeCamViewHooked = true;
	return true;
}
static bool FreeCamResolveVm() {
	if (g_freeCamVmRejected || !g_tpsAimResolved || !g_tpsAimClient || !g_tpsAimMode) return false;
	if (!g_optFreeCamHideVm) return true;
	void** vt = *(void***)g_tpsAimMode;
	if (!FreeCamReadable(vt, 31 * sizeof(void*)) || !IsExec(vt[30])) return false;
	void* original = g_freeCamVmOriginal.load(std::memory_order_acquire);
	if (original && (&vt[30] != g_freeCamVmSlot || vt[30] != original)) {
		g_freeCamVmRejected = true;
		return false;
	}
	if (!original) {
		g_freeCamVmSlot = &vt[30];
		g_freeCamVmOriginal.store(vt[30], std::memory_order_release);
	}
	HMODULE pinned = nullptr;
	if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
		(LPCSTR)&Hooked_FreeCamShouldDrawViewModel, &pinned)) return false;
	if (!FreeCamSwapSlot(g_freeCamVmSlot, g_freeCamVmOriginal.load(std::memory_order_acquire),
		(void*)&Hooked_FreeCamShouldDrawViewModel)) {
		g_freeCamVmRejected = true;
		return false;
	}
	g_freeCamVmHooked = true;
	return true;
}
void FreeCamPaintPump() {
	if (GetCurrentThreadId() != g_paintTid) return;
	const bool wanted = FreeCamWanted();
	// Off path: teardown only. Do not call EngInGame / EngDrawingLoading while idle.
	if (!wanted) {
		if (g_freeCamFlying || g_freeCamDrawOpen || g_freeCam.ready || g_freeCamHaveAim
			|| g_freeCamViewHooked || g_freeCamVmHooked) {
			FreeCamEndSession();
			FreeCamUnhookView();
			FreeCamUnhookVm();
		}
		g_freeCamPaused = false;
		g_freeCamState = FreeCamState::Off;
		return;
	}
	const bool inScene = FreeCamSceneReady();
	const bool shouldPause = g_menuVisible || EngGameUiVisible() || !inScene;
	if (g_freeCamPaused != shouldPause) {
		g_freeCamPaused = shouldPause;
		if (shouldPause) FreeCamHaltMotion();
	}
	// Flight must not survive disconnect / loading / map-enter. Leaving it armed
	// rewrites the next session's CViewSetup with the previous map's free-cam pose.
	if (!inScene && (g_freeCamFlying || g_freeCamDrawOpen || g_freeCam.ready || g_freeCamHaveAim))
		FreeCamEndSession();
	if (g_freeCamState == FreeCamState::Unsupported || g_freeCamState == FreeCamState::Conflict) return;
	if (!inScene) {
		if (g_freeCamViewHooked) g_freeCamState = FreeCamState::Idle;
		else if (!g_freeCamViewRejected) g_freeCamState = FreeCamState::Waiting;
		return;
	}
	const DWORD now = GetTickCount();
	if ((!g_freeCamViewHooked || (g_optFreeCamHideVm && !g_freeCamVmHooked))
		&& (!g_freeCamTryAt || now - g_freeCamTryAt >= 1000u) && g_freeCamTries < 60) {
		g_freeCamTryAt = now;
		++g_freeCamTries;
		if (!g_tpsAimResolved && !g_tpsAimRejected) TpsAimResolve();
		if (g_tpsAimRejected) {
			g_freeCamState = FreeCamState::Unsupported;
			return;
		}
		if (g_tpsAimResolved) {
			if (!g_freeCamViewHooked && !g_freeCamViewRejected) FreeCamResolveView();
			if (g_optFreeCamHideVm && !g_freeCamVmHooked && !g_freeCamVmRejected) FreeCamResolveVm();
		}
	}
	if (g_freeCamViewHooked && g_freeCamViewSlot && *g_freeCamViewSlot != (void*)&Hooked_FreeCamOverrideView) {
		g_freeCamViewHooked = false;
		g_freeCamViewRejected = true;
		FreeCamSetFlying(false);
		g_freeCamState = FreeCamState::Conflict;
		return;
	}
	if (!g_freeCamFlying) {
		FreeCamSetDrawLocal(false);
		if (g_freeCamViewHooked) g_freeCamState = FreeCamState::Idle;
		else if (!g_freeCamViewRejected) g_freeCamState = FreeCamState::Waiting;
	} else if (g_freeCamPaused) {
		FreeCamSetDrawLocal(true);
		g_freeCamState = FreeCamState::Paused;
	} else {
		FreeCamSetDrawLocal(true);
		g_freeCamState = FreeCamState::Flying;
	}
}
void SkCmd_FreeCam(int* cmd) {
	const char* arg = CmdArg(cmd, 1);
	const int argc = CmdArgC(cmd);
	if (argc > 2 || (argc > 1 && arg[0] && strcmp(arg, "0") && strcmp(arg, "1")
		&& _stricmp(arg, "toggle") && _stricmp(arg, "status"))) {
		ConEcho("[Skeeto] skeeto_freecam [0|1|toggle|status] — bind toggles flight");
		return;
	}
	if (argc <= 1 || !_stricmp(arg, "toggle")) {
		if (!g_optFreeCam) g_optFreeCam = true;
		FreeCamToggleFlying();
		RequestDeferredSettingsSave(GetTickCount() + 400u);
		MenuMarkDirty();
	} else if (!strcmp(arg, "0") || !strcmp(arg, "1")) {
		g_optFreeCam = arg[0] == '1';
		if (!g_optFreeCam) FreeCamSetFlying(false);
		RequestDeferredSettingsSave(GetTickCount() + 400u);
		MenuMarkDirty();
	}
	char line[224];
	snprintf(line, sizeof(line),
		"[Skeeto FreeCam] enabled=%d flying=%d state=%d speed=%d hide_vm=%d draw_local=%d view=%d vm=%d",
		g_optFreeCam ? 1 : 0, g_freeCamFlying ? 1 : 0, (int)g_freeCamState,
		skeeto_freecam::ClampSpeed(g_freeCamSpeed), g_optFreeCamHideVm ? 1 : 0,
		g_freeCamDrawOpen ? 1 : 0, g_freeCamViewHooked ? 1 : 0, g_freeCamVmHooked ? 1 : 0);
	ConEcho(line);
}

static void FreeCamFpbSettingsSave(FILE* f) {
	if (!f) return;
	skeeto_fpb::Normalize(g_fpb);
	fprintf(f, "client_freecam=%d\n", g_optFreeCam ? 1 : 0);
	fprintf(f, "client_freecam_hide_vm=%d\n", g_optFreeCamHideVm ? 1 : 0);
	fprintf(f, "client_freecam_speed=%d\n", skeeto_freecam::ClampSpeed(g_freeCamSpeed));
	fprintf(f, "script_fpb=%d\n", g_fpb.enabled ? 1 : 0);
	fprintf(f, "script_fpb_hide_head=%d\n", g_fpb.hideHead ? 1 : 0);
	fprintf(f, "script_fpb_hide_arms=%d\n", g_fpb.hideArms ? 1 : 0);
	fprintf(f, "script_fpb_tp_compat=%d\n", g_fpb.thirdPersonCompat ? 1 : 0);
	fprintf(f, "script_fpb_hide_ladder=%d\n", g_fpb.hideOnLadder ? 1 : 0);
	fprintf(f, "script_fpb_dynamic=%d\n", g_fpb.dynamicAnchor ? 1 : 0);
	fprintf(f, "script_fpb_follow_yaw=%d\n", g_fpb.followCameraYaw ? 1 : 0);
	fprintf(f, "script_fpb_forward=%.3f\n", g_fpb.forward);
	fprintf(f, "script_fpb_right=%.3f\n", g_fpb.right);
	fprintf(f, "script_fpb_up=%.3f\n", g_fpb.up);
	fprintf(f, "script_fpb_step=%.3f\n", g_fpb.step);
	fprintf(f, "script_fpb_eye_fallback=%.3f\n", g_fpb.fallbackEyeHeight);
	fprintf(f, "script_fpb_yaw_trim=%.3f\n", g_fpb.yawTrim);
}

static void FreeCamFpbSettingsLoad(const char* key, const char* value) {
	if (!key || !value) return;
	int v = 0;
	float fv = 0.f;
	if (!_stricmp(key, "client_freecam") && sscanf(value, "%d", &v) == 1) {
		g_optFreeCam = v != 0;
		return;
	}
	if (!_stricmp(key, "client_freecam_hide_vm") && sscanf(value, "%d", &v) == 1) {
		g_optFreeCamHideVm = v != 0;
		return;
	}
	if (!_stricmp(key, "client_freecam_speed") && sscanf(value, "%d", &v) == 1) {
		g_freeCamSpeed = skeeto_freecam::ClampSpeed(v);
		return;
	}
	if (!_stricmp(key, "script_fpb") && sscanf(value, "%d", &v) == 1) { g_fpb.enabled = v != 0; return; }
	if (!_stricmp(key, "script_fpb_hide_head") && sscanf(value, "%d", &v) == 1) { g_fpb.hideHead = v != 0; return; }
	if (!_stricmp(key, "script_fpb_hide_arms") && sscanf(value, "%d", &v) == 1) { g_fpb.hideArms = v != 0; return; }
	if (!_stricmp(key, "script_fpb_tp_compat") && sscanf(value, "%d", &v) == 1) { g_fpb.thirdPersonCompat = v != 0; return; }
	if (!_stricmp(key, "script_fpb_hide_ladder") && sscanf(value, "%d", &v) == 1) { g_fpb.hideOnLadder = v != 0; return; }
	if (!_stricmp(key, "script_fpb_dynamic") && sscanf(value, "%d", &v) == 1) { g_fpb.dynamicAnchor = v != 0; return; }
	if (!_stricmp(key, "script_fpb_follow_yaw") && sscanf(value, "%d", &v) == 1) { g_fpb.followCameraYaw = v != 0; return; }
	if (!_stricmp(key, "script_fpb_forward") && sscanf(value, "%f", &fv) == 1) { g_fpb.forward = skeeto_fpb::ClampAxis(fv); return; }
	if (!_stricmp(key, "script_fpb_right") && sscanf(value, "%f", &fv) == 1) { g_fpb.right = skeeto_fpb::ClampAxis(fv); return; }
	if (!_stricmp(key, "script_fpb_up") && sscanf(value, "%f", &fv) == 1) { g_fpb.up = skeeto_fpb::ClampAxis(fv); return; }
	if (!_stricmp(key, "script_fpb_step") && sscanf(value, "%f", &fv) == 1) {
		g_fpb.step = fv;
		skeeto_fpb::Normalize(g_fpb);
		return;
	}
	if (!_stricmp(key, "script_fpb_eye_fallback") && sscanf(value, "%f", &fv) == 1) {
		g_fpb.fallbackEyeHeight = fv;
		skeeto_fpb::Normalize(g_fpb);
		return;
	}
	if (!_stricmp(key, "script_fpb_yaw_trim") && sscanf(value, "%f", &fv) == 1) {
		g_fpb.yawTrim = fv;
		skeeto_fpb::Normalize(g_fpb);
		return;
	}
}

void FreecamFpbSettingsResetDefaults() {
	g_fpb = {};
}

struct FreeCamFpbSettingsRegistrar {
	FreeCamFpbSettingsRegistrar() {
		SkeetoSettingsRegister({ "freecam_fpb", FreeCamFpbSettingsSave, FreeCamFpbSettingsLoad, &FreecamFpbSettingsResetDefaults });
	}
};
static FreeCamFpbSettingsRegistrar g_freeCamFpbSettingsRegistrar;
