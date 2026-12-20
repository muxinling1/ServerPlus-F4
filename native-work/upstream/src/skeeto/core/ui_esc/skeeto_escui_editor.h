#pragma once

enum class EscUiSetupAction { Enabled,Accent,Backdrop,TitleFont,BodyFont,Edit,Show,Native,Remember,Clear };

struct EscUiAppearance {
    int accent;
    int backdrop;
    int titlePx;
    int bodyPx;
};

bool EscUiEnabled();
void EscUiLoadEnabled(bool enabled);
void EscUiSetServerMax(int maxPlayers);
EscUiAppearance EscUiSetupAppearance();
void EscUiApplySetup(EscUiSetupAction action);
const wchar_t* EscUiAccentLabel(int preset);
const wchar_t* EscUiStatusText();
const wchar_t* EscUiConfigDirectory();

void EscUiConfigStartupLoad(const wchar_t* root);
void EscUiWorkerPump();
void EscUiBeforePaint(int mode);
void EscUiAfterPaint(int mode);
bool EscUiWantsMapInfo();

void SkCmd_EscMenuUi(int* cmd);
void SkCmd_EscMenuNative(int* cmd);
void SkCmd_EscMenuHome(int* cmd);
void SkCmd_EscMenuEdit(int* cmd);
