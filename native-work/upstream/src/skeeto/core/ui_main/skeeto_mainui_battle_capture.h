#pragma once

void MainUiHubCaptureLive(int result);
// Game-event dispatch order: before Chapter Stats processes the event, and
// after its old-chapter freeze on round_start/game_newmap, respectively.
void MainUiBattleOnEventBeforeChapterStats(const char* eventName);
void MainUiBattleOnChapterStart();
