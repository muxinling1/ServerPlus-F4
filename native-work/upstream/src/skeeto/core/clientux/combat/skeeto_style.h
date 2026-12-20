// skeeto_style.h — DIY kill-feedback style catalog (VPK / loose)
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include <memory>
#include <vector>

enum {
	kDlcMaxStyles = 512,
	kDlcMaxNamed = 24,
	kDlcMaxParticleExtra = 8,
	kDlcMaxSoundExtra = 8,
	kDlcMaxOverlaySequence = 90
};

using DlcOverlaySequence = std::vector<std::array<char, 96>>;

struct DlcFx {
	char overlay[96];  // r_screenoverlay path (no materials/, no ext)
	// Optional deterministic sequence. Screen overlays share one engine slot,
	// so these materials are displayed in order rather than layered.
	std::shared_ptr<const DlcOverlaySequence> overlaySequence;
	int OverlayFrameCount() const { return overlaySequence ? static_cast<int>(overlaySequence->size()) : 0; }
	int overlayStepMs; // interval between entries; 0 = 40 ms
	char particle[64]; // DispatchParticleEffect name (empty = skip)
	char particleExtra[kDlcMaxParticleExtra][64]; // optional extras from JSON "particles"
	int particleExtraCount;
	char sound[96];    // play path under sound/
	char soundExtra[kDlcMaxSoundExtra][96]; // optional pool from JSON "sounds" (random pick one)
	int soundExtraCount;
	int priority;
	int overlayMs;     // optional; 0 = use DLL default for that event (hit shorter, etc.)
	bool used;
	bool worldSpace;   // true = spawn at world xyz; false = screen-space (0,0,0)
};

struct DlcNamedFx {
	char key[40];
	DlcFx fx;
};

struct DlcStyle {
	char id[48];
	char name[64];
	char channel[8]; // ci | si | ff | fx
	int sort;
	bool streakEnabled;
	int streakWrap;     // 0 = no wrap
	int streakPriority; // base priority for streak_* events
	DlcFx hit{};
	DlcFx kill{};
	DlcFx headshot{};
	DlcFx melee{};
	DlcFx hitHead{}; // Optional nonlethal head hit for CI and SI.
	DlcFx grenade{}; // Optional blast-kill candidate for CI and SI.
	DlcFx streak[12]{}; // 1..10 used; [0] unused; [11]=default overflow
	bool streakSlot[12]{};
	// Dedicated melee multi-kill badges: slots 2..10 mirror the streak count;
	// [11] is the default overflow. [0] and [1] stay unused (the first melee
	// kill uses the ordinary melee knife badge).
	DlcFx meleeStreak[12]{};
	bool meleeStreakSlot[12]{};
	DlcNamedFx named[kDlcMaxNamed]{};
	int namedCount;
};

struct DlcCatalog {
	std::unique_ptr<DlcStyle> styles[kDlcMaxStyles];
	int count;
	char ciId[48];
	char siId[48];
	char ffId[48];
	char fxId[48];
	char ciSoundId[48]; // independent CI kill voice; empty = follow ciId
	char siSoundId[48]; // independent SI kill voice; empty = follow siId
};

// Load style JSON. Win32 scan of left4dead2\skeeto\ first (cheap).
// Synchronous GAME enumeration only when allowEngineGlob (disconnected menu).
// Bounded Paint recovery enumerates mounted addon VPKs; never glob GAME during
// map load. A GAME search-path change allows another scan.
void DlcReloadCatalog(const char* gameLeft4Dead2Dir, bool allowEngineGlob);
// Configured admission limit. Changes wait for a safe reload.
inline constexpr int kDlcStyleLimits[] = {64, 96, 128, 256, kDlcMaxStyles};
int DlcStyleLimit();
void DlcSetStyleLimit(int limit);
bool DlcStyleLimitPending();
// Returns true only if this call actually rebuilt the catalog.
bool DlcEnsureCatalog(const char* gameLeft4Dead2Dir, bool allowEngineGlob);
// True only after a real IFileSystem GAME enumeration was attempted for the
// current GAME search path. A loose catalog being non-empty does not imply
// that VPK styles have been discovered. Path changes clear this.
bool DlcEngineGlobTried();
// Sample GetSearchPath("GAME"); if it changed since the last GAME scan, clear
// DlcEngineGlobTried(). Does not enumerate. Call on a bounded Paint cadence.
void DlcNoteGameSearchPath();
// Allow another GAME scan without a path-hash change (late workshop mount).
void DlcAllowEngineGlobAgain();
// True if a saved non-off channel ID is absent from the live catalog.
bool DlcSelectedStyleMissing();
// Open skeeto/skeeto_<id>.json (legacy particles/) for missing saved IDs.
// Hard filename convention only; returns how many styles were added.
int DlcOpenSelectedStyleFiles();
// Query only; does not enumerate files. Used to avoid starting GAME recovery
// before the Source filesystem interface is available.
bool DlcEngineCatalogReady();
int DlcLastEngineJsonCount();
int DlcLastLooseJsonCount();
int DlcLastReloadMs();
// Bounded late-mount recovery on the game/Paint thread. Merges into the current
// catalog, preserving selected IDs. Begin opens one GAME enumeration; each Pump
// visits at most one entry / reads one JSON (existing 8 MiB cap). 4096 entries per
// glob, at most two legacy-compatible globs. Pump: 0 pending, 1 done, -1 failed.
bool DlcCatalogRecoveryBegin();
int DlcCatalogRecoveryPump();
void DlcCatalogRecoveryCancel();
const DlcCatalog* DlcGetCatalog();

const DlcStyle* DlcFindStyle(const char* id);
const DlcStyle* DlcStyleByChannelIndex(const char* channel, int index);
int DlcCountChannel(const char* channel);
const char* DlcChannelNameAt(const char* channel, int index);
const char* DlcChannelIdAt(const char* channel, int index);
int DlcIndexOfSelected(const char* channel); // -1 if off/missing

// Resolve hit, kill, or grenade feedback. Grenade competes with the ordinary kill/streak candidates.
// meleeStreakCount is the consecutive knife-kill count used for the melee-streak badges.
bool DlcResolve(const char* channel, const char* kindHint, bool headshot, bool melee,
	int streakCount, int meleeStreakCount, DlcFx* out);

// Resolve a named event key (e.g. "skeet", "crown") from channel style.
const DlcFx* DlcFindNamedFx(const DlcStyle* st, const char* eventKey);
// Use soundOnly for a separately selected kill voice: visual-only events
// must not mask a lower-priority audible candidate.
bool DlcResolveForStyle(const DlcStyle* st, const char* kindHint, bool headshot, bool melee,
	int streakCount, int meleeStreakCount, DlcFx* out, bool soundOnly);
bool DlcResolveNamed(const char* channel, const char* eventKey, DlcFx* out);

// Resolve a named event from the channel's independent kill-voice pack (falls
// back to the picture pack while the voice is "follow"). Returns true only when
// the named block carries playable sound.
bool DlcResolveKillVoiceNamed(const char* channel, const char* eventKey, DlcFx* out);

void DlcSetSelected(const char* channel, const char* id);
const char* DlcGetSelected(const char* channel);

// Bumped whenever the catalog contents or selected IDs change, so menu owners
// can rebuild their bounded item lists without polling individual fields.
unsigned DlcCatalogGeneration();

// Independent kill-voice selection. Empty id (or "follow") keeps the voice
// bound to the channel's picture pack; DlcGetSoundSelected reports "follow".
void DlcSetSoundSelected(const char* channel, const char* id);
const char* DlcGetSoundSelected(const char* channel);

// Cycle: off -> style0 -> style1 ... -> off. Returns new id or "off".
const char* DlcCycleChannel(const char* channel, int dir);

// Resolve which sound path to play for this FX block.
// No "sounds" → sound (legacy). With "sounds" → random among sounds (+ sound if set).
// Writes into out (size outN); returns out on hit, nullptr if none.
const char* DlcPickSound(const DlcFx* fx, char* out, size_t outN);
