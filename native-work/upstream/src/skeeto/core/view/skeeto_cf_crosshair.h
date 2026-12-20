#pragma once
#include <cmath>
#include <cstdint>
// Visual response only; no weapon accuracy or server state is changed.
namespace skcfhair {
struct Motion {
 std::uint32_t last=0;int weapon=0,clip=-1;float kick=0,gap=0;
 bool shotgun=false,melee=false;int classifiedWeapon=0;
 void update(std::uint32_t now,int handle,int ammo,float speed) {
  const float dt=last?float(std::uint32_t(now-last)>100?100:std::uint32_t(now-last))*.001f:0.f;
  last=now;kick*=std::exp(-dt*10.f);
  if(handle==weapon && clip>=0 && ammo>=0 && ammo<clip) kick+=float(clip-ammo)*2.5f;
  if(kick>8.f)kick=8.f;
  weapon=handle;clip=ammo;
  if(!std::isfinite(speed)||speed<0)speed=0;
  if(speed>260)speed=260;
  const float target=kick+speed*(5.f/260.f);
  gap+=(target-gap)*(1.f-std::exp(-dt*18.f));
 }
};
inline float baseGap(float base,bool shotgun,float shotgunExtra) {
 return base+(shotgun?shotgunExtra:0.f);
}
struct HitVisual {float alpha=0,scale=1;};
inline HitVisual hitVisual(std::uint32_t now,std::uint32_t lastHit,std::uint32_t started,int hold) {
 if(!lastHit||!started)return {};
 const auto age=std::uint32_t(now-started),tail=std::uint32_t(now-lastHit);
 if(tail>=std::uint32_t(hold+80))return {};
 float enter=age<40?float(age)/40.f:1.f;enter=enter*enter*(3.f-2.f*enter);
 const float leave=tail>std::uint32_t(hold)?1.f-float(tail-hold)/80.f:1.f;
 float t=tail<140?float(tail)/140.f:1.f;
 // Explicit visual calibration. These times are not claimed as recovered CF constants.
 return {enter<leave?enter:leave,1.f+.7f*(1.f-t)*(1.f-t)*(1.f-t)};
}
struct HitTimeline {
 std::uint32_t seen=0,start=0;
 HitVisual sample(std::uint32_t now,std::uint32_t lastHit,int hold) {
  if(!lastHit){seen=start=0;return {};}
  if(lastHit!=seen){
   if(!seen||!start||std::uint32_t(lastHit-seen)>std::uint32_t(hold+80))start=lastHit;
   seen=lastHit;
  }
  return hitVisual(now,lastHit,start,hold);
 }
};
inline float hitFade(std::uint32_t now,std::uint32_t stamp,int hold) {
 if(!stamp)return 0;
 const auto age=std::uint32_t(now-stamp);
 if(age<=std::uint32_t(hold))return 1;
 return age<std::uint32_t(hold+80)?1.f-float(age-hold)/80.f:0.f;
}
}
