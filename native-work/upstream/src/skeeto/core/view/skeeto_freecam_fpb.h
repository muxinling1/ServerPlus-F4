#pragma once
// FreeCam + first-person body runtime. Implementation: skeeto_freecam_fpb.cpp.
// Options/state are owned here; Save/Load/Menu in proxy touch them via this header.
#include "view/skeeto_fpb.h"
#include "view/skeeto_fpb_dynamic.h"
#include "view/skeeto_fpb_viewcompat.h"
#include "shared/skeeto_bootstrap_common.h"

#include <cstdint>

extern bool g_optFreeCam;
extern bool g_optFreeCamHideVm;
extern int g_freeCamSpeed;
extern bool g_freeCamFlying;

extern skeeto_fpb::Settings g_fpb;
extern skeeto_fpb::ProfileStore g_fpbProfiles;
extern wchar_t g_fpbPath[SKT_PATH_CAP];
extern skeeto_fpb::StudioInfo g_fpbStudio;
extern skeeto_fpb::dynamic::Track g_fpbTrack;
extern skeeto_fpb::viewcompat::CameraLatch g_fpbViewLatch;
extern skeeto_fpb::freecamerabody::Transition g_fpbCamTransition;
extern skeeto_fpb::viewcompat::Mode g_fpbViewMode;
extern bool g_fpbWorldBody;
extern bool g_fpbGateOpen;
extern float g_fpbViewHoriz, g_fpbViewEyeZ;
extern int g_fpbShoulderCached;
extern char g_fpbStatus[128];
extern uint32_t g_fpbCamEpoch;

void FreeCamSetFlying(bool on);
void FreeCamEndSession();
void FreeCamToggleFlying();
const wchar_t* FreeCamStateText();
bool FreeCamSceneReady();
void FreeCamApplyCreateMove(void* command);
void FreeCamPaintPump();
bool ClientModeMoveWanted();

bool SamplePlayingCamera(const void* ent, bool& third, bool& shoulder);
void FpbPaintPump();
void FpbEndSession();
void FpbResetTrack();
void FreecamFpbSettingsResetDefaults();
bool FpbLoadProfiles();
bool FpbSaveProfiles();
void SkCmd_FreeCam(int* cmd);

int FpbMenuPageCount(int page);
bool FpbMenuKey(int digit);
bool FpbMenuAdjust(int dir);
