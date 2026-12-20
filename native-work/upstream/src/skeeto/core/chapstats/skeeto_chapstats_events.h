#pragma once

enum ChapStatsScoreToastKind {
	kCsToastCommon = 0, kCsToastSi, kCsToastHeadshot, kCsToastRevive,
	kCsToastSupport, kCsToastPenalty, kCsToastSpecial
};
enum ChapStatsScoreDetail {
	kCsDetailNone = 0,
	kCsDetailMelee, kCsDetailSkeet, kCsDetailMeleeSkeet, kCsDetailChargerLevel, kCsDetailCrownMelee,
	kCsDetailSmoker, kCsDetailHunter, kCsDetailJockey, kCsDetailChargerPummel
};

void ChapStatsOnEvent(const char* name, void* event);
void ChapStatsBumpDamage(int uid, int damage);
void ChapStatsBumpTakenDamage(int uid, int damage);
