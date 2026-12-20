#pragma once
// Source CONTENTS_* + Skeeto Paint-thread TraceRay/TraceResult POD ABI.
// Shared by client_runtime and feature satellites that call IEngineTrace locally.

enum : unsigned {
	kContentsSolid = 0x1,
	kContentsWindow = 0x2,
	kContentsMoveable = 0x4000,
	kContentsMonster = 0x2000000,
	kContentsDebris = 0x4000000,
	kContentsHitbox = 0x40000000,
	kMaskShot = kContentsSolid | kContentsMoveable | kContentsMonster
		| kContentsWindow | kContentsDebris | kContentsHitbox,
};

struct alignas(16) TraceVec3A {
	float x, y, z, w;
};

struct TraceRayPod {
	TraceVec3A start;
	TraceVec3A delta;
	TraceVec3A startOffset;
	TraceVec3A extents;
	const void* worldAxisTransform;
	bool isRay;
	bool isSwept;
};

struct TraceResultPod {
	float startpos[3];
	float endpos[3];
	float planeNormal[3];
	float planeDist;
	unsigned char planeType;
	unsigned char planeSignbits;
	unsigned char planePad[2];
	float fraction;
	int contents;
	unsigned short dispFlags;
	bool allsolid;
	bool startsolid;
	float fractionleftsolid;
	const char* surfaceName;
	short surfaceProps;
	unsigned short surfaceFlags;
	int hitgroup;
	short physicsbone;
	unsigned short worldSurfaceIndex;
	void* ent;
	int hitbox;
};
static_assert(sizeof(TraceResultPod) == 84, "navigation trace prefix must match Skeeto's trace ABI");
