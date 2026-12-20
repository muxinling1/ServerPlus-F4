#include "bus/commands/skeeto_skcmd_decls.h"
#include "settings/skeeto_settings_save_schedule.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "clientux/system/skeeto_hold_to_fire.h"
#include "view/skeeto_viewmodel_runtime.h"
#include <cstdio>
#include <cstring>

int CmdArgC(const int* cmd);
const char* CmdArg(const int* cmd, int i);
void ConEcho(const char* s);
void MenuMarkDirty();
void ViewModelConsoleMirror(int* cmd);
extern bool g_optClientHoldSemiFire;
extern bool g_optClientHoldSemiAac;
extern int g_holdSemiRate;

void SkCmd_HoldSemi(int* cmd) {
	const char* arg=CmdArg(cmd,1);
	if (CmdArgC(cmd)>2 || (arg[0] && strcmp(arg,"0") && strcmp(arg,"1") && _stricmp(arg,"status"))) {
		ConEcho("[Skeeto] skeeto_hold_semiauto 0|1|status"); return;
	}
	if (!strcmp(arg,"0") || !strcmp(arg,"1")) {
		g_optClientHoldSemiFire=arg[0]=='1';
		RequestDeferredSettingsSave(GetTickCount()+400u); MenuMarkDirty();
	}
	char line[256];
	snprintf(line,sizeof(line),"[Skeeto hold semi] enabled=%d aac=%d rate_step=%d press_ms=%u-%u release_ms=%u pulses=%u failures=%u",
		g_optClientHoldSemiFire?1:0,g_optClientHoldSemiAac?1:0,g_holdSemiRate+1,
		(unsigned)HoldSemiCycleBaseMs(),(unsigned)(HoldSemiCycleBaseMs()+HoldSemiCycleSpanMs()),
		(unsigned)HoldSemiReleaseMs(),HoldSemiClickCount(),HoldSemiClickFailCount());
	ConEcho(line);
}
void SkCmd_ViewModelMirror(int* cmd) { ViewModelConsoleMirror(cmd); }
