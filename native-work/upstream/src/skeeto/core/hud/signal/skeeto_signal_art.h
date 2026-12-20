#pragma once
#include "hud/signal/skeeto_signal_hud.h"

namespace signal_art {
// Bake one copy of each outline at the size the player will actually see.
// Only soft gradients are stretched. All dimensions below are design units.
enum Mark {
	Shade, Glow, Pulse, Clock, Cross, Biohazard, Tank, Claws, Witch, Toast, Feed, Dead,
	Chevron, Pill, Slash, Divider, Tick, Badge, Unit, SpecialText, TankText, WitchText,
	KillsText, DirectorText, BuildUp, SustainPeak, PeakFade, Relax,
	Plate, Edge, Secondary, SecondaryEdge, Item, ItemEdge, Speed, Accent,
	Bar, Stripes, Rail, Life, Buffer, Track, Dots, ArcBase, ArcFill, ArcDetail, ArcTip, Rhythm, Reticle,
	Moth, Sun, Rays, Card, CardEdge, CardTilt, CardTiltEdge, CardFan, CardFanEdge,
	OrbitDial, OrbitCharge, OrbitWing, OrbitScale, OrbitSocket, OrbitLogo, OrbitRail, OrbitFrame, OrbitHeart, OrbitMeter,
	KoiFish, KoiSurf, KoiKnot, KoiWake, KoiRail, KoiSeal, KoiWash, KoiPetal, KoiMount, KoiSash, KoiStar, Count
};
struct Size { int w, h; };
inline constexpr Size sizes[] = {
	{256,128},{128,72},{54,32},{19,19},{41,41},{35,33},{34,30},{34,33},{32,32},
	{52,48},{32,30},{26,24},{29,28},{25,28},{18,43},{13,34},{10,22},{32,19},
	{27,13},{18,16},{47,16},{56,16},
	{48,13},{80,13},{76,14},{114,14},{93,14},{51,14},
	{153,68},{153,68},{123,68},{123,68},{98,68},{98,68},{133,10},{43,7},
	{239,11},{239,11},{239,11},{280,19},{280,19},{280,19},{172,106},{30,84},{30,84},{30,84},{18,26},{36,7},{40,40},
	{168,84},{104,104},{144,144},{84,108},{84,108},{84,108},{84,108},{84,108},{84,108},
	{206,206},{206,206},{236,34},{236,34},{66,66},{76,66},{218,10},{78,62},{116,24},{36,14},
	{160,156},{312,54},{42,72},{288,32},{190,14},{86,86},{222,76},{36,20},{72,72},{120,68},{18,30}
};
static_assert(sizeof(sizes)/sizeof(Size) == Count);
constexpr Size GaugeSize(HudSuite suite) {
	return suite==HudSuite::DeadPrint ? Size{56,22} : suite==HudSuite::Orbit ? Size{46,96}
		: suite==HudSuite::Koi ? Size{34,86} : sizes[ArcBase];
}
float GaugePointerX(HudSuite suite, float v);
constexpr int Width(Mark key, bool print) {
	if (print && key>=Bar && key<=Rail) return 174;
	if (print && key>=Life && key<=Track) return 246;
	return sizes[key].w;
}
inline constexpr int heights[] = {70,55,42,38,35,30,22,20,16,13};
struct Region { int x, y, w, h; };
struct Atlas {
	int width, height, id;
	HudSuite suite = HudSuite::Signal;
	Region marks[Count];
	Region numbers[71][10];
	Region colon, dash;
};
const Atlas* Acquire(float scale, HudSuite suite, bool reticle);
}
