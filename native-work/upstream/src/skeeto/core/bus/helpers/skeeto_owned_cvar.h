#pragma once

constexpr int kSkeetoOwnedConVarCapacity = 22;

// The bootstrap prepares executable addresses only. The console registry and
// values are touched on the game/Paint thread.
void PrepareSkeetoOwnedConVarABI();
bool SkeetoOwnedConVarsReady();
void* RegisterSkeetoOwnedIntConVar(const char* name, const char* help,
	int initial, const char* defaultText, int lo, int hi);
bool SkeetoOwnedConVarSetInt(void* var, int value);
