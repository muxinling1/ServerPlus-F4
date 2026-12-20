#pragma once

#include "view/skeeto_skviewmodel.h"
#include "shared/skeeto_ui_text.h"

#include <cstddef>

enum class ViewModelMenuAction {
    Enabled, PosX, PosY, PosZ, Pitch, Yaw, Roll, MoveStep, AngleStep,
    PivotX, PivotY, PivotZ, Scale, Slot, ResetPosition, ResetRotation, ResetAll, Mirror, MirrorModel, Reload
};

struct ViewModelMenuItem {
    UiId label;
    const wchar_t* fallback;
    ViewModelMenuAction action;
};

void ViewModelGamePump();
void ViewModelHeldEditPump();

void ViewModelMenuKey(int digit);
void ViewModelMenuAdjust(int direction);
const skviewmodel::Pose* ViewModelMenuPose();
const wchar_t* ViewModelMenuModelName();
const wchar_t* ViewModelStatusText();
skviewmodel::Pose* ViewModelEditablePose();

int ViewModelMenuPageCount();
const ViewModelMenuItem* ViewModelMenuItemAt(int sub, int digit);
ViewModelMenuAction ViewModelMenuPageSelection(int sub);
ViewModelMenuAction ViewModelMenuSelected();
void ViewModelMenuSetSelection(ViewModelMenuAction action);
void ViewModelMenuSyncSubPage(int sub);

int ViewModelEditSlot();
bool ViewModelGlobalMirrorActive();

void ViewModelPublishMirrorCommand(int action);
void ViewModelConsoleMirror(int* cmd);

void ViewModelFormatProcessStats(char* line, size_t cap);
void ViewModelFormatMirrorStats(char* line, size_t cap);
void ViewModelFormatScaleStats(char* line, size_t cap);

void ViewModelScaleBones(float (*bones)[3][4], const unsigned* flags, int count, int mask,
    skviewmodel::Vec origin, float scale);
bool ViewModelConflictsWithBuildSlot(void** slot, int buildVmtIndex);
bool ViewModelUpstreamIsBuildHook(void* upstream);