#pragma once

void GameEventsHandle(void* ev);

void GameEventsEnsureListeners();
void GameEventsSyncListenDamage();
bool GameEventsListening();
