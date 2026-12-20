#pragma once
// Source SDK / Necola CvarsB.h FCVAR bits — shared by bus and ClientUx satellites.

enum : int {
	kFCvarDevOnly = (1 << 1),
	kFCvarHidden = (1 << 4),
	kFCvarArchive = (1 << 7),
	kFCvarGameDll = (1 << 2),
	kFCvarClientDll = (1 << 3),
	kFCvarReplicated = (1 << 13),
	kFCvarCheat = (1 << 14),
	kFCvarClientCmdCanExecute = (1 << 30),
};
