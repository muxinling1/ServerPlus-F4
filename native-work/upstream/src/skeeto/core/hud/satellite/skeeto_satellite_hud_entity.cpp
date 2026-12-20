#include "hud/satellite/skeeto_satellite_hud_entity.h"
#include "bus/helpers/skeeto_memread.h"
#include "bus/helpers/skeeto_engine_helpers.h"
#include "bus/skeeto_host.h"

int TankTargetHudTargetIndex(int rawHandle) {
	const int index = EntIndexFromHandle(rawHandle);
	return index > 0 && index <= 64 ? index : 0;
}

bool TankTargetHudReadInt(void* ent, int offset, int* out) {
	if (!out || !EntReadable(ent) || offset < 0 || offset > 0x4000) return false;
	int* field = (int*)((uint8_t*)ent + offset);
	if (!PtrCommitted(field)) return false;
	*out = *field;
	return true;
}

bool TankTargetHudReadByte(void* ent, int offset, uint8_t* out) {
	if (!out || !EntReadable(ent) || offset < 0 || offset > 0x4000) return false;
	uint8_t* field = (uint8_t*)ent + offset;
	if (!PtrCommitted(field)) return false;
	*out = *field;
	return true;
}

void TankTargetHudClampOffsets(bool absolute, int* x, int* y) {
	if (!x || !y) return;
	if (absolute) {
		if (*x < 0) *x = 0;
		if (*x > 7680) *x = 7680;
		if (*y < 0) *y = 0;
		if (*y > 4320) *y = 4320;
		return;
	}
	if (*x < -400) *x = -400;
	if (*x > 600) *x = 600;
	if (*y < -400) *y = -400;
	if (*y > 600) *y = 600;
}