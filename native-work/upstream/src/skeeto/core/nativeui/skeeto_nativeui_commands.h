#pragma once

void NativeUiCommand(int* cmd, int target);
void SkCmd_ChatUi(int* cmd);
void SkCmd_ConsoleUi(int* cmd);
bool WorldNamesParseInt(const char* text, int lo, int hi, int* out);
