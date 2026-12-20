#include "platform/skeeto_source_keys.h"

#include <cstring>

namespace {

struct KeyName {
	const char* name;
	WORD code;
};

constexpr const char* kPrintableKeys[] = {
	"0", "1", "2", "3", "4", "5", "6", "7", "8", "9",
	"A", "B", "C", "D", "E", "F", "G", "H", "I", "J",
	"K", "L", "M", "N", "O", "P", "Q", "R", "S", "T",
	"U", "V", "W", "X", "Y", "Z"
};

// Reverse lookup uses this order for aliases, including KP_ENTER before ENTER.
constexpr KeyName kNamedKeys[] = {
	{ "KP_INS", VK_NUMPAD0 },
	{ "KP_END", VK_NUMPAD1 },
	{ "KP_DOWNARROW", VK_NUMPAD2 },
	{ "KP_PGDN", VK_NUMPAD3 },
	{ "KP_LEFTARROW", VK_NUMPAD4 },
	{ "KP_5", VK_NUMPAD5 },
	{ "KP_RIGHTARROW", VK_NUMPAD6 },
	{ "KP_HOME", VK_NUMPAD7 },
	{ "KP_UPARROW", VK_NUMPAD8 },
	{ "KP_PGUP", VK_NUMPAD9 },
	{ "KP_SLASH", VK_DIVIDE },
	{ "KP_MULTIPLY", VK_MULTIPLY },
	{ "KP_MINUS", VK_SUBTRACT },
	{ "KP_PLUS", VK_ADD },
	{ "KP_ENTER", VK_RETURN },
	{ "KP_DEL", VK_DECIMAL },
	{ "LBRACKET", VK_OEM_4 },
	{ "RBRACKET", VK_OEM_6 },
	{ "SEMICOLON", VK_OEM_1 },
	{ "APOSTROPHE", VK_OEM_7 },
	{ "BACKQUOTE", VK_OEM_3 },
	{ "COMMA", VK_OEM_COMMA },
	{ "PERIOD", VK_OEM_PERIOD },
	{ "SLASH", VK_OEM_2 },
	{ "BACKSLASH", VK_OEM_5 },
	{ "MINUS", VK_OEM_MINUS },
	{ "EQUAL", VK_OEM_PLUS },
	{ "ENTER", VK_RETURN },
	{ "SPACE", VK_SPACE },
	{ "BACKSPACE", VK_BACK },
	{ "TAB", VK_TAB },
	{ "CAPSLOCK", VK_CAPITAL },
	{ "ESCAPE", VK_ESCAPE },
	{ "INS", VK_INSERT },
	{ "DEL", VK_DELETE },
	{ "HOME", VK_HOME },
	{ "END", VK_END },
	{ "PGUP", VK_PRIOR },
	{ "PGDN", VK_NEXT },
	{ "PAUSE", VK_PAUSE },
	{ "LSHIFT", VK_LSHIFT },
	{ "RSHIFT", VK_RSHIFT },
	{ "LALT", VK_LMENU },
	{ "RALT", VK_RMENU },
	{ "LCTRL", VK_LCONTROL },
	{ "RCTRL", VK_RCONTROL },
	{ "UPARROW", VK_UP },
	{ "LEFTARROW", VK_LEFT },
	{ "DOWNARROW", VK_DOWN },
	{ "RIGHTARROW", VK_RIGHT },
	{ "F1", VK_F1 },
	{ "F2", VK_F2 },
	{ "F3", VK_F3 },
	{ "F4", VK_F4 },
	{ "F5", VK_F5 },
	{ "F6", VK_F6 },
	{ "F7", VK_F7 },
	{ "F8", VK_F8 },
	{ "F9", VK_F9 },
	{ "F10", VK_F10 },
	{ "F11", VK_F11 },
	{ "F12", VK_F12 },
};

constexpr KeyName kReadOnlyAliases[] = {
	{ "SHIFT", VK_SHIFT },
	{ "CTRL", VK_CONTROL },
	{ "ALT", VK_MENU },
};

} // namespace

WORD SourceBindingVirtualKey(const char* name) {
	if (!name || !name[0]) return 0;
	if (!name[1]) {
		const SHORT mapped = VkKeyScanA(name[0]);
		return mapped == -1 ? 0 : static_cast<WORD>(mapped & 0xff);
	}
	for (const auto& key : kNamedKeys)
		if (!_stricmp(name, key.name)) return key.code;
	for (const auto& key : kReadOnlyAliases)
		if (!_stricmp(name, key.name)) return key.code;
	return 0;
}

const char* SourceBindingKeyName(int virtualKey) {
	if (!virtualKey) return nullptr;
	for (const char* name : kPrintableKeys)
		if (SourceBindingVirtualKey(name) == virtualKey) return name;
	for (const auto& key : kNamedKeys)
		if (key.code == virtualKey) return key.name;
	return nullptr;
}
