#pragma once

struct DamageEventRecord;

enum { kDamageEventQueueMax = 64 };

void EnqueueDamageEvent(void* ev, bool siDeath = false);
// The caller chooses whether a completed chapter may settle during this drain.
bool DamageEventQueuePending();
void DrainDamageEventQueue(bool allowChapterSettle);
void EnqueueListenDamageEvent(void* ev, bool infected);
void EnqueueListenBossSpawn(void* ev, bool tank);
bool ListenDamageEventsPending();
void DrainListenDamageEvents();
bool ListenDamageWanted();
enum class ListenDamageSource { Common, Witch, Special, Tank };
bool ListenDamageSourceAvailable(ListenDamageSource source);
