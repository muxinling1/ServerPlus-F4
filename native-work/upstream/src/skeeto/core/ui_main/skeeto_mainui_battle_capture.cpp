#include "ui_main/skeeto_mainui_battle_capture.h"

#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"
#include "chapstats/skeeto_chapstats_model.h"
#include "chapstats/skeeto_chapstats_roster.h"
#include "chapstats/skeeto_chapstats_score_config.h"
#include "ui_main/skeeto_mainui_paint_state.h"
#include "ui_main/skeeto_mainui_shell_state.h"
#include "chapstats/skeeto_chapstats_events_host.h"
#include "hud/satellite/skeeto_hud.h"
#include "settings/skeeto_chapstats_settings.h"
#include "settings/skeeto_navigation_settings.h"
#include "shared/skeeto_runtime.h"
#include "ui_main/skeeto_mainui_services.h"
#include "skeeto_version.generated.h"

#include <cstring>

void MainUiBattleOnEventBeforeChapterStats(const char* eventName) {
	if (g_optMainMenuUi && g_optMainUiBattleArchive && g_chapStatsSettings.enabled
		&& (!strcmp(eventName, "map_transition") || !strcmp(eventName, "finale_win")
			|| !strcmp(eventName, "finale_vehicle_leaving")))
		g_mainUiBattlePending = true;
	// The session can exit before the next Paint; capture the rescue chapter on
	// the game thread here, before Chapter Stats handles the finale event.
	if (g_mainUiBattlePending && g_chapStatsSettings.enabled
		&& (!strcmp(eventName, "finale_win") || !strcmp(eventName, "finale_vehicle_leaving"))) {
		ChapStatsRefreshPlayers();
		MainUiHubCaptureLive(0);
		if (g_mainUiBattleCaptured) g_mainUiBattlePending = false;
	}
	if (!strcmp(eventName, "mission_lost"))
		g_mainUiBattlePending = false;
}

void MainUiBattleOnChapterStart() {
	g_mainUiBattlePending = false;
	if (g_optMainMenuUi && g_optMainUiBattleArchive && g_chapStatsSettings.enabled) {
		g_mainUiBattleStart = GetTickCount();
		g_mainUiBattleCaptured = false;
	}
}

void MainUiHubCaptureLive(int result) {
 if(result!=0)return;
 if(!g_optMainUiBattleArchive || !g_optMainMenuUi || !g_chapStatsSettings.enabled || !SkeetoFeaturesOn() || g_mainUiBattleCaptured)return;
 if(g_localUserId<=0)return;
 const ChapStatsSet& liveRecords = ChapStatsLiveRecords();
 const ChapStatsRec* own=nullptr;for(int i=0;i<liveRecords.n && i<kCsRecMax;++i)if(liveRecords.rec[i].userid==g_localUserId&&!liveRecords.rec[i].bot){own=&liveRecords.rec[i];break;}
 if(!own)return;ChapStatsRec personal=*own;
 if(own->acct)for(int i=0;i<liveRecords.n&&i<kCsRecMax;++i){const auto& r=liveRecords.rec[i];if(&r==own||r.bot||r.acct!=own->acct)continue;for(int k=0;k<kCsStatN;++k)personal.st[k]+=r.st[k];for(int k=0;k<=kCsWitch;++k)personal.hsKill[k]+=r.hsKill[k];}
 const int localUid=own->userid;own=&personal;MainUiBattleRecord row{};row.result=0;row.seconds=g_mainUiBattleStart?(int)((GetTickCount()-g_mainUiBattleStart)/1000):0;
 row.scoreEnabled=g_chapStatsSettings.score?1:0;row.score=row.scoreEnabled?ChapStatsScoreTotal(*own):0;
 row.pageMask=(g_chapStatsSettings.kills?1:0)|(g_chapStatsSettings.specialInfected?2:0)|(g_chapStatsSettings.team?4:0)|(g_chapStatsSettings.special?8:0)|(g_chapStatsSettings.damage?16:0);
	static_assert(kCsStatN<=32);row.statCount=kCsStatN;
 memcpy(row.stats,own->st,sizeof(own->st));memcpy(row.headshots,own->hsKill,sizeof(own->hsKill));
	const auto& score = ChapStatsScoreWeights();
	const int weights[]={score.ci,score.smoker,score.boomer,score.hunter,score.spitter,score.jockey,score.charger,score.tank,score.witch,score.hsMul,score.pinned,score.incap,score.death,score.revive,score.defib,score.heal,score.rescue,score.meleeSi,score.skeet,score.meleeSkeet,score.crownMelee,score.tongueCut,score.chargerLevel,score.ffDmgMul,-1,score.tankDmgPer100,score.witchDmgPer100};
 static_assert(_countof(weights)==kCsStatN);memcpy(row.weights,weights,sizeof(weights));
 struct Key{int idx,primary,kills,local;};Key keys[kCsRecMax];int keyN=0;
 for(int i=0;i<liveRecords.n&&i<kCsRecMax;++i){const ChapStatsRec& r=liveRecords.rec[i];if(!r.survivor||!r.present)continue;
  const int kills=ChapStatsKills(r)+r.st[kCsWitch];keys[keyN++]={i,row.scoreEnabled?ChapStatsScoreTotal(r):kills,kills,r.userid==localUid&&!r.bot};}
 for(int i=1;i<keyN;++i){const Key k=keys[i];int j=i;while(j>0){const Key& o=keys[j-1];const bool better=k.primary!=o.primary?k.primary>o.primary:k.kills!=o.kills?k.kills>o.kills:(k.local&&!o.local);if(!better)break;keys[j]=keys[j-1];--j;}keys[j]=k;}
 row.mateCount=keyN<kMainUiBattleMates?keyN:kMainUiBattleMates;
 for(int m=0;m<row.mateCount;++m){const ChapStatsRec& r=liveRecords.rec[keys[m].idx];MainUiBattleMate& out=row.mates[m];
  const wchar_t* name=r.display[0]?r.display:r.name;WideCharToMultiByte(CP_UTF8,0,name,-1,out.name,sizeof(out.name),nullptr,nullptr);out.name[sizeof(out.name)-1]=0;
  out.userid=r.userid;out.bot=r.bot?1:0;out.local=(r.userid==localUid&&!r.bot)?1:0;out.score=row.scoreEnabled?keys[m].primary:0;
  memcpy(out.stats,r.st,sizeof(r.st));memcpy(out.headshots,r.hsKill,sizeof(r.hsKill));}
 if(row.mateCount&&keys[0].primary>0)row.mates[0].mvp=1;
 strncpy_s(row.map,g_elimLastMap,_TRUNCATE);strncpy_s(row.version,SKEETO_VERSION,_TRUNCATE);
 WideCharToMultiByte(CP_UTF8,0,own->name,-1,row.player,sizeof(row.player),nullptr,nullptr);
 wchar_t campaign[64]{},chapter[64]{};MapHudCopyDisplayNames(row.map,campaign,64,chapter,64);
 WideCharToMultiByte(CP_UTF8,0,campaign,-1,row.campaign,sizeof(row.campaign),nullptr,nullptr);
 WideCharToMultiByte(CP_UTF8,0,chapter,-1,row.chapter,sizeof(row.chapter),nullptr,nullptr);
 if(TryAcquireSRWLockShared(&g_mainUiServerLock)){strcpy_s(row.server,g_mainUiCurrentServer.address);strcpy_s(row.serverName,g_mainUiCurrentServer.name);ReleaseSRWLockShared(&g_mainUiServerLock);}
 if(MainUiServicesBattle(row))g_mainUiBattleCaptured=true;
}
