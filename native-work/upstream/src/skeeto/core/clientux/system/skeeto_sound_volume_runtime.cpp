#include "clientux/system/skeeto_sound_volume_runtime.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "clientux/system/skeeto_sound_volume_bus_externs.h"
#include "settings/skeeto_clientux_settings.h"
#include "clientux/music/skeeto_safe_music.h"
#include "clientux/system/skeeto_idle_flashlight.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/helpers/skeeto_owned_cvar.h"
#include "bus/skeeto_host.h"
#include "menu/shell/skeeto_menu_pages.h"
#include "navigation/skeeto_navigation.h"
#include "view/skeeto_cf_xhair.h"
#include "clientux/combat/skeeto_throw_notice.h"
#include "clientux/combat/skeeto_cf_feedback_runtime.h"
#include <cstring>
#include <cctype>

using EngineSoundEmitFn = void(__thiscall*)(void*, void*, int, int, const char*,
	float, float, int, int, const float*, const float*, void*, bool, float, int);
EngineSoundEmitFn g_origEngineSoundEmitLevel = nullptr;
EngineSoundEmitFn g_origEngineSoundEmitAtten = nullptr;
bool g_engineSoundHooked = false;
EngineSoundEmitFn g_origEngineSoundEmitInternal = nullptr;
std::atomic_bool g_engineSoundInternalHooked{false};
bool g_soundVolumeInternalFailed = false;
DWORD g_soundVolumeInternalRetryAt = 0;
uint8_t* g_soundVolumeInternalTarget = nullptr;
std::atomic_bool g_soundStartHooked{false};
bool g_soundStartFailed = false;
DWORD g_soundStartRetryAt = 0;
uint8_t* g_soundStartTarget = nullptr;
uint8_t* g_soundStartTrampoline = nullptr;
static constexpr int kVmtEngineSoundEmitLevel = 5;
static constexpr int kVmtEngineSoundEmitAtten = 6;
extern void* g_audioMixerVars[];
extern void* g_backgroundVolumeVar;
extern DWORD g_audioMixerSyncAt;
#include "shared/skeeto_idle_externs.h"

static bool SoundSampleContains(const char* sample, const char* needle) {
	if (!sample || !needle || !needle[0]) return false;
	for (const char* p = sample; *p; ++p) {
		const char* a = p;
		const char* b = needle;
		while (*a && *b && tolower((unsigned char)*a) == tolower((unsigned char)*b)) {
			++a;
			++b;
		}
		if (!*b) return true;
	}
	return false;
}

enum class SoundVolumeGroup : unsigned char {
	None,
	Gunfire,
	WeaponHandling,
	Melee,
	Chainsaw,
	Footsteps,
	SurvivorVoice,
	SpecialInfected,
	CommonInfected,
	Tank,
	Witch,
	Explosions,
	Throwables,
	Ambient,
	Ui,
	Vehicles,
	Items,
	ScriptCue,
};

static constexpr char SoundPathLower(char c) {
	return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : (c == '\\' ? '/' : c);
}

static constexpr bool SoundPathStartsWith(const char* sample, const char* prefix) {
	if (!sample || !prefix) return false;
	while (*prefix) {
		if (!*sample || SoundPathLower(*sample) != SoundPathLower(*prefix)) return false;
		++sample;
		++prefix;
	}
	return true;
}

static constexpr bool SoundPathContains(const char* sample, const char* needle) {
	if (!sample || !needle || !*needle) return false;
	for (const char* p = sample; *p; ++p) {
		const char* a = p;
		const char* b = needle;
		while (*a && *b && SoundPathLower(*a) == SoundPathLower(*b)) {
			++a;
			++b;
		}
		if (!*b) return true;
	}
	return false;
}

static constexpr bool SoundSourceControlPrefix(char c) {
	return c == '*' || c == '#' || c == '!' || c == '@' || c == '>' || c == '<'
		|| c == '^' || c == ')' || c == '}' || c == '$' || c == '?' || c == ' ' || c == '\t';
}

static constexpr const char* NormalizeSoundSample(const char* sample) {
	if (!sample) return "";
	while (*sample && SoundSourceControlPrefix(*sample)) ++sample;
	return SoundPathStartsWith(sample, "sound/") ? sample + 6 : sample;
}

static constexpr bool IsKnownMeleeWeaponPath(const char* sample) {
	return SoundPathStartsWith(sample, "weapons/melee/")
		|| SoundPathStartsWith(sample, "weapons/axe/")
		|| SoundPathStartsWith(sample, "weapons/bat/")
		|| SoundPathStartsWith(sample, "weapons/baseball_bat/")
		|| SoundPathStartsWith(sample, "weapons/cricket_bat/")
		|| SoundPathStartsWith(sample, "weapons/cricketbat/")
		|| SoundPathStartsWith(sample, "weapons/crowbar/")
		|| SoundPathStartsWith(sample, "weapons/electric_guitar/")
		|| SoundPathStartsWith(sample, "weapons/fireaxe/")
		|| SoundPathStartsWith(sample, "weapons/frying_pan/")
		|| SoundPathStartsWith(sample, "weapons/golf_club/")
		|| SoundPathStartsWith(sample, "weapons/guitar/")
		|| SoundPathStartsWith(sample, "weapons/katana/")
		|| SoundPathStartsWith(sample, "weapons/knife/")
		|| SoundPathStartsWith(sample, "weapons/machete/")
		|| SoundPathStartsWith(sample, "weapons/pan/")
		|| SoundPathStartsWith(sample, "weapons/pitchfork/")
		|| SoundPathStartsWith(sample, "weapons/shovel/")
		|| SoundPathStartsWith(sample, "weapons/tonfa/");
}

static constexpr bool IsThrowableWeaponPath(const char* sample) {
	return SoundPathStartsWith(sample, "weapons/molotov/")
		|| SoundPathStartsWith(sample, "weapons/pipe_bomb/")
		|| SoundPathStartsWith(sample, "weapons/pipebomb/")
		|| SoundPathStartsWith(sample, "weapons/vomitjar/")
		|| SoundPathStartsWith(sample, "weapons/bile_jar/")
		|| SoundPathStartsWith(sample, "weapons/bilejar/");
}

static constexpr bool IsExplosionPath(const char* sample) {
	if (SoundPathStartsWith(sample, "weapons/explode/")
		|| SoundPathStartsWith(sample, "ambient/explosions/"))
		return true;
	if (SoundPathContains(sample, "explod") || SoundPathContains(sample, "/blast"))
		return true;
	return false;
}

static constexpr bool IsVehiclePath(const char* sample) {
	if (SoundPathStartsWith(sample, "vehicles/")
		|| SoundPathStartsWith(sample, "npc/vehicles/"))
		return true;
	// Parish finale uses a C130; its loops often say propeller/c130, not helicopter.
	return SoundPathContains(sample, "helicopter")
		|| SoundPathContains(sample, "chopper")
		|| SoundPathContains(sample, "c130")
		|| SoundPathContains(sample, "propeller")
		|| SoundPathContains(sample, "airplane")
		|| SoundPathContains(sample, "aircraft")
		|| SoundPathContains(sample, "rotor")
		|| SoundPathContains(sample, "/boat")
		|| SoundPathContains(sample, "ferry");
}

static constexpr bool IsSpecialInfectedPath(const char* sample) {
	return SoundPathStartsWith(sample, "player/hunter/")
		|| SoundPathStartsWith(sample, "player/smoker/")
		|| SoundPathStartsWith(sample, "player/boomer/")
		|| SoundPathStartsWith(sample, "player/charger/")
		|| SoundPathStartsWith(sample, "player/jockey/")
		|| SoundPathStartsWith(sample, "player/spitter/")
		|| SoundPathStartsWith(sample, "player/pz/");
}

static constexpr SoundVolumeGroup ClassifySoundVolumeSample(const char* rawSample) {
	const char* sample = NormalizeSoundSample(rawSample);
	if (SoundPathStartsWith(sample, "emsc/")
		|| SoundPathStartsWith(sample, "lasc/")
		|| SoundPathStartsWith(sample, "weapons/spent_mags/"))
		return SoundVolumeGroup::ScriptCue;
	if (SoundPathStartsWith(sample, "player/footsteps/"))
		return SoundVolumeGroup::Footsteps;
	if (SoundPathStartsWith(sample, "player/survivor/voice/"))
		return SoundVolumeGroup::SurvivorVoice;
	// swing = whoosh / miss; hit = shove + melee flesh/world impact (vanilla shove lives here).
	if (SoundPathStartsWith(sample, "player/survivor/swing/")
		|| SoundPathStartsWith(sample, "player/survivor/hit/"))
		return SoundVolumeGroup::Melee;
	if (SoundPathStartsWith(sample, "weapons/chainsaw/"))
		return SoundVolumeGroup::Chainsaw;
	if (IsKnownMeleeWeaponPath(sample))
		return SoundVolumeGroup::Melee;
	if (IsThrowableWeaponPath(sample))
		return SoundVolumeGroup::Throwables;
	if (SoundPathStartsWith(sample, "weapons/")
		&& (SoundPathContains(sample, "/gunfire/")
			|| (SoundPathContains(sample, "/grenadefire/")
				&& SoundPathContains(sample, "/grenade_launcher_fire"))
			|| SoundPathContains(sample, "/50cal_shoot")
			|| SoundPathContains(sample, "/minigun_shoot")))
		return SoundVolumeGroup::Gunfire;
	if (SoundPathStartsWith(sample, "weapons/")
		&& (SoundPathContains(sample, "/gunother/")
			|| SoundPathContains(sample, "/grenadeother/")
			|| SoundPathContains(sample, "/clipempty_")))
		return SoundVolumeGroup::WeaponHandling;
	if (IsExplosionPath(sample))
		return SoundVolumeGroup::Explosions;
	if (SoundPathStartsWith(sample, "player/tank/")
		|| SoundPathStartsWith(sample, "npc/tank/"))
		return SoundVolumeGroup::Tank;
	if (SoundPathStartsWith(sample, "npc/witch/"))
		return SoundVolumeGroup::Witch;
	if (IsSpecialInfectedPath(sample))
		return SoundVolumeGroup::SpecialInfected;
	if (SoundPathStartsWith(sample, "npc/infected/"))
		return SoundVolumeGroup::CommonInfected;
	if (IsVehiclePath(sample))
		return SoundVolumeGroup::Vehicles;
	if (SoundPathStartsWith(sample, "player/items/")
		|| SoundPathStartsWith(sample, "items/"))
		return SoundVolumeGroup::Items;
	if (SoundPathStartsWith(sample, "ui/")
		|| SoundPathStartsWith(sample, "buttons/"))
		return SoundVolumeGroup::Ui;
	if (SoundPathStartsWith(sample, "ambient/")
		|| SoundPathStartsWith(sample, "doors/")
		|| SoundPathStartsWith(sample, "physics/"))
		return SoundVolumeGroup::Ambient;
	return SoundVolumeGroup::None;
}

static_assert(ClassifySoundVolumeSample("weapons/rifle/gunfire/rifle_fire_1.wav") == SoundVolumeGroup::Gunfire,
	"rifle fire must use the gunfire slider");
static_assert(ClassifySoundVolumeSample("weapons/grenade_launcher/grenadefire/grenade_launcher_fire_1.wav") == SoundVolumeGroup::Gunfire,
	"grenade launcher firing must use the gunfire slider");
static_assert(ClassifySoundVolumeSample("weapons/grenade_launcher/grenadefire/grenade_launcher_explode_2.wav") == SoundVolumeGroup::Explosions,
	"grenade explosions must use the explosion slider");
static_assert(ClassifySoundVolumeSample("weapons/smg/gunother/smg_clipout_1.wav") == SoundVolumeGroup::WeaponHandling,
	"reload and handling samples must use the handling slider");
static_assert(ClassifySoundVolumeSample("weapons/melee/katana/katana_swing_miss1.wav") == SoundVolumeGroup::Melee,
	"melee samples must use the melee slider");
static_assert(ClassifySoundVolumeSample("weapons/chainsaw/chainsaw_start_1.wav") == SoundVolumeGroup::Chainsaw,
	"chainsaw must use its own slider");
static_assert(ClassifySoundVolumeSample("weapons/cricketbat/melee_cricket_bat_01.wav") == SoundVolumeGroup::Melee,
	"the shipped cricket-bat directory must use the melee slider");
static_assert(ClassifySoundVolumeSample("player/survivor/swing/Swish_WeaponSwing_Swipe6.wav") == SoundVolumeGroup::Melee,
	"shared survivor melee swings must use the melee slider");
static_assert(ClassifySoundVolumeSample("player/survivor/hit/rifle_swing_hit_infected1.wav") == SoundVolumeGroup::Melee,
	"vanilla shove / survivor hit samples must use the melee slider");
static_assert(ClassifySoundVolumeSample(")player/hunter/voice/attack/hunter_attackmix_01.wav") == SoundVolumeGroup::SpecialInfected,
	"special-infected paths must use the special slider");
static_assert(ClassifySoundVolumeSample("npc/witch/voice/attack/female_distantscream1.wav") == SoundVolumeGroup::Witch,
	"witch paths must use the witch slider");
static_assert(ClassifySoundVolumeSample("player/tank/voice/pain/tank_pain_01.wav") == SoundVolumeGroup::Tank,
	"tank paths must use the tank slider");
static_assert(ClassifySoundVolumeSample("npc/infected/action/rage/female/rage_68.wav") == SoundVolumeGroup::CommonInfected,
	"common-infected paths must use the common slider");
static_assert(ClassifySoundVolumeSample("player/survivor/voice/producer/thanks01.wav") == SoundVolumeGroup::SurvivorVoice,
	"survivor speech must use the voice slider");
static_assert(ClassifySoundVolumeSample("player/footsteps/concrete1.wav") == SoundVolumeGroup::Footsteps,
	"footsteps must use the movement slider");
static_assert(ClassifySoundVolumeSample("weapons/molotov/fire_loop_1.wav") == SoundVolumeGroup::Throwables,
	"molotov samples must use the throwable slider");
static_assert(ClassifySoundVolumeSample("weapons/pipe_bomb/beep.wav") == SoundVolumeGroup::Throwables,
	"pipe bomb samples must use the throwable slider");
static_assert(ClassifySoundVolumeSample("ambient/atmosphere/town_ambience.wav") == SoundVolumeGroup::Ambient,
	"ambient samples must use the ambient slider");
static_assert(ClassifySoundVolumeSample("ui/menu_click01.wav") == SoundVolumeGroup::Ui,
	"ui samples must use the ui slider");
static_assert(ClassifySoundVolumeSample("buttons/button14.wav") == SoundVolumeGroup::Ui,
	"button samples must use the ui slider");
static_assert(ClassifySoundVolumeSample("vehicles/helicopter_start.wav") == SoundVolumeGroup::Vehicles,
	"vehicle samples must use the vehicle slider");
static_assert(ClassifySoundVolumeSample("ambient/machines/c130_propeller_loop.wav") == SoundVolumeGroup::Vehicles,
	"parish C130-style propeller loops must use the vehicle slider");
static_assert(ClassifySoundVolumeSample("player/items/pain_pills/pills_deploy_1.wav") == SoundVolumeGroup::Items,
	"item samples must use the item slider");
static_assert(ClassifySoundVolumeSample("emsc/dryfire_rifle.mp3") == SoundVolumeGroup::ScriptCue,
	"dry-fire cues must use the ammo cue slider");
static_assert(ClassifySoundVolumeSample("lasc/click.mp3") == SoundVolumeGroup::ScriptCue,
	"low-ammo clicks must use the ammo cue slider");
static_assert(ClassifySoundVolumeSample("weapons/spent_mags/handguns/generic_mag1.wav") == SoundVolumeGroup::ScriptCue,
	"magazine drops must use the ammo cue slider");
static_assert(ClassifySoundVolumeSample("custom/server/alert.wav") == SoundVolumeGroup::None,
	"unknown custom sounds must remain unchanged");

int* SoundVolumePercentPtr(int menuSelection) {
	switch (menuSelection) {
	case 0: return &g_optClientGunfireVol;
	case 1: return &g_optClientWeaponHandlingVol;
	case 2: return &g_optClientMeleeVol;
	case 3: return &g_optClientChainsawVol;
	case 4: return &g_optClientFootstepVol;
	case 5: return &g_optClientSurvivorVoiceVol;
	case 6: return &g_optClientSpecialInfectedVol;
	case 7: return &g_optClientCommonInfectedVol;
	case 8: return &g_optClientTankVol;
	case 9: return &g_optClientWitchVol;
	case 10: return &g_optClientExplosionVol;
	case 11: return &g_optClientThrowableVol;
	case 12: return &g_optClientAmbientVol;
	case 13: return &g_optClientUiVol;
	case 14: return &g_optClientVehicleVol;
	case 15: return &g_optClientItemVol;
	case 16: return &g_optClientScriptCueVol;
	default: return nullptr;
	}
}

int* AudioMixerPercentPtr(int index) {
	if (index >= 1 && index <= kSoundVolumeSliderCount)
		return SoundVolumePercentPtr(index - 1);
	if (index == kSoundVolumeSliderCount + 1)
		return &g_optSfxVol;
	if (index == kSoundVolumeSliderCount + 2)
		return SafeMusicVolumePtr();
	if (index == kSoundVolumeSliderCount + 3) return LastMusicVolumePtr();
	return nullptr;
}

static std::atomic_bool g_audioMixerPushPending{false};
static std::atomic<int> g_backgroundVolumePending{-1};

void AudioMixerPushConVars() {
	// Menu/model callers can be outside Paint. Do not call ICvar or run its
	// change callbacks there. The next Paint applies the current UI settings.
	g_audioMixerPushPending.store(true, std::memory_order_release);
}

void BackgroundPushVolumeConVar(int value) {
	g_backgroundVolumePending.store(value, std::memory_order_release);
}

static void BackgroundFlushVolumeConVar() {
	const int value = g_backgroundVolumePending.exchange(-1, std::memory_order_acq_rel);
	if (value >= 0) SkeetoOwnedConVarSetInt(g_backgroundVolumeVar, value);
}

static void AudioMixerFlushConVars() {
	if (!g_audioMixerPushPending.exchange(false, std::memory_order_acq_rel)) return;
	SkeetoOwnedConVarSetInt(g_audioMixerVars[0], g_optClientSoundVolume ? 1 : 0);
	for (int i = 1; i < kAudioMixerConVarCount; ++i)
		if (int* value = AudioMixerPercentPtr(i)) SkeetoOwnedConVarSetInt(g_audioMixerVars[i], *value);
}

void AudioMixerSyncFromConVars() {
	if (!g_run.load(std::memory_order_relaxed)) return;
	AudioMixerFlushConVars();
	BackgroundFlushVolumeConVar();
	const DWORD now = GetTickCount();
	if (g_audioMixerSyncAt && (LONG)(now - g_audioMixerSyncAt) < 0) return;
	g_audioMixerSyncAt = now + 100;
	BackgroundSyncVolumeFromConVar();
	bool changed = false;
	if (g_audioMixerVars[0]) {
		const int enabled = ConVarReadIntBounded(g_audioMixerVars[0], 0, 1);
		if (enabled >= 0 && (enabled != 0) != g_optClientSoundVolume) {
			g_optClientSoundVolume = enabled != 0;
			changed = true;
		}
	}
	for (int i = 1; i < kAudioMixerConVarCount; ++i) {
		int* value = AudioMixerPercentPtr(i);
		if (!value || !g_audioMixerVars[i]) continue;
		const int volume = ConVarReadIntBounded(g_audioMixerVars[i], 0, 100);
		if (volume >= 0 && volume != *value) {
			*value = volume;
			changed = true;
		}
	}
	if (changed) {
		RequestDeferredSettingsSave(now + 800);
	}
}

static bool SoundVolumesWanted() {
	// Master off, or every slider at 100%, is the no-hook state.
	if (!g_optClientSoundVolume) return false;
	for (int i = 0; i < kSoundVolumeSliderCount; ++i) {
		const int* value = SoundVolumePercentPtr(i);
		if (value && *value != 100) return true;
	}
	return false;
}

static int SoundVolumePercent(SoundVolumeGroup group) {
	switch (group) {
	case SoundVolumeGroup::Gunfire: return g_optClientGunfireVol;
	case SoundVolumeGroup::WeaponHandling: return g_optClientWeaponHandlingVol;
	case SoundVolumeGroup::Melee: return g_optClientMeleeVol;
	case SoundVolumeGroup::Chainsaw: return g_optClientChainsawVol;
	case SoundVolumeGroup::Footsteps: return g_optClientFootstepVol;
	case SoundVolumeGroup::SurvivorVoice: return g_optClientSurvivorVoiceVol;
	case SoundVolumeGroup::SpecialInfected: return g_optClientSpecialInfectedVol;
	case SoundVolumeGroup::CommonInfected: return g_optClientCommonInfectedVol;
	case SoundVolumeGroup::Tank: return g_optClientTankVol;
	case SoundVolumeGroup::Witch: return g_optClientWitchVol;
	case SoundVolumeGroup::Explosions: return g_optClientExplosionVol;
	case SoundVolumeGroup::Throwables: return g_optClientThrowableVol;
	case SoundVolumeGroup::Ambient: return g_optClientAmbientVol;
	case SoundVolumeGroup::Ui: return g_optClientUiVol;
	case SoundVolumeGroup::Vehicles: return g_optClientVehicleVol;
	case SoundVolumeGroup::Items: return g_optClientItemVol;
	case SoundVolumeGroup::ScriptCue: return g_optClientScriptCueVol;
	default: return 100;
	}
}

static float ScaleClassifiedSoundVolume(const char* sample, float volume) {
	// All sliders at 100% are the disabled state. The common sound path then
	// avoids touching the sample string entirely.
	if (!SoundVolumesWanted()) return volume;
	const int pct = SoundVolumePercent(ClassifySoundVolumeSample(sample));
	if (pct == 100) return volume;
	float out = volume * ((float)pct / 100.f);
	if (out < 0.f) out = 0.f;
	if (out > 1.f) out = 1.f;
	return out;
}

static bool IsFlashlightSample(const char* sample) {
	// update/ overrides Off to items/flashlight2.wav; base pak used flashlight1.wav.
	// Script names are Player.FlashlightOn/Off. One substring covers all of them.
	return SoundSampleContains(sample, "flashlight");
}

static float ScaleEmitSoundVolume(int channel, const char* sample, float volume) {
	(void)channel;
	if (IdleFlashMuteActive() && IsFlashlightSample(sample))
		return 0.f;
	// Client EmitSound continues into the shared start. Scaling in both places
	// would apply the slider twice. The start hook owns category volume once it
	// is installed; this path remains the fallback when that signature misses.
	if (g_soundStartHooked.load(std::memory_order_acquire))
		return volume;
	return ScaleClassifiedSoundVolume(sample, volume);
}

// CSfxTable::GetName is thiscall and returns with ret 8. A normal __thiscall
// pointer would pop those 8 bytes twice. Prologue check is cmp [ecx+4], 0xFFFF.
extern "C" void __declspec(naked) SkeetoCallSfxGetName(void* self, void* fn, char* buf, int len) {
	__asm {
		push ebp
		mov ebp, esp
		mov ecx, dword ptr [ebp + 8]
		mov eax, dword ptr [ebp + 12]
		push dword ptr [ebp + 20]
		push dword ptr [ebp + 16]
		call eax
		pop ebp
		ret
	}
}

static bool SfxObjectName(void* sfx, char* buf, int cap) {
	if (!sfx || !buf || cap < 2) return false;
	buf[0] = 0;
	__try {
		void** vt = *(void***)sfx;
		auto* code = (const uint8_t*)vt[0];
		if (code[0] != 0x55 || code[1] != 0x8B || code[2] != 0xEC
			|| code[3] != 0x81 || code[4] != 0x79 || code[5] != 0x04
			|| code[6] != 0xFF || code[7] != 0xFF || code[8] != 0x00 || code[9] != 0x00)
			return false;
		SkeetoCallSfxGetName(sfx, (void*)code, buf, cap);
		buf[cap - 1] = 0;
		return buf[0] != 0;
	} __except (EXCEPTION_EXECUTE_HANDLER) {
		buf[0] = 0;
		return false;
	}
}

// Latest gunfire path seen by S_StartSound. The hook only publishes the name.
// Paint emits the layer. Seqlock avoids a torn path.
static char g_gunFeelNoted[160]{};
static std::atomic<unsigned> g_gunFeelNoteSeq{0};
static std::atomic<DWORD> g_gunFeelNoteAt{0};
char g_gunFeelTail[160]{};
DWORD g_gunFeelTailAt = 0;
int g_gunFeelTailPitch = 100;
float g_gunFeelTailVol = 0.f;
DWORD g_gunFeelWaitUntil = 0;
DWORD g_gunFeelWaitSince = 0;

void GunFeelStop() {
	g_gunFeelWaitUntil = 0;
	g_gunFeelTailAt = 0;
	g_gunFeelTail[0] = 0;
}

static void GunFeelNoteGunfire(const char* name) {
	if (!g_optGunFeel || !name || !name[0]) return;
	const char* clean = NormalizeSoundSample(name);
	if (!clean[0] || !_strnicmp(clean, "skeeto/", 7)) return;
	if (ClassifySoundVolumeSample(clean) != SoundVolumeGroup::Gunfire) return;
	const unsigned seq = g_gunFeelNoteSeq.load(std::memory_order_relaxed);
	g_gunFeelNoteSeq.store(seq + 1, std::memory_order_release);
	strncpy(g_gunFeelNoted, clean, sizeof(g_gunFeelNoted) - 1);
	g_gunFeelNoted[sizeof(g_gunFeelNoted) - 1] = 0;
	g_gunFeelNoteAt.store(GetTickCount(), std::memory_order_relaxed);
	g_gunFeelNoteSeq.store(seq + 2, std::memory_order_release);
}

bool GunFeelCopyNoted(char* out, int cap, DWORD* atOut) {
	if (!out || cap < 2) return false;
	out[0] = 0;
	if (atOut) *atOut = 0;
	for (int attempt = 0; attempt < 2; ++attempt) {
		const unsigned a = g_gunFeelNoteSeq.load(std::memory_order_acquire);
		if (a & 1u) continue;
		const DWORD at = g_gunFeelNoteAt.load(std::memory_order_relaxed);
		strncpy(out, g_gunFeelNoted, cap - 1);
		out[cap - 1] = 0;
		const unsigned b = g_gunFeelNoteSeq.load(std::memory_order_acquire);
		if (a == b && out[0] && at) {
			if (atOut) *atOut = at;
			return true;
		}
	}
	return false;
}

// edi at S_StartSound entry is the channel params. +0x0C is CSfxTable*, +0x28 is volume.
extern "C" void __cdecl SkeetoScaleSoundStartVolume(void* params) {
	if (!params) return;
	if (!SoundVolumesWanted() && !IdleFlashMuteActive() && !SafeMusicHookWanted()
		&& !g_optGunFeel && !CfThrowVoiceHooksWanted()) return;
	__try {
		void* sfx = *(void**)((uint8_t*)params + 0x0C);
		char name[0x104];
		if (!SfxObjectName(sfx, name, (int)sizeof(name))) return;
		float* volume = (float*)((uint8_t*)params + 0x28);
		if (g_optGunFeel) GunFeelNoteGunfire(name);
		if (SafeMusicReplaceStockSample(name)) {
			*volume = 0.f;
			return;
		}
		if (IdleFlashMuteActive() && IsFlashlightSample(name)) {
			*volume = 0.f;
			return;
		}
		// StartSoundParams x86: source +0x04, flags +0x30, speaker +0x3C.
		const auto* start = static_cast<const uint8_t*>(params);
		if (CfThrowVoiceHooksWanted() && *volume > 0.f && CfThrowVoiceMuteVanilla(
			*reinterpret_cast<const int*>(start + 0x04),
			*reinterpret_cast<const int*>(start + 0x3C),
			name, *reinterpret_cast<const int*>(start + 0x30))) {
			*volume = 0.f;
			return;
		}
		if (SoundVolumesWanted())
			*volume = ScaleClassifiedSoundVolume(name, *volume);
	} __except (EXCEPTION_EXECUTE_HANDLER) {
	}
}

static void __fastcall Hooked_EngineSoundEmitLevel(void* ecx, void* edx, void* filter,
	int entIndex, int channel, const char* sample, float volume, float soundLevel,
	int flags, int pitch, const float* origin, const float* direction,
	void* origins, bool updatePositions, float soundTime, int speakerEntity) {
	(void)edx;
	CfMeleeObserve(entIndex, sample, flags);
	const bool internal = g_engineSoundInternalHooked.load(std::memory_order_acquire);
	const float vol = internal ? volume : ScaleEmitSoundVolume(channel, sample, volume);
	if (vol <= 0.f && IdleFlashMuteActive() && IsFlashlightSample(sample))
		return;
	if (g_origEngineSoundEmitLevel && (void*)g_origEngineSoundEmitLevel != (void*)&Hooked_EngineSoundEmitLevel) {
		char replacement[96];
		float outVolume = vol;
		const bool replaced = !internal && CfThrowVoiceReplacement(entIndex, speakerEntity, sample, flags, replacement, outVolume);
		g_origEngineSoundEmitLevel(ecx, filter, entIndex, channel, replaced ? replacement : sample,
			outVolume, soundLevel, flags, pitch,
			origin, direction, origins, updatePositions, soundTime, speakerEntity);
	}
}

static void __fastcall Hooked_EngineSoundEmitAtten(void* ecx, void* edx, void* filter,
	int entIndex, int channel, const char* sample, float volume, float attenuation,
	int flags, int pitch, const float* origin, const float* direction,
	void* origins, bool updatePositions, float soundTime, int speakerEntity) {
	(void)edx;
	CfMeleeObserve(entIndex, sample, flags);
	const bool internal = g_engineSoundInternalHooked.load(std::memory_order_acquire);
	const float vol = internal ? volume : ScaleEmitSoundVolume(channel, sample, volume);
	if (vol <= 0.f && IdleFlashMuteActive() && IsFlashlightSample(sample))
		return;
	if (g_origEngineSoundEmitAtten && (void*)g_origEngineSoundEmitAtten != (void*)&Hooked_EngineSoundEmitAtten) {
		char replacement[96];
		float outVolume = vol;
		const bool replaced = !internal && CfThrowVoiceReplacement(entIndex, speakerEntity, sample, flags, replacement, outVolume);
		g_origEngineSoundEmitAtten(ecx, filter, entIndex, channel, replaced ? replacement : sample,
			outVolume, attenuation, flags, pitch,
			origin, direction, origins, updatePositions, soundTime, speakerEntity);
	}
}

static void __fastcall Hooked_EngineSoundEmitInternal(void* ecx, void* edx, void* filter,
	int entIndex, int channel, const char* sample, float volume, float soundLevel,
	int flags, int pitch, const float* origin, const float* direction,
	void* origins, bool updatePositions, float soundTime, int speakerEntity) {
	(void)edx;
	CfMeleeObserve(entIndex, sample, flags);
	const float vol = ScaleEmitSoundVolume(channel, sample, volume);
	if (vol <= 0.f && IdleFlashMuteActive() && IsFlashlightSample(sample))
		return;
	EngineSoundEmitFn original = g_origEngineSoundEmitInternal;
	if (original && (void*)original != (void*)&Hooked_EngineSoundEmitInternal) {
		char replacement[96];
		float outVolume = vol;
		const bool replaced = CfThrowVoiceReplacement(entIndex, speakerEntity, sample, flags, replacement, outVolume);
		original(ecx, filter, entIndex, channel, replaced ? replacement : sample,
			outVolume, soundLevel, flags, pitch,
			origin, direction, origins, updatePositions, soundTime, speakerEntity);
	}
}

void UninstallGunfireVolumeHook() {
	if (!g_engineSoundHooked || SoundVolumesWanted() || CfThrowVoiceHooksWanted() || g_optClientIdleFlashlight)
		return;
	if (!g_engineSound || !g_paintTid || GetCurrentThreadId() != g_paintTid)
		return;
	void** vt = *(void***)g_engineSound;
	if (!vt) return;
	// Only restore slots that still point at us. Another hook installed later stays.
	if (vt[kVmtEngineSoundEmitLevel] == (void*)&Hooked_EngineSoundEmitLevel
		&& g_origEngineSoundEmitLevel)
		VtProtectWrite(&vt[kVmtEngineSoundEmitLevel], (void*)g_origEngineSoundEmitLevel, nullptr);
	if (vt[kVmtEngineSoundEmitAtten] == (void*)&Hooked_EngineSoundEmitAtten
		&& g_origEngineSoundEmitAtten)
		VtProtectWrite(&vt[kVmtEngineSoundEmitAtten], (void*)g_origEngineSoundEmitAtten, nullptr);
	g_engineSoundHooked = false;
}

void InstallGunfireVolumeHook() {
	// This VMT hook is the conservative fallback for engine builds where the
	// validated EmitSoundInternal signature is unavailable.
	if (g_engineSoundInternalHooked.load(std::memory_order_acquire)) return;
	UninstallGunfireVolumeHook();
	if (!g_engineSoundHooked && !SoundVolumesWanted() && !CfThrowVoiceHooksWanted() && !g_optClientIdleFlashlight)
		return;
	if (g_engineSoundHooked)
		return;
	// Hook installation is not frame-critical. If the interface/vtable is not
	// ready yet, retry at a bounded cadence instead of repeating interface and
	// executable-page validation (and potentially logging) on every Paint.
	static DWORD s_retryAt = 0;
	const DWORD now = GetTickCount();
	if (s_retryAt && (LONG)(now - s_retryAt) < 0)
		return;
	auto retryLater = [&]() { s_retryAt = now + 1000u; };
	if (!g_engineSound || !g_paintTid || GetCurrentThreadId() != g_paintTid) {
		retryLater();
		return;
	}
	void** vt = *(void***)g_engineSound;
	if (!vt) {
		retryLater();
		return;
	}
	void* levelPrev = nullptr;
	void* attenPrev = nullptr;
	if (vt[kVmtEngineSoundEmitLevel] == (void*)&Hooked_EngineSoundEmitLevel) {
		g_engineSoundHooked = true;
		s_retryAt = 0;
		return;
	}
	if (!IsExec(vt[kVmtEngineSoundEmitLevel]) || !IsExec(vt[kVmtEngineSoundEmitAtten])) {
		Log("gunfire volume hook skipped: invalid EmitSound vtable level=%p atten=%p",
			vt[kVmtEngineSoundEmitLevel], vt[kVmtEngineSoundEmitAtten]);
		retryLater();
		return;
	}
	if (!VtProtectWrite(&vt[kVmtEngineSoundEmitLevel], (void*)&Hooked_EngineSoundEmitLevel, &levelPrev)) {
		retryLater();
		return;
	}
	if (!VtProtectWrite(&vt[kVmtEngineSoundEmitAtten], (void*)&Hooked_EngineSoundEmitAtten, &attenPrev)) {
		VtProtectWrite(&vt[kVmtEngineSoundEmitLevel], levelPrev, nullptr);
		retryLater();
		return;
	}
	if (!levelPrev || !attenPrev || levelPrev == (void*)&Hooked_EngineSoundEmitLevel
		|| attenPrev == (void*)&Hooked_EngineSoundEmitAtten) {
		Log("gunfire volume hook skipped: invalid original level=%p atten=%p", levelPrev, attenPrev);
		VtProtectWrite(&vt[kVmtEngineSoundEmitLevel], levelPrev, nullptr);
		VtProtectWrite(&vt[kVmtEngineSoundEmitAtten], attenPrev, nullptr);
		retryLater();
		return;
	}
	g_origEngineSoundEmitLevel = (EngineSoundEmitFn)levelPrev;
	g_origEngineSoundEmitAtten = (EngineSoundEmitFn)attenPrev;
	g_engineSoundHooked = true;
	s_retryAt = 0;
	Log("engine sound fallback hook installed: EmitSound VMT[%d,%d] volumeMix=%d idleFlashMute=%d",
		kVmtEngineSoundEmitLevel, kVmtEngineSoundEmitAtten, SoundVolumesWanted() ? 1 : 0,
		g_optClientIdleFlashlight ? 1 : 0);
}

// IN_KeyEvent owns binding suppression only. Hook VMT[19] once from Paint;
// unhandled events chain to Original. No SaveSettings or ClientCmd here.
// Menu UI still uses Paint GetAsyncKeyState for physical keys.
using InKeyEventFn = int(__fastcall*)(void*, void*, int, int, const char*);
static InKeyEventFn g_origInKeyEvent = nullptr;
static void* g_hookInKeyEvent = nullptr;
static bool g_inKeyEventHooked = false;
static constexpr int kVmtInKeyEvent = 19;

static bool MenuEatsButtonCode(int keynum) {
	// Only menu-relevant keys. Never WASD.
	if(g_menuPage==kMenuPagePluginPage && keynum==28)return true; // R refresh owns this key only on the plugin page.
	if (keynum >= 1 && keynum <= 10) return true;   // KEY_0 .. KEY_9
	if (keynum >= 37 && keynum <= 46) return true;  // KEY_PAD_0 .. KEY_PAD_9
	if (keynum == 49 || keynum == 50) return true;  // pad minus / plus
	if (keynum == 62 || keynum == 63) return true;  // KEY_MINUS / KEY_EQUAL
	if (keynum == 70) return true;                  // KEY_ESCAPE
	if (keynum == 53 && g_optForceMenuBind) return true; // KEY_LBRACKET `[`
	if (keynum >= 88 && keynum <= 91) return true;  // arrows (page / HUD nudge)
	return false;
}

static bool MenuOwnsKeyEvent(int keynum, int eventcode) {
	// Source filters duplicate downs before IN_KeyEvent, and an engine
	// binding that handled down keeps its release (slot1, +commands, ...).
	// Classify each new down afresh and remember only menu-owned releases.
	static bool ownedPresses[92]{}; // KEY_RIGHT is 91.
	if ((unsigned)keynum >= _countof(ownedPresses)) return false;
	bool& owned = ownedPresses[keynum];
	if (eventcode == 0) {
		const bool wasOwned = owned;
		owned = false;
		return wasOwned;
	}
	if (eventcode != 1) return false;

	bool wants = false;
	if (g_menuVisible && !g_menuParked) {
		wants = MenuEatsButtonCode(keynum);
		if (g_menuPage == kMenuPageFeedbackPicker) {
			switch (keynum - 11 + 'A') { // KEY_A = 11
			case 'C': case 'F': case 'V': wants = true; break;
			}
		}
	}
	if (!wants && skeeto_nav::Editing())
		wants = (keynum >= 88 && keynum <= 91)
			|| (!skeeto_nav::WorldHudEditing() && (keynum == 12 || keynum == 29));
	if (!wants && skeeto_nav::RadarEditing())
		wants = (keynum >= 88 && keynum <= 91)
			|| keynum == 49 || keynum == 50 || keynum == 62 || keynum == 63
			|| keynum == 64 || keynum == 70 || keynum == 67 || keynum == 28;
	owned = wants;
	return wants;
}

static int __fastcall Hooked_InKeyEvent(void* ecx, void* edx, int eventcode, int keynum,
	const char* pszCurrentBinding) {
	if (MenuOwnsKeyEvent(keynum, eventcode)) return 0;
	if (eventcode == 1 && !g_optForceMenuBind && keynum == 53 && pszCurrentBinding
		&& _stricmp(pszCurrentBinding, "skeeto_menu") == 0)
		g_menuBracketPendingAt.store(GetTickCount(), std::memory_order_release);
	if (g_origInKeyEvent && (void*)g_origInKeyEvent != g_hookInKeyEvent) {
		const int result = g_origInKeyEvent(ecx, edx, eventcode, keynum, pszCurrentBinding);
		// 挑战模式 F 键（ButtonCode 16）按下、菜单未开、能量槽已满时请求能量爆发。
		// 复刻旧版 Hooked_InKeyEvent；g_cfBoostArmed 已含 mode=2/能量满/存活/在队等全部条件。
		if (result && keynum == 16 && eventcode == 1 && !g_menuVisible
			&& g_cfBoostArmed.load(std::memory_order_acquire))
			g_cfBoostRequest.store(true, std::memory_order_release);
		return result;
	}
	// No valid orig: do not return 0 (that eats every key). Pass through.
	return 1;
}

void InstallMenuKeyEatOnce() {
	if (g_inKeyEventHooked) return;
	if (!g_paintTid || GetCurrentThreadId() != g_paintTid) return;
	// A rejected vtable write retries at 1 Hz. Interface-not-ready still returns
	// immediately so the first available client object is hooked on that Paint.
	static DWORD retryAt = 0;
	if (retryAt && (LONG)(GetTickCount() - retryAt) < 0) return;
	void* bc = g_baseClient ? g_baseClient : GetIface("client.dll", "VClient016");
	if (!bc) return;
	g_baseClient = bc;
	void** vt = *(void***)bc;
	if (!vt) return;
	if (!g_hookInKeyEvent)
		g_hookInKeyEvent = (void*)&Hooked_InKeyEvent;
	if (vt[kVmtInKeyEvent] == g_hookInKeyEvent) {
		g_inKeyEventHooked = true;
		return;
	}
	void* prev = nullptr;
	if (!VtProtectWrite(&vt[kVmtInKeyEvent], g_hookInKeyEvent, &prev)) {
		if (!retryAt) Log("IN_KeyEvent hook deferred: vtable protection failed");
		retryAt = GetTickCount() + 1000u;
		return;
	}
	retryAt = 0;
	if (!prev || prev == g_hookInKeyEvent || !IsExec(prev)) {
		g_origInKeyEvent = nullptr;
		g_inKeyEventHooked = true;
		Log("IN_KeyEvent skip orig=%p — unhandled keys return 1", prev);
		return;
	}
	g_origInKeyEvent = (InKeyEventFn)prev;
	g_inKeyEventHooked = true;
	Log("IN_KeyEvent chained once orig=%p", prev);
}

// Do NOT hook LevelShutdown (exit dialog). Catalog is loaded once on the game thread
// (Paint / first Ensure). LevelInit only registers particle *names* via
// PrecacheParticleSystem (same as Necola) — FindParticleSystem is not enough.
// Overlay / VTF: no warmup; r_screenoverlay at combat time is enough.

void UninstallSoundVolumeInternalHook() {
	if (!g_engineSoundInternalHooked.load(std::memory_order_acquire)) return;
	if (SoundVolumesWanted() || CfThrowVoiceHooksWanted() || g_optClientIdleFlashlight) return;
	if (!g_paintTid || GetCurrentThreadId() != g_paintTid) return;
	if (g_soundVolumeInternalRetryAt && (LONG)(GetTickCount() - g_soundVolumeInternalRetryAt) < 0) return;
	auto* target = g_soundVolumeInternalTarget;
	auto* tramp = (uint8_t*)g_origEngineSoundEmitInternal;
	uint8_t patch[9]{0xE9};
	const int32_t rel = (int32_t)((intptr_t)&Hooked_EngineSoundEmitInternal - (intptr_t)(target + 5));
	memcpy(patch + 1, &rel, sizeof(rel)); memset(patch + 5, 0x90, 4);
	if (memcmp(target, patch, sizeof(patch))) {
		g_soundVolumeInternalFailed = true;
		Log("sound volume internal hook lost entry ownership; foreign patch preserved");
		return;
	}
	DWORD old = 0, tmp = 0;
	if (!VirtualProtect(target, 9, PAGE_EXECUTE_READWRITE, &old)) {
		if (!g_soundVolumeInternalRetryAt) Log("sound volume internal hook restore deferred: target protection failed");
		g_soundVolumeInternalRetryAt = GetTickCount() + 1000u;
		return;
	}
	memcpy(target, tramp, 9);
	FlushInstructionCache(GetCurrentProcess(), target, 9);
	VirtualProtect(target, 9, old, &tmp);
	// Keep this single process-lifetime trampoline for in-flight calls and re-enable.
	g_engineSoundInternalHooked.store(false, std::memory_order_release);
	g_soundVolumeInternalRetryAt = 0;
}

void InstallSoundVolumeInternalHook() {
	// Paint owns install/restore. Resolve once; retain one trampoline per target.
	// Successful toggles do not scan or allocate. Transient failures retry at 1 Hz.
	if (g_soundVolumeInternalFailed) return;
	if (!g_paintTid || GetCurrentThreadId() != g_paintTid) return;
	if (g_engineSoundInternalHooked.load(std::memory_order_acquire)) {
		UninstallSoundVolumeInternalHook();
		return;
	}
	if (!(SoundVolumesWanted() || CfThrowVoiceHooksWanted() || g_optClientIdleFlashlight)) return;
	if (g_soundVolumeInternalRetryAt && (LONG)(GetTickCount() - g_soundVolumeInternalRetryAt) < 0) return;
	auto* target = g_soundVolumeInternalTarget;
	if (!target) {
		uintptr_t hits[2]{};
		const int count = CountPat("engine.dll", "55 8B EC 81 EC ? ? ? ? 6A 00", hits, 2);
		if (count != 1 || !hits[0]) {
			g_soundVolumeInternalFailed = true;
			Log("sound volume internal hook unavailable: signature matches=%d", count);
			return;
		}
		target = g_soundVolumeInternalTarget = (uint8_t*)hits[0];
	}
	static constexpr int kPatchBytes = 9;
	auto* tramp = (uint8_t*)g_origEngineSoundEmitInternal;
	if (!PtrCommitted(target) || target[0] != 0x55 || target[1] != 0x8B
		|| target[2] != 0xEC || target[3] != 0x81 || target[4] != 0xEC
		|| target[9] != 0x6A || target[10] != 0x00
		|| (tramp && memcmp(target, tramp, kPatchBytes))) {
		g_soundVolumeInternalFailed = true;
		Log("sound volume internal hook unavailable: original entry changed at %p", target);
		return;
	}
	const intptr_t hookRel = (intptr_t)&Hooked_EngineSoundEmitInternal - (intptr_t)(target + 5);
	const int32_t hookRel32 = (int32_t)hookRel;
	if (!tramp) {
		tramp = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
		if (!tramp) {
			if (!g_soundVolumeInternalRetryAt) Log("sound volume internal hook deferred: trampoline allocation failed");
			g_soundVolumeInternalRetryAt = GetTickCount() + 1000u;
			return;
		}
		memcpy(tramp, target, kPatchBytes);
		tramp[kPatchBytes] = 0xE9;
		const intptr_t backRel = (intptr_t)(target + kPatchBytes) - (intptr_t)(tramp + kPatchBytes + 5);
		const int32_t backRel32 = (int32_t)backRel;
		if ((intptr_t)backRel32 != backRel || (intptr_t)hookRel32 != hookRel) {
			VirtualFree(tramp, 0, MEM_RELEASE);
			g_soundVolumeInternalFailed = true;
			Log("sound volume internal hook unavailable: detour out of range");
			return;
		}
		memcpy(tramp + kPatchBytes + 1, &backRel32, sizeof(backRel32));
		FlushInstructionCache(GetCurrentProcess(), tramp, kPatchBytes + 5);
		g_origEngineSoundEmitInternal = (EngineSoundEmitFn)tramp;
	}
	uint8_t patch[kPatchBytes]{0xE9};
	memcpy(patch + 1, &hookRel32, sizeof(hookRel32));
	memset(patch + 5, 0x90, kPatchBytes - 5);
	DWORD old = 0, tmp = 0;
	if (!VirtualProtect(target, kPatchBytes, PAGE_EXECUTE_READWRITE, &old)) {
		if (!g_soundVolumeInternalRetryAt) Log("sound volume internal hook deferred: target protection failed");
		g_soundVolumeInternalRetryAt = GetTickCount() + 1000u;
		return;
	}
	// Publish before the jump; the VMT fallback must not scale the same call twice.
	g_engineSoundInternalHooked.store(true, std::memory_order_release);
	memcpy(target, patch, sizeof(patch));
	FlushInstructionCache(GetCurrentProcess(), target, sizeof(patch));
	VirtualProtect(target, kPatchBytes, old, &tmp);
	g_soundVolumeInternalRetryAt = 0;
	Log("sound volume internal hook installed: engine=%p trampoline=%p", target, tramp);
}

// Server voices, infected, witch, tank and chainsaw loops never enter EmitSound.
// They do enter this function, which already has the sample name's CSfxTable in edi.
// Client EmitSound also arrives here, so that hook must not scale again.
extern "C" void __declspec(naked) SkeetoHookedSoundStart() {
	__asm {
		pushad
		push edi
		call SkeetoScaleSoundStartVolume
		add esp, 4
		popad
		mov eax, dword ptr [g_soundStartTrampoline]
		jmp eax
	}
}

void UninstallSoundStartVolumeHook() {
	if (!g_soundStartHooked.load(std::memory_order_acquire)) return;
	if (SoundVolumesWanted() || g_optGunFeel || SafeMusicHookWanted()
		|| CfThrowVoiceHooksWanted()) return;
	if (!g_paintTid || GetCurrentThreadId() != g_paintTid) return;
	if (g_soundStartRetryAt && (LONG)(GetTickCount() - g_soundStartRetryAt) < 0) return;
	auto* target = g_soundStartTarget;
	auto* tramp = (uint8_t*)g_soundStartTrampoline;
	uint8_t patch[9]{0xE9};
	const int32_t rel = (int32_t)((intptr_t)&SkeetoHookedSoundStart - (intptr_t)(target + 5));
	memcpy(patch + 1, &rel, sizeof(rel)); memset(patch + 5, 0x90, 4);
	if (memcmp(target, patch, sizeof(patch))) {
		g_soundStartFailed = true;
		Log("sound start volume hook lost entry ownership; foreign patch preserved");
		return;
	}
	DWORD old = 0, tmp = 0;
	if (!VirtualProtect(target, 9, PAGE_EXECUTE_READWRITE, &old)) {
		if (!g_soundStartRetryAt) Log("sound start volume hook restore deferred: target protection failed");
		g_soundStartRetryAt = GetTickCount() + 1000u;
		return;
	}
	memcpy(target, tramp, 9);
	FlushInstructionCache(GetCurrentProcess(), target, 9);
	VirtualProtect(target, 9, old, &tmp);
	// Keep this single process-lifetime trampoline for in-flight calls and re-enable.
	g_soundStartHooked.store(false, std::memory_order_release);
	g_soundStartRetryAt = 0;
}

void InstallSoundStartVolumeHook() {
	// Paint owns install/restore. Resolve once; retain one trampoline per target.
	// Successful toggles do not scan or allocate. Transient failures retry at 1 Hz.
	if (g_soundStartFailed) return;
	if (!g_paintTid || GetCurrentThreadId() != g_paintTid) return;
	if (g_soundStartHooked.load(std::memory_order_acquire)) {
		UninstallSoundStartVolumeHook();
		return;
	}
	if (!(SoundVolumesWanted() || g_optGunFeel || SafeMusicHookWanted()
		|| CfThrowVoiceHooksWanted())) return;
	if (g_soundStartRetryAt && (LONG)(GetTickCount() - g_soundStartRetryAt) < 0) return;
	auto* target = g_soundStartTarget;
	if (!target) {
		uintptr_t hits[2]{};
		const int count = CountPat("engine.dll", "55 8B EC 81 EC 10 03 00 00 A1 ? ? ? ? 33 C5 89 45 FC 8B 0D ? ? ? ? 85 C9 0F 84 ? ? ? ? 8B 01 8B 50 04 FF D2 84 C0 0F 84 ? ? ? ? 8B 4F 44", hits, 2);
		if (count != 1 || !hits[0]) {
			g_soundStartFailed = true;
			Log("sound start volume hook unavailable: signature matches=%d", count);
			return;
		}
		target = g_soundStartTarget = (uint8_t*)hits[0];
	}
	static constexpr int kPatchBytes = 9;
	auto* tramp = (uint8_t*)g_soundStartTrampoline;
	if (!PtrCommitted(target) || target[0] != 0x55 || target[1] != 0x8B
		|| target[2] != 0xEC || target[3] != 0x81 || target[4] != 0xEC
		|| target[5] != 0x10 || target[6] != 0x03 || target[7] != 0x00 || target[8] != 0x00
		|| target[0x30] != 0x8B || target[0x31] != 0x4F || target[0x32] != 0x44
		|| (tramp && memcmp(target, tramp, kPatchBytes))) {
		g_soundStartFailed = true;
		Log("sound start volume hook unavailable: original entry changed at %p", target);
		return;
	}
	const intptr_t hookRel = (intptr_t)&SkeetoHookedSoundStart - (intptr_t)(target + 5);
	const int32_t hookRel32 = (int32_t)hookRel;
	if (!tramp) {
		tramp = (uint8_t*)VirtualAlloc(nullptr, 32, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
		if (!tramp) {
			if (!g_soundStartRetryAt) Log("sound start volume hook deferred: trampoline allocation failed");
			g_soundStartRetryAt = GetTickCount() + 1000u;
			return;
		}
		memcpy(tramp, target, kPatchBytes);
		tramp[kPatchBytes] = 0xE9;
		const intptr_t backRel = (intptr_t)(target + kPatchBytes) - (intptr_t)(tramp + kPatchBytes + 5);
		const int32_t backRel32 = (int32_t)backRel;
		if ((intptr_t)backRel32 != backRel || (intptr_t)hookRel32 != hookRel) {
			VirtualFree(tramp, 0, MEM_RELEASE);
			g_soundStartFailed = true;
			Log("sound start volume hook unavailable: detour out of range");
			return;
		}
		memcpy(tramp + kPatchBytes + 1, &backRel32, sizeof(backRel32));
		FlushInstructionCache(GetCurrentProcess(), tramp, kPatchBytes + 5);
		g_soundStartTrampoline = tramp;
	}
	uint8_t patch[kPatchBytes]{0xE9};
	memcpy(patch + 1, &hookRel32, sizeof(hookRel32));
	memset(patch + 5, 0x90, kPatchBytes - 5);
	DWORD old = 0, tmp = 0;
	if (!VirtualProtect(target, kPatchBytes, PAGE_EXECUTE_READWRITE, &old)) {
		if (!g_soundStartRetryAt) Log("sound start volume hook deferred: target protection failed");
		g_soundStartRetryAt = GetTickCount() + 1000u;
		return;
	}
	// Publish before the jump; the VMT fallback must not scale the same call twice.
	g_soundStartHooked.store(true, std::memory_order_release);
	memcpy(target, patch, sizeof(patch));
	FlushInstructionCache(GetCurrentProcess(), target, sizeof(patch));
	VirtualProtect(target, kPatchBytes, old, &tmp);
	g_soundStartRetryAt = 0;
	Log("sound start volume hook installed: engine=%p trampoline=%p", target, tramp);
}
