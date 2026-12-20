#pragma once

// CF 动态准星（本地完整功能版）：沿用旧 2.2.23-1 的独立入口与完整页面，
// 保留 CF 命名与素材依赖（cf_skeeto/crosshair/hit）。
#include "view/skeeto_xhair_style.h" // XhairTune
#include <Windows.h>

// 可调数值字段（菜单 Action 映射到这里）。
enum class CfXhairField {
	Color,
	Size,
	Gap,
	ShotgunGap,
	Length,
	Thick,
	ShotgunRing,
};

// ---- 菜单读取状态 ----
bool CfXhairEnabled();
int CfXhairStyle();
XhairTune& CfXhairTuneRef();
bool CfXhairArt();
int CfXhairHold();
int CfXhairShotgunGap();
int CfXhairShotgunRing();
int CfXhairSel();
void CfXhairSetSel(int sel);

// 样式显示名：0..4 复用静态准星前 5 个样式名，5 为“点状十字”。
const wchar_t* CfXhairStyleName(int style);

// ---- 菜单动作 ----
void CfXhairToggle();
void CfXhairCycleStyle();
void CfXhairToggleArt();
void CfXhairCycleHold();
void CfXhairReset();
void CfXhairAdjustField(CfXhairField field, int dir);

// ---- 运行时 ----
bool CfXhairWanted();
void CfXhairNoteHit();
void CfXhairStatePump();
void CfXhairPaint();
void CfXhairBoundaryReset();

// ---- 近战音效观察（接入 EngineSound Emit hook）----
void CfMeleeObserve(int source, const char* raw, int flags);
