#pragma once

#include "ui_main/skeeto_mainui_layout_types.h"

constexpr int kMainUiHubPageSize = 22;
constexpr int kMainUiHubCols = 2;
constexpr int kMainUiHubRowPitch = 33;
constexpr int kMainUiHubRowH = 31;
constexpr int kMainUiHubPageMax = 22;
constexpr int kMainUiHubRowAction = 770;
constexpr int kMainUiHubPadX = 16;
constexpr int kMainUiHubInnerW = 984;
constexpr int kMainUiHubPanelY = 24;
constexpr int kMainUiHubPanelH = 536;
constexpr int kMainUiHubTitleY = 40;
constexpr int kMainUiHubBackY = 38;
constexpr int kMainUiHubHeadY = 96;
constexpr int kMainUiHubListY = 140;
constexpr int kMainUiHubFooterY = 510;
constexpr int kMainUiHubHintY = 560;

static_assert(kMainUiHubPageSize <= kMainUiHubPageMax, "hub row buffers and action ids cap page size");
static_assert(kMainUiHubListY + (kMainUiHubPageSize / kMainUiHubCols - 1) * kMainUiHubRowPitch + kMainUiHubRowH <= kMainUiHubFooterY,
              "list must fit above the footer");

void MainUiHubParameterized(int action, const char* parameter);
bool MainUiOpenBattleReport();
bool MainUiHubDispatch(int action);
void MainUiHubPump();
void MainUiHubDraw(bool registration);
void MainUiServerPresentation(const MainUiLayoutSlot& slot, const wchar_t** name, const wchar_t** details,
                              unsigned* version);