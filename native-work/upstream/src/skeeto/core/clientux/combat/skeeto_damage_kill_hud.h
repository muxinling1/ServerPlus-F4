#pragma once

enum class DamageKillTier { Common, Special, Boss };

bool DamageKillHudWanted();
bool DamageKillHudNeedsCommonImpact();
bool DamageKillHudNeedsSpecialDamage();
void DamageKillHudOnSpecialHeadImpact(int entity);
void DamageKillHudOnCommonImpact(int entity, const float* point, bool headshot);
bool DamageKillHudOnCommonDamage(int entity, const float* point, int damage, bool headshot);
void DamageKillHudOnSpecialDamage(int entity, void* target, const float* point, int damage, int remainingHp, bool witch = false, int serverHitgroup = -1);
void DamageKillHudOnKill(DamageKillTier tier, int entity, const float* point, bool headshot, bool witch = false);
void DamageKillHudReset();
void DamageKillHudOnChapter(bool sameMap);
void DamageKillHudOnMissionLost();
void DamageKillHudOnDisconnect();
void DamageKillHudCounterWorker(bool flush);
void DamageKillHudSyncCounterSettings();
void DamageKillHudResetDefaults();
void DamageKillHudPaint(bool worldVisible, bool screenVisible);
void DamageKillHudNudgeCounter(int dx, int dy);
void DamageKillHudResetCounterPosition();

enum class DamageKillPopupMode { All, Kills, Skulls, DamageOnly, Count };
enum class DamageKillCounterMode { Campaign, Chapter, ChapterWipe, Session, Persistent, Count };
struct DamageKillHudSettings {
    bool enabled = false;
    DamageKillPopupMode mode = DamageKillPopupMode::All;
    bool cumulative = false;
    bool specialOnly = false;
    bool counter = true;
    bool rings = true;
    DamageKillCounterMode counterMode = DamageKillCounterMode::Campaign;
    bool ShowsDamage() const { return mode == DamageKillPopupMode::All || mode == DamageKillPopupMode::DamageOnly; }
};
extern DamageKillHudSettings g_damageKillHud;
