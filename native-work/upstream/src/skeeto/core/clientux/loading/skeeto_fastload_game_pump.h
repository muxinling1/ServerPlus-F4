#pragma once

namespace skload {
enum class Status { Off, Ready, Unsupported, Conflict, PatchFailed };
}

// Read-only status for the menu; called on the game/Paint thread.
skload::Status FastLoadAttachStatus();
skload::Status FastLoadDisplayStatus();
bool FastLoadLocalTransitionActive();

void FastLoadGamePump();
// Keep phase calls at the original positions around the native callbacks.
void FastLoadBeforeServerLevelInit(bool background,const char* map,const char* entities,const char* folder);
void FastLoadAfterServerLevelInit(bool loaded, bool background);
void FastLoadBeforeServerLevelShutdown();
void FastLoadAfterServerLevelShutdown();
void FastLoadOnClientLevelInit(const char* mapName);
void FastLoadOnMapTransition();
bool FastLoadHoldsFrozenPreview();

enum class FastLoadProbeRequest { Reset, Report };
void FastLoadSetCommand(int mask);
bool FastLoadOptionCommand(const char* name, const char* action);
void FastLoadRequestProbe(FastLoadProbeRequest request, bool pumpIfOwner);
