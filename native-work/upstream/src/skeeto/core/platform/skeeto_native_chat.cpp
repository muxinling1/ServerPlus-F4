#include "platform/skeeto_native_chat.h"

#include "bus/skeeto_host.h"
#include "bus/helpers/skeeto_memread.h"

#include <cstring>

// Paint thread, once per process. Current client.dll resolves CHudChat by
// pushing its element name, -1, then the HUD lookup. Printf is cdecl slot 22.
void* NativeHudChatFinder() {
	static void* found = nullptr;
	static bool tried = false;
	if (tried) return found;
	tried = true;
	HMODULE module = GetModuleHandleA("client.dll");
	if (!module) return nullptr;
	auto dos = (IMAGE_DOS_HEADER*)module;
	auto nt = (IMAGE_NT_HEADERS*)((uint8_t*)module + dos->e_lfanew);
	const size_t imageSize = nt->OptionalHeader.SizeOfImage;
	auto* image = (uint8_t*)module;
	const size_t codeAt = nt->OptionalHeader.BaseOfCode;
	const size_t codeSize = nt->OptionalHeader.SizeOfCode;
	if (codeAt >= imageSize || codeSize > imageSize - codeAt) return nullptr;
	auto* code = image + codeAt;
	const char element[] = "CHudChat";
	for (size_t i = 0; i + 23 <= codeSize; ++i) {
		if (code[i] != 0x68 || code[i + 5] != 0x6A || code[i + 6] != 0xFF || code[i + 7] != 0xE8) continue;
		if (code[i + 12] != 0x83 || code[i + 13] != 0xC4 || code[i + 14] != 0x04) continue;
		if (code[i + 15] != 0x8B || code[i + 16] != 0xC8 || code[i + 17] != 0xE8 || code[i + 22] != 0xC3) continue;
		const uint8_t* pushed = nullptr;
		memcpy(&pushed, code + i + 1, 4);
		char got[sizeof(element)]{};
		if (!skmem::Copy(got, pushed, sizeof(got)) || memcmp(got, element, sizeof(element))) continue;
		found = code + i;
		break;
	}
	return found;
}
bool NativeHudChatPrintf(void* object, void** outFn) {
	void* vt = nullptr;
	if (!object || !skmem::Copy(&vt, object, sizeof(vt)) || !vt) return false;
	void* col = nullptr;
	if (!skmem::Copy(&col, static_cast<uint8_t*>(vt) - sizeof(void*), sizeof(col)) || !col) return false;
	struct Loc { uint32_t sig, offset, cd; void* type; };
	Loc loc{};
	if (!skmem::Copy(&loc, col, sizeof(loc)) || loc.sig || loc.offset || !loc.type) return false;
	char typeName[16]{};
	if (!skmem::Copy(typeName, static_cast<uint8_t*>(loc.type) + 8, sizeof(typeName))
		|| memcmp(typeName, ".?AVCHudChat@@", 14)) return false;
	void* fn = nullptr;
	if (!skmem::Copy(&fn, static_cast<uint8_t*>(vt) + 22 * sizeof(void*), sizeof(fn)) || !fn || !IsExec(fn)) return false;
	uint8_t body[8]{};
	static const uint8_t kPrintfPrefix[]{0x55,0x8B,0xEC,0xB8,0x04,0x10,0x00,0x00};
	if (!skmem::Copy(body, fn, sizeof(body)) || memcmp(body, kPrintfPrefix, sizeof(body))) return false;
	*outFn = fn;
	return true;
}
