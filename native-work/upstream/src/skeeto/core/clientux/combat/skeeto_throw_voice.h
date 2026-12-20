#pragma once
// Only unique vanilla throwable callouts. Shared battlecrytank lines also warn
// about Tanks and must not be blanket-muted with the rest of survivor speech.
namespace skthrowvoice {
constexpr char Lower(char c) { return c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c == '\\' ? '/' : c; }
constexpr bool Prefix(const char* p, const char* value) {
	while (*value) { if (Lower(*p) != *value) return false; ++p; ++value; }
	return true;
}
enum class Callout { None, Grenade, Bile };
constexpr Callout Classify(const char* sample) {
	if (!sample || !Prefix(sample, "player/survivor/voice/")) return Callout::None;
	const char* p = sample + 22;
	while (*p && Lower(*p) != '/') ++p;
	if (!*p) return Callout::None;
	++p;
	Callout kind = Callout::Grenade;
	if (Prefix(p, "grenade")) p += 7;
	else if (Prefix(p, "boomerjar")) { p += 9; kind = Callout::Bile; }
	else return Callout::None;
	if (*p < '0' || *p > '9') return Callout::None;
	while (*p >= '0' && *p <= '9') ++p;
	return Prefix(p, ".wav") && !p[4] ? kind : Callout::None;
}

struct Evidence {
	int kind = 0;
	unsigned at = 0;
	bool consumed = false;
	bool activeEmitted = false;
	void note(int next, unsigned now) {
		if (kind && static_cast<int>(now - at) < 0) return;
		if (next == kind && now - at <= 650u) return; // prediction + recv confirmation
		kind = next; at = now; consumed = false; activeEmitted = false;
	}
	int candidate(const char* sample, int emitter, int local, int speaker, int flags, unsigned now) const {
		// Do not rewrite volume/pitch updates, stops, relays or anonymous sources.
		constexpr int control = 1 | 2 | 4 | 8 | 32 | 64 | 512;
		if (local <= 0 || emitter != local || (speaker > 0 && speaker != local) || (flags & control))
			return 0;
		if (kind < 1 || kind > 3 || consumed || now - at > 650u) return 0;
		const auto cue = Classify(sample);
		if ((cue == Callout::Bile && kind == 3) || (cue == Callout::Grenade && (kind == 1 || kind == 2)))
			return kind;
		return 0;
	}
};
}
