#include "bus/skeeto_client_runtime.h"

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID lpReserved) {
	return ClientRuntimeDllMain(hModule, reason, lpReserved);
}
