#pragma once

// Paint-only access to the native HUD chat shared by the timer and appearance.
void* NativeHudChatFinder();
bool NativeHudChatPrintf(void* chat, void** printer);
