#include "view/skeeto_viewmodel_runtime.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "menu/shell/skeeto_menu_pages.h"

#include "bus/skeeto_proxy_bridge.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"
#include "view/skeeto_skviewmodel.h"
#include "shared/skeeto_ui_text.h"
#include "view/skeeto_viewmodel_io.h"
#include "settings/skeeto_viewmodel_settings.h"
#include "view/skeeto_tps_aim_externs.h"

#include <Windows.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <intrin.h>

extern int g_offViewModel;
extern int g_offModelScale;
extern std::atomic<int> g_dbgLocalEnt;
extern void* g_engine;

static bool g_vmMirrorActive = false, g_vmMirrorFailed = false, g_vmMirrorConflict = false;
static uint32_t g_vmMirrorChanges = 0, g_vmMirrorRestores = 0, g_vmMirrorBuilds = 0, g_vmMirrorMatrices = 0;
static std::atomic<int> g_vmMirrorCommand{-1}; // Published by console; consumed on Paint.
// Field write first; sticky bone fallback if prediction/network rewrites m_flModelScale.
static bool g_vmScaleUseBones = false, g_vmScaleRewriteLogged = false;
static float g_vmScaleLastWrite[2] = {1.f, 1.f};
static uint32_t g_vmScaleFieldWrites = 0, g_vmScaleRewrites = 0, g_vmScaleBoneBuilds = 0;
static skviewmodel::Store g_vmStore{};
static bool g_vmIoBusy = false, g_vmReady = false, g_vmWritable = true;
static bool g_vmDirty = false, g_vmSaveFailed = false;
static DWORD g_vmSaveAt = 0;
static int g_vmEditSlot = 0;
static UiId g_vmStatus = UiId::VmStatusInitial;
static ViewModelBinding g_vmBindings[2]{};
static void* g_vmLocal = nullptr;
using ViewModelCalcFn = void(__thiscall*)(void*, void*, const skviewmodel::Vec&, const skviewmodel::Vec&);
using ViewModelSetFn = void(__thiscall*)(void*, const skviewmodel::Vec&);
static ViewModelCalcFn g_vmOriginal = nullptr;
static ViewModelSetFn g_vmSetOrigin = nullptr, g_vmSetAngles = nullptr;
static void** g_vmHookSlot = nullptr;
static bool g_vmHooked = false, g_vmHookFailed = false;
static uint32_t g_vmCalcCalls = 0, g_vmApplied = 0, g_vmBindingChanges = 0;
static uint32_t g_vmSaveRequests = 0, g_vmLoadRequests = 0;
void ViewModelRequestSave() {
    if (!g_vmReady || !g_vmWritable || g_vmIoBusy || !g_vmDirty) return;
    g_vmDirty = false; g_vmSaveFailed = false; g_vmIoBusy = true;
    g_vmStatus = UiId::VmStatusSaving;
    ++g_vmSaveRequests;
    ViewModelIoQueueSave(g_vmStore);
}


static constexpr ViewModelMenuItem kViewModelMenuItems[] = {
    {UiId::ViewModelEnabled, L"持枪视角调整", ViewModelMenuAction::Enabled},
    {UiId::ViewModelMirror, L"全局镜像反转", ViewModelMenuAction::Mirror},
    {UiId::ViewModelMirrorModel, L"当前模型镜像反转", ViewModelMenuAction::MirrorModel},
    {UiId::ViewModelPosX, L"左右位置 X", ViewModelMenuAction::PosX},
    {UiId::ViewModelPosY, L"前后位置 Y", ViewModelMenuAction::PosY},
    {UiId::ViewModelPosZ, L"上下位置 Z", ViewModelMenuAction::PosZ},
    {UiId::ViewModelPitch, L"上下俯仰 Pitch", ViewModelMenuAction::Pitch},
    {UiId::ViewModelYaw, L"左右偏转 Yaw", ViewModelMenuAction::Yaw},
    {UiId::ViewModelRoll, L"侧向倾斜 Roll", ViewModelMenuAction::Roll},
    {UiId::ViewModelMoveStep, L"移动步长", ViewModelMenuAction::MoveStep},
    {UiId::ViewModelAngleStep, L"旋转步长", ViewModelMenuAction::AngleStep},
    {UiId::ViewModelPivotX, L"旋转原点左右 X", ViewModelMenuAction::PivotX},
    {UiId::ViewModelPivotY, L"旋转原点前后 Y", ViewModelMenuAction::PivotY},
    {UiId::ViewModelPivotZ, L"旋转原点上下 Z", ViewModelMenuAction::PivotZ},
    {UiId::ViewModelScale, L"模型缩放", ViewModelMenuAction::Scale},
    {UiId::ViewModelSlot, L"编辑模型", ViewModelMenuAction::Slot},
    {UiId::ViewModelResetPosition, L"归零当前位置", ViewModelMenuAction::ResetPosition},
    {UiId::ViewModelResetRotation, L"归零当前旋转", ViewModelMenuAction::ResetRotation},
    {UiId::ViewModelResetAll, L"归零当前模型全部调整", ViewModelMenuAction::ResetAll},
    {UiId::ViewModelReload, L"重新读取已保存配置", ViewModelMenuAction::Reload},
};
static constexpr int kViewModelMenuPageCount = (sizeof(kViewModelMenuItems) / sizeof(kViewModelMenuItems[0]) + 8) / 9;
static_assert(sizeof(kViewModelMenuItems) / sizeof(kViewModelMenuItems[0]) == 20, "viewmodel menu must keep full pages before the final action");
const ViewModelMenuItem* ViewModelMenuItemAt(int sub, int digit) {
    if (sub < 0 || sub >= kViewModelMenuPageCount || digit < 1 || digit > 9) return nullptr;
    const int index = sub * 9 + digit - 1;
    return index < int(sizeof(kViewModelMenuItems) / sizeof(kViewModelMenuItems[0])) ? &kViewModelMenuItems[index] : nullptr;
}

static ViewModelMenuAction g_vmSelected = ViewModelMenuAction::PosX;
static ViewModelMenuAction ViewModelMenuPageSelection(int sub) {
    for (int digit = 1; digit <= 9; ++digit) {
        const auto* item = ViewModelMenuItemAt(sub, digit);
        if (!item) break;
        const auto action = item->action;
        if ((action >= ViewModelMenuAction::PosX && action <= ViewModelMenuAction::Roll)
            || (action >= ViewModelMenuAction::PivotX && action <= ViewModelMenuAction::Scale))
            return action;
    }
    const auto* first = ViewModelMenuItemAt(sub, 1);
    return first ? first->action : ViewModelMenuAction::PosX;
}
const skviewmodel::Pose* ViewModelMenuPose() {
    const auto& b = g_vmBindings[g_vmEditSlot];
    if (!g_vmReady || !b.model[0]) return nullptr;
    static const skviewmodel::Pose zero{};
    return b.profile < 0 ? &zero : &g_vmStore.records[b.profile].pose;
}
const wchar_t* ViewModelMenuModelName() {
    const auto& b = g_vmBindings[g_vmEditSlot];
    return b.label[0] ? b.label : UiText(UiId::VmNoModel, L"进入游戏并拿起需要调整的武器或物品。");
}
const wchar_t* ViewModelStatusText() {
    if ((g_viewModelSettings.mirrorEnabled || g_viewModelSettings.mirrorPerModel) && g_vmMirrorFailed) return UiText(UiId::ViewModelMirrorError, L"镜像接口不匹配，已停止镜像。位置与角度调整仍可使用。");
    if (g_vmMirrorConflict) return UiText(UiId::ViewModelMirrorConflict, L"逐模型镜像状态不一致，且共用或无法确认武器脚本句柄；为保持剔除与骨骼方向一致，已暂停这对模型的镜像。");
    if (g_viewModelSettings.enabled && g_vmHookFailed)
        return UiText(UiId::VmStatusHookError, L"当前游戏接口不匹配，调整未启用。");
    switch (g_vmStatus) {
    case UiId::VmStatusInitial: return UiText(UiId::VmStatusInitial, L"打开菜单或启用功能时读取模型配置。");
    case UiId::VmStatusLoading: return UiText(UiId::VmStatusLoading, L"正在读取模型配置...");
    case UiId::VmStatusReady: return UiText(UiId::VmStatusReady, L"按模型自动保存；与 L4N 的位置调整叠加。");
    case UiId::VmStatusSaving: return UiText(UiId::VmStatusSaving, L"正在保存模型配置...");
    case UiId::VmStatusSaved: return UiText(UiId::VmStatusSaved, L"模型配置已保存。");
    case UiId::VmStatusEdited: return UiText(UiId::VmStatusEdited, L"已调整，稍后自动保存。");
    case UiId::VmStatusLoadError: return UiText(UiId::VmStatusLoadError, L"配置读取失败，保留原文件。修正后在最后一页重新读取。");
    case UiId::VmStatusSaveError: return UiText(UiId::VmStatusSaveError, L"自动保存失败，原文件保留。排除占用后再次调整重试。");
    case UiId::VmStatusHookError: return UiText(UiId::VmStatusHookError, L"当前游戏接口不匹配，调整未启用。");
    case UiId::VmStatusCapacity: return UiText(UiId::VmStatusCapacity, L"已达到 256 个模型配置上限。");
    case UiId::VmStatusBusy: return UiText(UiId::VmStatusBusy, L"正在自动保存当前调整，请稍后重新读取。");
    default: return L"";
    }
}
skviewmodel::Pose* ViewModelEditablePose() {
    auto& b = g_vmBindings[g_vmEditSlot];
    if (!g_vmReady || !b.model[0]) return nullptr;
    if (b.profile < 0) {
        b.profile = g_vmStore.Ensure(b.model, b.checksum);
        if (b.profile < 0) { g_vmStatus = UiId::VmStatusCapacity; return nullptr; }
        for (auto& other : g_vmBindings)
            if (other.checksum == b.checksum && skviewmodel::SameProfileModel(other.model, b.model)) other.profile = b.profile;
    }
    return &g_vmStore.records[b.profile].pose;
}
static float* ViewModelAxis(skviewmodel::Pose* pose, ViewModelMenuAction action) {
    switch (action) {
    case ViewModelMenuAction::PosX: return &pose->position.x;
    case ViewModelMenuAction::PosY: return &pose->position.y;
    case ViewModelMenuAction::PosZ: return &pose->position.z;
    case ViewModelMenuAction::Pitch: return &pose->rotation.x;
    case ViewModelMenuAction::Yaw: return &pose->rotation.y;
    case ViewModelMenuAction::Roll: return &pose->rotation.z;
    case ViewModelMenuAction::PivotX: return &pose->pivot.x;
    case ViewModelMenuAction::PivotY: return &pose->pivot.y;
    case ViewModelMenuAction::PivotZ: return &pose->pivot.z;
    default: return nullptr;
    }
}
static void ViewModelEdited(skviewmodel::Pose& pose) {
    pose.Rebuild();
    if (!g_vmDirty || g_vmSaveFailed) g_vmSaveAt = GetTickCount() + 750u;
    g_vmDirty = true; g_vmSaveFailed = false;
    g_vmStatus = g_vmWritable ? UiId::VmStatusEdited : UiId::VmStatusLoadError;
    MenuMarkDirty();
}
static void ViewModelStepsChanged() {
    RequestDeferredSettingsSave(GetTickCount() + 400u); MenuMarkDirty();
}
bool ViewModelGlobalMirrorActive() {
    return !g_viewModelSettings.mirrorPerModel && g_viewModelSettings.mirrorEnabled;
}
void ViewModelMirrorSetGlobal(int command) {
    const bool wasGlobalOn = ViewModelGlobalMirrorActive();
    g_viewModelSettings.mirrorPerModel = false;
    g_viewModelSettings.mirrorEnabled = command == 2 ? !wasGlobalOn : command != 0;
    if (g_viewModelSettings.mirrorEnabled) g_viewModelSettings.enabled = true;
    ViewModelStepsChanged();
}
void ViewModelMenuAdjust(int direction) {
    const bool fine = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
    if (g_vmSelected == ViewModelMenuAction::MoveStep || g_vmSelected == ViewModelMenuAction::AngleStep) {
        const bool angle = g_vmSelected == ViewModelMenuAction::AngleStep;
        g_viewModelSettings.AdjustStep(angle, direction, fine);
        ViewModelStepsChanged(); return;
    }
    auto* pose = ViewModelEditablePose(); if (!pose) return;
    if (g_vmSelected == ViewModelMenuAction::Scale) {
        const float unit = .05f;
        const float step = fine ? unit * .1f : unit;
        pose->scale = skviewmodel::ClampScale(pose->scale + direction * step);
        ViewModelEdited(*pose); return;
    }
    float* value = ViewModelAxis(pose, g_vmSelected); if (!value) return;
    const bool angle = g_vmSelected >= ViewModelMenuAction::Pitch && g_vmSelected <= ViewModelMenuAction::Roll;
    const float step = (angle ? g_viewModelSettings.angleStep : g_viewModelSettings.moveStep) * (fine ? .1f : 1.f);
    const float limit = angle ? 180.f : 100.f;
    *value = std::fmax(-limit, std::fmin(limit, *value + direction * step));
    ViewModelEdited(*pose);
}
void ViewModelMenuKey(int digit) {
    if (digit == 0) { ViewModelRequestSave(); g_menuPage = 0; g_menuSub = 0; return; }
    const auto* item = ViewModelMenuItemAt(g_menuSub, digit); if (!item) return;
    switch (item->action) {
    case ViewModelMenuAction::Enabled:
        g_viewModelSettings.enabled = !g_viewModelSettings.enabled; ViewModelStepsChanged(); break;
    case ViewModelMenuAction::Mirror:
        ViewModelMirrorSetGlobal(2); break;
    case ViewModelMenuAction::MirrorModel: {
        auto* pose = ViewModelEditablePose(); if (!pose) break;
        pose->mirror = !pose->mirror;
        g_viewModelSettings.mirrorPerModel = true;
        if (pose->mirror) g_viewModelSettings.enabled = true;
        ViewModelEdited(*pose); ViewModelStepsChanged(); break;
    }
    case ViewModelMenuAction::Slot:
        g_vmEditSlot ^= 1; break;
    case ViewModelMenuAction::MoveStep: case ViewModelMenuAction::AngleStep: {
        if (g_vmSelected == item->action) {
            g_viewModelSettings.CycleStep(item->action == ViewModelMenuAction::AngleStep);
            ViewModelStepsChanged();
        }
        g_vmSelected = item->action; break;
    }
    case ViewModelMenuAction::ResetPosition: case ViewModelMenuAction::ResetRotation: case ViewModelMenuAction::ResetAll: {
        auto* pose = ViewModelEditablePose(); if (!pose) break;
        if (item->action == ViewModelMenuAction::ResetPosition) pose->position = {};
        else if (item->action == ViewModelMenuAction::ResetRotation) pose->rotation = {};
        else { *pose = {}; pose->scale = 1.f; }
        ViewModelEdited(*pose); break;
    }
    case ViewModelMenuAction::Reload:
        if (g_vmIoBusy || (g_vmDirty && g_vmWritable)) { g_vmStatus = UiId::VmStatusBusy; break; }
        g_vmDirty = false; g_vmReady = false; break;
    default: g_vmSelected = item->action; break;
    }
    MenuMarkDirty(); EngClientCmd("play buttons/button14");
}
// Held edits use time, not a wait loop tied to FPS. At most one adjustment per
// Paint, 12.5 repeats/s; leaving this page or releasing keys clears the repeat.
void ViewModelHeldEditPump() {
    static int previous = 0; static DWORD at = 0;
    if (g_menuPage != kMenuPageViewModel) { previous = 0; return; }
    const bool minus = (GetAsyncKeyState(VK_OEM_MINUS) & 0x8000) || (GetAsyncKeyState(VK_SUBTRACT) & 0x8000);
    const bool plus = (GetAsyncKeyState(VK_OEM_PLUS) & 0x8000) || (GetAsyncKeyState(VK_ADD) & 0x8000);
    const int direction = int(plus) - int(minus); const DWORD now = GetTickCount();
    if (direction && (direction != previous || now - at >= 80u)) {
        ViewModelMenuAdjust(direction); at = now;
    }
    previous = direction;
}

// Retail client.dll x86 SHA256:
// c0a8e1e88f7312db11bcfd4b0ec574d224a34b2d9a615d6088b28335eeb4af1f
// RTTI C_TerrorViewModel table 105c1054,
// CalcViewModelView slot 222 -> 10288f40, thiscall + three arguments, ret 12.
// Native setters 10042c00/10042ce0 preserve invalidation (origin a0, angles c4).
// REA ev_bdafc141, ev_2c1fbec0, ev_fa2c35da. Call upstream first, including
// L4N's inline hooks; the additive transform never writes L4N cvars/files.
static void __fastcall Hooked_ViewModelCalc(void* self, void*, void* player,
    const skviewmodel::Vec& eyeOrigin, const skviewmodel::Vec& eyeAngles) {
    g_vmOriginal(self, player, eyeOrigin, eyeAngles);
    if (GetCurrentThreadId() != g_paintTid) return;
    ++g_vmCalcCalls;
    if (!g_run.load(std::memory_order_relaxed) || !SkeetoFeaturesOn()
        || player != g_vmLocal || g_vmHookFailed) return;
    const bool profileOn = g_viewModelSettings.enabled && g_vmReady;
    if (!profileOn) return;
    const ViewModelBinding* binding = nullptr;
    for (const auto& b : g_vmBindings) if (b.entity == self) { binding = &b; break; }
    if (!binding) return;
    const skviewmodel::Pose* profilePose = nullptr;
    if (profileOn && binding->profile >= 0 && g_vmStore.records[binding->profile].pose.active)
        profilePose = &g_vmStore.records[binding->profile].pose;
    if (!profilePose) return;
    // A weapon/model can change between Paint and Calc. Never apply the old
    // model's profile during that frame; binding is refreshed on next Paint.
    short modelIndex = 0; void* header = nullptr; void* rawHeader = nullptr;
    if (!EntRead(self, g_offModelIndex, &modelIndex) || modelIndex != binding->modelIndex
        || !EntRead(self, 0x934, &header) || header != binding->header
        || !EntRead(header, 0, &rawHeader) || rawHeader != binding->rawHeader) return;
    skviewmodel::Vec origin{}, angles{}, finalOrigin{}, finalAngles{};
    if (!EntReadBlock(self, 0xa0, &origin, sizeof(origin))
        || !EntReadBlock(self, 0xc4, &angles, sizeof(angles))) return;
    finalOrigin = origin; finalAngles = angles;
    bool rotated = false;
    skviewmodel::Apply(*profilePose, eyeAngles, origin, angles, &finalOrigin, &finalAngles);
    rotated = profilePose->rotated;
    g_vmSetOrigin(self, finalOrigin);
    if (rotated) g_vmSetAngles(self, finalAngles);
    ++g_vmApplied;
}
static bool ViewModelInstall(void* entity) {
    void** table = nullptr; void* col = nullptr; void* type = nullptr; char name[48]{};
    if (!EntRead(entity, 0, &table) || !skmem::Copy(&col, table - 1, sizeof(col))
        || !EntRead(col, 12, &type) || !skmem::CopyCStr(name, sizeof(name), (char*)type + 8)
        || std::strcmp(name, ".?AVC_TerrorViewModel@@")) return false;
    void** slot = table + 222;
    void* upstream = nullptr;
    if (!skmem::Copy(&upstream, slot, sizeof(upstream)) || !IsExec(upstream)) return false;
    if (!g_vmSetOrigin) {
        uintptr_t origin[2]{}, angles[2]{};
        if (CountPat("client.dll", "55 8B EC 56 57 8B 7D 08 F3 0F 10 07 8B F1 0F 2E 86 A0 00 00 00", origin, 2) != 1
            || CountPat("client.dll", "55 8B EC 56 57 8B 7D 08 F3 0F 10 07 8B F1 0F 2E 86 C4 00 00 00", angles, 2) != 1) return false;
        g_vmSetOrigin = (ViewModelSetFn)origin[0]; g_vmSetAngles = (ViewModelSetFn)angles[0];
    }
    HMODULE pinned = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_PIN,
        (LPCSTR)&Hooked_ViewModelCalc, &pinned)) return false;
    // One shared class slot, not a copied per-entity vtable. Retain the upstream
    // address across disabled periods so a later third-party chain is respected.
    g_vmOriginal = (ViewModelCalcFn)upstream;
    if (!VtProtectWrite(slot, (void*)&Hooked_ViewModelCalc, nullptr)) return false;
    g_vmHookSlot = slot; g_vmHooked = true; return true;
}
static void ViewModelRemove() {
    if (!g_vmHooked || g_vmHookFailed) return;
    void* current = nullptr;
    if (!skmem::Copy(&current, g_vmHookSlot, sizeof(current))) {
        g_vmHookFailed = true; return;
    }
    if (current == (void*)&Hooked_ViewModelCalc
        && !VtProtectWrite(g_vmHookSlot, (void*)g_vmOriginal, nullptr)) {
        g_vmHookFailed = true; return;
    }
    // Keep an unknown replacement untouched and never reinsert into that chain.
    if (current != (void*)&Hooked_ViewModelCalc) g_vmHookFailed = true;
    g_vmHooked = false;
}
static void ViewModelBind(int slot, void* entity) {
    auto& b = g_vmBindings[slot];
    short modelIndex = 0; void* header = nullptr; void* rawHeader = nullptr;
    if (!entity || !EntRead(entity, g_offModelIndex, &modelIndex)
        || !EntRead(entity, 0x934, &header) || !header || modelIndex <= 0
        || !EntRead(header, 0, &rawHeader) || !rawHeader) {
        b = {}; b.profile = -1; return;
    }
    if (b.model[0] && b.entity == entity && b.modelIndex == modelIndex && b.header == header && b.rawHeader == rawHeader) return;
    ++g_vmBindingChanges;
    b = {}; b.entity = entity; b.header = header; b.rawHeader = rawHeader; b.modelIndex = modelIndex; b.profile = -1;
    struct HeaderId {uint32_t id,version,checksum;} id{};
    if (!EntReadBlock(rawHeader, 0, &id, sizeof(id))
        || id.id != 0x54534449u) return;
    // IVModelInfoClient004, GetModel(1)/GetModelName(3). Cache once, queried
    // only on model change; model path is copied completely, never truncated.
    using GetModelFn = const void*(__thiscall*)(void*, int);
    using GetNameFn = const char*(__thiscall*)(void*, const void*);
    static void* info = nullptr; static GetModelFn getModel = nullptr; static GetNameFn getName = nullptr;
    if (!info) {
        info = GetIface("engine.dll", "VModelInfoClient004");
        if (!info) return;
        getModel = (GetModelFn)VGet(info, 1); getName = (GetNameFn)VGet(info, 3);
        if (!IsExec((void*)getModel) || !IsExec((void*)getName)) { info = nullptr; return; }
    }
    const void* model = getModel(info, modelIndex);
    char path[261]{};
    if (!model || !skmem::CopyCStr(path, sizeof(path), getName(info, model))
        || !skviewmodel::NormalizeModel(path, b.model)) return;
    b.checksum = id.checksum;
    MultiByteToWideChar(CP_UTF8, 0, b.model, -1, b.label, _countof(b.label));
    b.profile = g_vmStore.Find(b.model, b.checksum);
}
// Retail client.dll x86 c0a8e1e88f7312db11bcfd4b0ec574d224a34b2d9a615d6088b28335eeb4af1f:
// GetFileWeaponInfoFromHandle 101db9c0 (__cdecl, uint16 handle), weapon +9da.
// BuiltRightHanded +859 is read by BOTH native bone reflection (1006ade0)
// and face culling (1006ad90). Native root reflection alone proved incomplete
// in runtime: root/camera det=-1, weapon/arms det=+1. Build all bones in their
// original handedness, then reflect the completed matrices, leaving native culling.
// Paint/game thread after original rendering, fixed two owners, no worker API.
using ViewModelInfoFn = void*(__cdecl*)(int);
static ViewModelInfoFn g_vmMirrorInfo = nullptr;
static void* g_vmMirrorDefaultInfo = nullptr;
struct ViewModelMirrorOwner {
    uint16_t handle; void* info; uint8_t original;
};
static ViewModelMirrorOwner g_vmMirrorOwners[2]{};
static bool ViewModelMirrorSlotEnabled(int slot) {
    if (!g_viewModelSettings.mirrorPerModel) return g_viewModelSettings.mirrorEnabled;
    if (!g_vmReady) return false;
    const int profile = g_vmBindings[slot].profile;
    return profile >= 0 && profile < g_vmStore.count && g_vmStore.records[profile].pose.mirror;
}
static float ViewModelDesiredScale(int slot, bool wanted) {
    if (!wanted || !g_vmReady) return 1.f;
    const int profile = g_vmBindings[slot].profile;
    if (profile < 0 || profile >= g_vmStore.count) return 1.f;
    return skviewmodel::ClampScale(g_vmStore.records[profile].pose.scale);
}
static bool ViewModelSlotNeedsBoneScale(int slot, bool wanted) {
    // First-person drawing does not reliably honor m_flModelScale on viewmodels.
    // Visible scale always goes through Build bone matrices when the factor is not 1.
    return std::fabs(ViewModelDesiredScale(slot, wanted) - 1.f) > .0001f;
}
using ViewModelBuildFn = void(__thiscall*)(void*, void*, void*, void*, const float*, int, void*);
static ViewModelBuildFn g_vmMirrorBuildOriginal = nullptr;
static void** g_vmMirrorBuildSlot = nullptr;
static void** g_vmMirrorView = nullptr;
using ViewModelViewFn = const uint8_t*(__thiscall*)(void*, int);
static ViewModelViewFn g_vmMirrorGetView = nullptr;
// One camera plane per bone build; pure bounded arithmetic, no probes or allocation.
static void ViewModelMirrorBones(float (*bones)[3][4], const unsigned* flags, int count,
    int mask, skviewmodel::Vec origin, skviewmodel::Vec left) {
    const float n[3] = {left.x,left.y,left.z}, eye[3] = {origin.x,origin.y,origin.z};
    for (int bone = 0; bone < count; ++bone) {
        if (!(flags[bone] & mask)) continue;
        for (int col = 0; col < 4; ++col) {
            float dot = 0;
            for (int row = 0; row < 3; ++row)
                dot += n[row] * (bones[bone][row][col] - (col == 3 ? eye[row] : 0));
            for (int row = 0; row < 3; ++row) bones[bone][row][col] -= 2 * n[row] * dot;
        }
    }
}
// Uniform scale in the same space as the completed bone matrices. Caller supplies
// the bone-centroid pivot; entity/root alone sits beside the gun and slides it.
void ViewModelScaleBones(float (*bones)[3][4], const unsigned* flags, int count,
    int mask, skviewmodel::Vec origin, float scale) {
    const float ox = origin.x, oy = origin.y, oz = origin.z;
    for (int bone = 0; bone < count; ++bone) {
        if (!(flags[bone] & mask)) continue;
        for (int row = 0; row < 3; ++row)
            for (int col = 0; col < 3; ++col) bones[bone][row][col] *= scale;
        bones[bone][0][3] = ox + (bones[bone][0][3] - ox) * scale;
        bones[bone][1][3] = oy + (bones[bone][1][3] - oy) * scale;
        bones[bone][2][3] = oz + (bones[bone][2][3] - oz) * scale;
    }
}
static void ViewModelScaleFieldPump(bool wanted) {
    g_vmScaleUseBones = wanted
        && (ViewModelSlotNeedsBoneScale(0, true) || ViewModelSlotNeedsBoneScale(1, true));
    // Teardown/disable must not touch entity memory: Host_NewGame Free can
    // invalidate g_vmBindings[].entity before Paint clears them. Writing
    // m_flModelScale into that window is the 2.2.14 Family B UAF path.
    if (!wanted) {
        g_vmScaleLastWrite[0] = g_vmScaleLastWrite[1] = 1.f;
        return;
    }
    // Keep m_flModelScale at 1.0 so a sticky field value cannot fight or double bone scale.
    if (g_offModelScale < 0 || g_offModelScale > 0x2000) return;
    if (g_paintTid && GetCurrentThreadId() != g_paintTid) return;
    if (!g_engine || !EngConnected() || !EngInGame() || EngDrawingLoading()) return;
    for (int i = 0; i < 2; ++i) {
        void* entity = g_vmBindings[i].entity;
        if (!entity) { g_vmScaleLastWrite[i] = 1.f; continue; }
        float current = 0.f;
        if (!EntRead(entity, g_offModelScale, &current)) continue;
        if (std::fabs(current - 1.f) < .0001f) {
            g_vmScaleLastWrite[i] = 1.f;
            continue;
        }
        if (EntWrite(entity, g_offModelScale, 1.f)) {
            g_vmScaleLastWrite[i] = 1.f;
            ++g_vmScaleFieldWrites;
        }
    }
}
static void __fastcall Hooked_ViewModelBuild(void* self, void*, void* header,
    void* positions, void* rotations, const float* root, int mask, void* computed) {
    if (GetCurrentThreadId() != g_paintTid) {
        g_vmMirrorBuildOriginal(self,header,positions,rotations,root,mask,computed); return;
    }
    int localSlot = -1;
    for (int i = 0; i < 2; ++i) if (g_vmBindings[i].entity == self) { localSlot = i; break; }
    const bool featureOn = g_viewModelSettings.enabled && g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
    const bool mirrorModel = g_vmMirrorActive && localSlot >= 0 && ViewModelMirrorSlotEnabled(localSlot);
    const float scale = (localSlot >= 0 && ViewModelSlotNeedsBoneScale(localSlot, featureOn))
        ? ViewModelDesiredScale(localSlot, featureOn) : 1.f;
    const bool scaleModel = std::fabs(scale - 1.f) > .0001f;
    if (!mirrorModel && !scaleModel) {
        g_vmMirrorBuildOriginal(self,header,positions,rotations,root,mask,computed); return;
    }
    if (localSlot < 0) {
        g_vmMirrorBuildOriginal(self,header,positions,rotations,root,mask,computed); return;
    }
    ViewModelMirrorOwner* owner = nullptr;
    if (mirrorModel) {
        int weaponHandle = -1; uint16_t handle = 0xffff; void* weapon = nullptr;
        if (EntRead(self,0xbc0,&weaponHandle) && (weapon = EntFromHandle(weaponHandle))
            && EntRead(weapon,0x9da,&handle)) {
            for (auto& candidate : g_vmMirrorOwners)
                if (candidate.info && candidate.handle == handle
                    && g_vmMirrorInfo(handle) == candidate.info) { owner = &candidate; break; }
        }
        if (!owner && !scaleModel) {
            g_vmMirrorBuildOriginal(self,header,positions,rotations,root,mask,computed); return;
        }
    }
    if (owner) {
        uint8_t current = 0;
        if (!EntRead(owner->info,0x859,&current) || current != (owner->original ^ 1u)
            || !EntWrite(owner->info,0x859,owner->original)) {
            g_vmMirrorFailed = true;
            g_vmMirrorBuildOriginal(self,header,positions,rotations,root,mask,computed); return;
        }
        // Source may raise during the upstream chain; restore the culling byte without
        // swallowing that fault. The temporary write is confined to the game thread.
        __try { g_vmMirrorBuildOriginal(self,header,positions,rotations,root,mask,computed); }
        __finally { if (!EntWrite(owner->info,0x859,current)) g_vmMirrorFailed = true; }
    } else {
        g_vmMirrorBuildOriginal(self,header,positions,rotations,root,mask,computed);
    }
    void* raw = nullptr; float (*matrices)[3][4] = nullptr; unsigned* flags = nullptr;
    int count = 0;
    if (!EntRead(header,0,&raw) || !EntRead(raw,0x9c,&count) || count <= 0 || count > 128
        || !EntRead(header,0x2c,&flags) || !EntRead(self,0x6c0,&matrices)) {
        if (mirrorModel) g_vmMirrorFailed = true;
        return;
    }
    float bones[128][3][4]; unsigned boneFlags[128];
    if (!skmem::Copy(bones,matrices,count*sizeof(bones[0]))
        || !skmem::Copy(boneFlags,flags,count*sizeof(boneFlags[0]))) {
        if (mirrorModel) g_vmMirrorFailed = true;
        return;
    }
    if (scaleModel) {
        // Pivot = centroid of bones in this build. A single root/entity point sits
        // beside the gun in view space and turns scale into a diagonal slide that
        // only looks like size change (perspective). Centroid keeps the mass center
        // fixed so the factor is geometric scale, not "move closer/farther".
        skviewmodel::Vec pivot{};
        int pivotCount = 0;
        for (int bone = 0; bone < count; ++bone) {
            if (!(boneFlags[bone] & mask)) continue;
            pivot.x += bones[bone][0][3];
            pivot.y += bones[bone][1][3];
            pivot.z += bones[bone][2][3];
            ++pivotCount;
        }
        if (pivotCount > 0) {
            const float inv = 1.f / float(pivotCount);
            pivot.x *= inv; pivot.y *= inv; pivot.z *= inv;
            ViewModelScaleBones(bones, boneFlags, count, mask, pivot, scale);
            ++g_vmScaleBoneBuilds;
            if (!g_vmScaleRewriteLogged) {
                g_vmScaleRewriteLogged = true;
                Log("viewmodel: bone scale active factor=%.3f bones=%d builds=%u",
                    scale, pivotCount, g_vmScaleBoneBuilds);
            }
        }
    }
    if (mirrorModel) {
        void* renderer = nullptr;
        if (!g_vmMirrorGetView || !skmem::Copy(&renderer,g_vmMirrorView,sizeof(renderer)) || !renderer) {
            g_vmMirrorFailed = true;
        } else {
            const uint8_t* view = g_vmMirrorGetView(renderer,-1);
            struct Camera { skviewmodel::Vec origin,angles; } camera{};
            if (!skmem::Copy(&camera,view+0x3c,sizeof(camera))) g_vmMirrorFailed = true;
            else {
                ++g_vmMirrorBuilds;
                const auto basis = skviewmodel::AngleMatrix(camera.angles);
                ViewModelMirrorBones(bones,boneFlags,count,mask,camera.origin,
                    {basis.m[0][1],basis.m[1][1],basis.m[2][1]});
                for (int i = 0; i < count; ++i) if (boneFlags[i] & mask) ++g_vmMirrorMatrices;
            }
        }
    }
    if (!skmem::Copy(matrices,bones,count*sizeof(bones[0]))) {
        if (mirrorModel) g_vmMirrorFailed = true;
    }
}
static void ViewModelMirrorRemoveBuild() {
    if (!g_vmMirrorBuildSlot) return;
    void* current = nullptr;
    if (!skmem::Copy(&current,g_vmMirrorBuildSlot,sizeof(current))) g_vmMirrorFailed = true;
    else if (current == (void*)&Hooked_ViewModelBuild) {
        if (!VtProtectWrite(g_vmMirrorBuildSlot,(void*)g_vmMirrorBuildOriginal,nullptr)) g_vmMirrorFailed = true;
    } else g_vmMirrorFailed = true;
    g_vmMirrorBuildSlot = nullptr;
}
static bool ViewModelMirrorInstallBuild() {
    if (g_vmMirrorBuildSlot) return true;
    if (!g_vmHooked || !g_vmHookSlot) return false;
    void** slot = g_vmHookSlot - (222 - 175); void* upstream = nullptr;
    if (!skmem::Copy(&upstream,slot,sizeof(upstream)) || !IsExec(upstream)) return false;
    // Mirror needs GetView; scale-only only needs the Build slot. Resolve view lazily.
    if (g_vmMirrorView && !g_vmMirrorGetView) {
        void* renderer = nullptr; void** table = nullptr; void* getView = nullptr;
        if (skmem::Copy(&renderer,g_vmMirrorView,sizeof(renderer)) && renderer
            && EntRead(renderer,0,&table) && skmem::Copy(&getView,table+12,sizeof(getView))
            && IsExec(getView))
            g_vmMirrorGetView = (ViewModelViewFn)getView;
    }
    g_vmMirrorBuildOriginal = (ViewModelBuildFn)upstream;
    if (!VtProtectWrite(slot,(void*)&Hooked_ViewModelBuild,nullptr)) return false;
    g_vmMirrorBuildSlot = slot; return true;
}
static void ViewModelMirrorRestore(ViewModelMirrorOwner& owner) {
    if (!owner.info) return;
    // Script reloads may replace/free an info object. Resolve its handle again
    // before restoring and preserve an unexpected third-party field change.
    if (g_vmMirrorInfo(owner.handle) == owner.info) {
        uint8_t current = 0;
        if (!EntRead(owner.info, 0x859, &current)) g_vmMirrorFailed = true;
        else if (current == (owner.original ^ 1u)) {
            if (EntWrite(owner.info, 0x859, owner.original)) ++g_vmMirrorRestores;
            else g_vmMirrorFailed = true;
        }
    }
    owner = {};
}
static bool ViewModelMirrorResolve() {
    uintptr_t getter[2]{}, predicate[2]{}, viewRead[2]{};
    if (CountPat("client.dll", "55 8B EC 66 8B 45 08 66 3B 05 ? ? ? ? 72 07 B8 ? ? ? ? 5D C3 B9 FF FF 00 00 66 3B C1 74", getter, 2) != 1
        || CountPat("client.dll", "8B 81 C0 0B 00 00 83 F8 FF 74 37 8B 15 ? ? ? ? 8B C8 81 E1 FF 0F 00 00 03 C9 8D 4C CA 04", predicate, 2) != 1) return false;
    uint8_t fieldRead[7]{};
    static const uint8_t expected[] = {0x80,0xb8,0x59,0x08,0,0,0};
    if (!skmem::Copy(fieldRead, (void*)(predicate[0] + 0x36), sizeof(fieldRead))
        || std::memcmp(fieldRead, expected, sizeof(expected))) return false;
    uint32_t fallback = 0;
    if (!skmem::Copy(&fallback, (void*)(getter[0] + 0x11), sizeof(fallback))) return false;
    if (CountPat("client.dll", "8B 0D ? ? ? ? 8B 01 8B 50 30 6A FF FF D2 8D 4D 9C", viewRead, 2) != 1) return false;
    uint32_t view = 0;
    if (!skmem::Copy(&view,(void*)(viewRead[0]+2),sizeof(view))) return false;
    g_vmMirrorView = (void**)view;
    g_vmMirrorDefaultInfo = (void*)fallback; g_vmMirrorInfo = (ViewModelInfoFn)getter[0];
    return true;
}
static void ViewModelMirrorPump(bool wanted) {
    g_vmMirrorConflict = false;
    bool mirrorSlots[2] = {wanted && ViewModelMirrorSlotEnabled(0), wanted && ViewModelMirrorSlotEnabled(1)};
    const bool scaleBones = wanted && (ViewModelSlotNeedsBoneScale(0, true) || ViewModelSlotNeedsBoneScale(1, true));
    bool mirrorWanted = (mirrorSlots[0] || mirrorSlots[1]) && !g_vmMirrorFailed;
    if (!mirrorWanted && !scaleBones) {
        g_vmMirrorActive = false;
        ViewModelMirrorRemoveBuild();
        for (auto& owner : g_vmMirrorOwners) ViewModelMirrorRestore(owner);
        return;
    }
    if (!mirrorWanted) {
        // Scale-only: keep Build hooked; mirror resolve is optional here.
        for (auto& owner : g_vmMirrorOwners) ViewModelMirrorRestore(owner);
        g_vmMirrorActive = false;
        if (!g_vmMirrorInfo) ViewModelMirrorResolve();
        ViewModelMirrorInstallBuild();
        return;
    }
    const bool checkSharedConflict = g_viewModelSettings.mirrorPerModel && mirrorSlots[0] != mirrorSlots[1];
    // GamePump just resolved the local VM handles. Mutation requires the
    // serial-checked entity-list contract; its index-only read fallback is insufficient.
    if (g_handleLookupState != 1) {
        if (g_handleLookupState < 0) g_vmMirrorFailed = true;
        if (!checkSharedConflict) {
            // Mirror paused; scale-only build can still install.
            if (scaleBones) {
                if ((!g_vmMirrorInfo && !ViewModelMirrorResolve()) || !ViewModelMirrorInstallBuild()) return;
            }
            return;
        }
        // Without trustworthy handles, a mixed per-model state cannot prove
        // that the shared culling field is safe to change.
        g_vmMirrorConflict = true;
        g_vmMirrorActive = false;
        if (!scaleBones) ViewModelMirrorRemoveBuild();
        for (auto& owner : g_vmMirrorOwners) ViewModelMirrorRestore(owner);
        if (scaleBones) {
            if ((!g_vmMirrorInfo && !ViewModelMirrorResolve()) || !ViewModelMirrorInstallBuild()) return;
        }
        return;
    }
    uint16_t handles[2] = {0xffffu,0xffffu};
    bool sharedIdentityUnreadable = false;
    for (int i = 0; i < 2; ++i) {
        if (!mirrorSlots[i] && !checkSharedConflict) continue;
        const void* vm = g_vmBindings[i].entity; int weaponHandle = -1;
        if (!vm) continue;
        if (!EntRead(vm, 0xbc0, &weaponHandle)) { if (checkSharedConflict) sharedIdentityUnreadable = true; continue; }
        if (weaponHandle <= 0) continue;
        void* weapon = EntFromHandle(weaponHandle);
        if (!weapon) { if (checkSharedConflict) sharedIdentityUnreadable = true; continue; }
        if (!EntRead(weapon, 0x9da, &handles[i]) && checkSharedConflict) sharedIdentityUnreadable = true;
    }
    // BuiltRightHanded is one shared FileWeaponInfo field. It cannot describe
    // opposite culling states for two viewmodels using the same weapon handle.
    if (checkSharedConflict && (sharedIdentityUnreadable
        || (handles[0] != 0xffffu && handles[0] == handles[1]))) {
        g_vmMirrorConflict = true;
        mirrorSlots[0] = mirrorSlots[1] = false;
    }
    mirrorWanted = mirrorSlots[0] || mirrorSlots[1];
    if (!mirrorWanted) {
        g_vmMirrorActive = false;
        for (auto& owner : g_vmMirrorOwners) ViewModelMirrorRestore(owner);
        if (!scaleBones) {
            ViewModelMirrorRemoveBuild();
            return;
        }
        if ((!g_vmMirrorInfo && !ViewModelMirrorResolve()) || !ViewModelMirrorInstallBuild()) return;
        return;
    }
    if ((!g_vmMirrorInfo && !ViewModelMirrorResolve()) || !ViewModelMirrorInstallBuild()) { g_vmMirrorFailed = true; return; }
    for (int i = 0; i < 2; ++i) if (!mirrorSlots[i]) handles[i] = 0xffffu;
    if (handles[1] == handles[0]) handles[1] = 0xffffu;
    for (auto& owner : g_vmMirrorOwners)
        if (owner.info && owner.handle != handles[0] && owner.handle != handles[1]) ViewModelMirrorRestore(owner);
    for (uint16_t handle : handles) {
        if (handle == 0xffffu) continue;
        bool have = false;
        for (auto& owner : g_vmMirrorOwners) if (owner.info && owner.handle == handle) { have = true; break; }
        if (have) continue;
        void* info = g_vmMirrorInfo(handle);
        if (!info || info == g_vmMirrorDefaultInfo) continue;
        uint8_t original = 0;
        if (!EntRead(info, 0x859, &original) || original > 1) { g_vmMirrorFailed = true; break; }
        for (auto& owner : g_vmMirrorOwners) if (!owner.info) {
            if (!EntWrite(info, 0x859, uint8_t(original ^ 1u))) { g_vmMirrorFailed = true; break; }
            owner = {handle,info,original}; ++g_vmMirrorChanges; break;
        }
    }
    if (g_vmMirrorFailed) for (auto& owner : g_vmMirrorOwners) ViewModelMirrorRestore(owner);
    g_vmMirrorActive = !g_vmMirrorFailed && (g_vmMirrorOwners[0].info || g_vmMirrorOwners[1].info);
}

void ViewModelGamePump() {
    const int mirrorCommand = g_vmMirrorCommand.exchange(-1, std::memory_order_acquire);
    if (mirrorCommand >= 0) {
        ViewModelMirrorSetGlobal(mirrorCommand);
    }
    // Disabled + closed + no pending IO: one flag check, no module work.
    const bool menu = g_menuVisible && !g_menuParked && g_menuPage == kMenuPageViewModel;
    const bool pendingSave = g_vmDirty && g_vmWritable && !g_vmSaveFailed;
    if (!g_viewModelSettings.enabled && !menu && !g_vmIoBusy && !pendingSave && (!g_vmHooked || g_vmHookFailed) && !g_vmMirrorActive) return;
    const auto result = ViewModelIoTakeResult(g_vmStore);
    if (result != ViewModelIoResult::None) {
        g_vmIoBusy = false;
        if (result == ViewModelIoResult::Loaded || result == ViewModelIoResult::Missing
            || result == ViewModelIoResult::LoadFailed) {
            g_vmReady = true; g_vmWritable = result != ViewModelIoResult::LoadFailed;
            g_vmStatus = result == ViewModelIoResult::LoadFailed ? UiId::VmStatusLoadError : UiId::VmStatusReady;
            for (auto& b : g_vmBindings) b.entity = nullptr;
        } else {
            g_vmSaveFailed = result == ViewModelIoResult::SaveFailed;
            if (g_vmSaveFailed) g_vmDirty = true;
            g_vmStatus = result == ViewModelIoResult::SaveFailed ? UiId::VmStatusSaveError : g_vmDirty ? UiId::VmStatusEdited : UiId::VmStatusSaved;
        }
        MenuMarkDirty();
    }
    if (!g_vmReady && !g_vmIoBusy) {
        g_vmIoBusy = true; g_vmStatus = UiId::VmStatusLoading;
        ++g_vmLoadRequests;
        ViewModelIoQueueLoad();
    }
    if (g_vmDirty && !g_vmSaveFailed && (int32_t)(GetTickCount() - g_vmSaveAt) >= 0)
        ViewModelRequestSave();
    const bool wanted = g_viewModelSettings.enabled && g_run.load(std::memory_order_relaxed) && SkeetoFeaturesOn();
    if (!wanted) {
        // Drop entity pointers before any scale/mirror teardown work.
        g_vmLocal = nullptr; for (auto& b : g_vmBindings) { b = {}; b.profile = -1; }
        ViewModelScaleFieldPump(false);
        ViewModelMirrorPump(false);
        ViewModelRemove();
    }
    // Live engine edge: g_paintInGame can lag one Paint behind disconnect/Free.
    const bool worldLive = g_engine && EngConnected() && EngInGame() && !EngDrawingLoading();
    if ((!wanted && !menu) || !g_paintInGame.load(std::memory_order_relaxed) || !worldLive
        || g_offViewModel < 0 || g_offModelIndex < 0) {
        g_vmLocal = nullptr; for (auto& b : g_vmBindings) { b = {}; b.profile = -1; }
        ViewModelScaleFieldPump(false);
        ViewModelMirrorPump(false);
        // Feature may stay enabled across maps; still tear Calc/Build before Free.
        ViewModelRemove();
        return;
    }
    void* local = EntGet(g_dbgLocalEnt.load(std::memory_order_relaxed));
    int handles[2]{};
    if (!local || !EntReadBlock(local, g_offViewModel, handles, sizeof(handles))) {
        g_vmLocal = nullptr; for (auto& b : g_vmBindings) { b = {}; b.profile = -1; }
        ViewModelScaleFieldPump(false);
        ViewModelMirrorPump(false);
        ViewModelRemove();
        return;
    }
    g_vmLocal = local;
    for (int i = 0; i < 2; ++i) ViewModelBind(i, EntFromHandle(handles[i]));
    if (wanted && !g_vmHooked && !g_vmHookFailed && g_vmBindings[0].entity) {
        if (!ViewModelInstall(g_vmBindings[0].entity)) {
            g_vmHookFailed = true; g_vmStatus = UiId::VmStatusHookError; MenuMarkDirty();
        }
    }
    ViewModelScaleFieldPump(wanted);
    ViewModelMirrorPump(wanted);
}


void ViewModelPublishMirrorCommand(int action) {
    g_vmMirrorCommand.store(action, std::memory_order_release);
}

void ViewModelConsoleMirror(int* cmd) {
    const char* value = CmdArgC(cmd) >= 2 ? CmdArg(cmd, 1) : "toggle";
    int action = -1;
    if (!strcmp(value, "0")) action = 0;
    else if (!strcmp(value, "1")) action = 1;
    else if (!strcmp(value, "toggle")) action = 2;
    else { ConEcho("usage: skeeto_viewmodel_mirror 0|1|toggle"); return; }
    ViewModelPublishMirrorCommand(action);
}

ViewModelMenuAction ViewModelMenuSelected() { return g_vmSelected; }
void ViewModelMenuSetSelection(ViewModelMenuAction action) { g_vmSelected = action; }
void ViewModelMenuSyncSubPage(int sub) { g_vmSelected = ViewModelMenuPageSelection(sub); }
int ViewModelEditSlot() { return g_vmEditSlot; }
int ViewModelMenuPageCount() { return kViewModelMenuPageCount; }

void ViewModelFormatProcessStats(char* line, size_t cap) {
    sprintf_s(line, (int)cap,
        "[viewmodel] enabled=%d hook=%d failed=%d profiles=%d calls=%u applied=%u binds=%u loads=%u saves=%u (process totals)",
        g_viewModelSettings.enabled ? 1 : 0, g_vmHooked ? 1 : 0, g_vmHookFailed ? 1 : 0, g_vmStore.count,
        g_vmCalcCalls, g_vmApplied, g_vmBindingChanges, g_vmLoadRequests, g_vmSaveRequests);
}

void ViewModelFormatMirrorStats(char* line, size_t cap) {
    sprintf_s(line, (int)cap,
        "[viewmodel mirror] mode=%s global=%d native=%d failed=%d conflict=%d changes=%u restores=%u builds=%u matrices=%u",
        g_viewModelSettings.mirrorPerModel ? "model" : "global", g_viewModelSettings.mirrorEnabled ? 1 : 0,
        g_vmMirrorActive ? 1 : 0, g_vmMirrorFailed ? 1 : 0, g_vmMirrorConflict ? 1 : 0,
        g_vmMirrorChanges, g_vmMirrorRestores, g_vmMirrorBuilds, g_vmMirrorMatrices);
}

void ViewModelFormatScaleStats(char* line, size_t cap) {
    sprintf_s(line, (int)cap,
        "[viewmodel scale] off=%d bones=%d fieldWrites=%u rewrites=%u boneBuilds=%u",
        g_offModelScale, g_vmScaleUseBones ? 1 : 0, g_vmScaleFieldWrites, g_vmScaleRewrites, g_vmScaleBoneBuilds);
}

bool ViewModelConflictsWithBuildSlot(void** slot, int buildVmtIndex) {
    static constexpr int kCalcVmt = 222;
    if (g_vmMirrorBuildSlot && slot == g_vmMirrorBuildSlot) return true;
  return g_vmHookSlot && slot == (g_vmHookSlot - (kCalcVmt - buildVmtIndex));
}

bool ViewModelUpstreamIsBuildHook(void* upstream) {
    return upstream == (void*)&Hooked_ViewModelBuild;
}
