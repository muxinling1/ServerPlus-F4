#pragma once
// CF 生化/挑战击杀反馈 · 运行时（移植自旧 2.2.23-1 skeeto_cf_feedback_hud.h）。
// Paint 线程持有状态机与绘制；伤害事件生产者只追加一个有界小任务。
#include <Windows.h>
#include <atomic>
#include "clientux/combat/skeeto_cf_feedback.h"

// --- 可调设置（由菜单修改、settings 持久化）---
extern int g_cfFeedbackMode;   // 0 竞技(关闭CF) / 1 生化 / 2 挑战
extern int g_cfFeedbackScope;  // 0 全部 / 1 仅普感 / 2 仅特感
extern int g_cfBioStarSize, g_cfBioFlightSpeed;
extern int g_cfChallengeStarSize, g_cfChallengeFlightSpeed;
extern int g_cfSideSize, g_cfSideX, g_cfSideY;
extern int g_cfEnergySize, g_cfEnergyX, g_cfEnergyY;
extern int g_cfBadgeSize, g_cfBadgeX, g_cfBadgeY;
extern bool g_cfDefense;       // 防化服“满血首次掉血”提示独立开关

// 需求/状态信号（atomic，Paint 写、事件组件与命令读）。
// Demand 承载 enabled 时的 mode（>0 才入队）；TargetDemand 承载 scope（0/1/2）。
extern std::atomic_int g_cfFeedbackDemand, g_cfFeedbackTargetDemand;
extern std::atomic_bool g_cfBoostRequest, g_cfBoostArmed, g_cfHudReset;

bool CfFeedbackWanted();            // 依据 Demand：>0 表示当前需要 CF 反馈
bool CfFeedbackAccepts(bool special);  // 依据 TargetDemand(scope) 判定普感/特感
// 生产者入口：kind 0=reset / 1=hit / 2=killed / 3=host event。
void CfFeedbackEnqueue(int kind, int target, int damage, int special, int burn, int cat);
int CfFeedbackSiTarget(int ent);
constexpr int CfFeedbackWitchTarget(int ent) { return 1500000001 + (ent > 0 && ent <= 2047 ? ent : 0); }
// 每帧驱动：消费任务、推进状态机、绘制。
void CfFeedbackPaint();
// 菜单内 10 秒预览。
void CfFeedbackSetMode(int mode);
void CfFeedbackPreview();
// 菜单状态行文本。
const wchar_t* CfFeedbackDataLabel();
// 菜单“重置 CF HUD 布局”。
void CfFeedbackResetLayout();

// --- 控制台命令回调（在 skcmd_register 注册）---
void SkCmd_CfFeedback(int* cmd);
void SkCmd_CfBoost(int* cmd);
