#pragma once
#include <cstdint>
namespace skcfmelee {
inline bool equal(const char* a,const char* b){
 for(;;++a,++b){unsigned char c=*a,d=*b;if(c==92)c='/';if(d==92)d='/';if(c>='A'&&c<='Z')c+=32;if(d>='A'&&d<='Z')d+=32;if(c!=d)return false;if(!c)return true;}
}
inline bool flesh(const char* sample){
 static constexpr const char* names[]={
 "axe.impactflesh",
 "bat.impactflesh",
 "cricketbat.impactflesh",
 "crowbar.impactflesh",
 "golfclub.impactflesh",
 "guitar.impactflesh",
 "katana.impactflesh",
 "knife.impactflesh",
 "machete.impactflesh",
 "pan.impactflesh",
 "pitchfork.impactflesh",
 "shovel.impactflesh",
 "tonfa.impactflesh",
 "weapons/axe/axe_impact_flesh1.wav",
 "weapons/axe/axe_impact_flesh2.wav",
 "weapons/axe/axe_impact_flesh3.wav",
 "weapons/axe/melee_axe_01.wav",
 "weapons/axe/melee_axe_02.wav",
 "weapons/axe/melee_axe_03.wav",
 "weapons/bat/melee_cricket_bat_01.wav",
 "weapons/bat/melee_cricket_bat_02.wav",
 "weapons/bat/melee_cricket_bat_03.wav",
 "weapons/cricketbat/melee_cricket_bat_01.wav",
 "weapons/cricketbat/melee_cricket_bat_02.wav",
 "weapons/cricketbat/melee_cricket_bat_03.wav",
 "weapons/crowbar/crowbar_impact_flesh1.wav",
 "weapons/crowbar/crowbar_impact_flesh2.wav",
 "weapons/golf_club/wpn_golf_club_melee_01.wav",
 "weapons/golf_club/wpn_golf_club_melee_02.wav",
 "weapons/guitar/melee_guitar_01.wav",
 "weapons/guitar/melee_guitar_02.wav",
 "weapons/guitar/melee_guitar_03.wav",
 "weapons/guitar/melee_guitar_04.wav",
 "weapons/guitar/melee_guitar_05.wav",
 "weapons/guitar/melee_guitar_07.wav",
 "weapons/guitar/melee_guitar_08.wav",
 "weapons/guitar/melee_guitar_10.wav",
 "weapons/guitar/melee_guitar_11.wav",
 "weapons/guitar/melee_guitar_12.wav",
 "weapons/guitar/melee_guitar_13.wav",
 "weapons/guitar/melee_guitar_14.wav",
 "weapons/katana/melee_katana_01.wav",
 "weapons/katana/melee_katana_02.wav",
 "weapons/katana/melee_katana_03.wav",
 "weapons/knife/melee_knife_01.wav",
 "weapons/knife/melee_knife_02.wav",
 "weapons/machete/machete_impact_flesh1.wav",
 "weapons/machete/machete_impact_flesh2.wav",
 "weapons/pan/melee_frying_pan_01.wav",
 "weapons/pan/melee_frying_pan_02.wav",
 "weapons/pan/melee_frying_pan_03.wav",
 "weapons/pan/melee_frying_pan_04.wav",
 "weapons/pitchfork/pitchfork_impact_flesh1.wav",
 "weapons/pitchfork/pitchfork_impact_flesh2.wav",
 "weapons/pitchfork/pitchfork_impact_flesh3.wav",
 "weapons/pitchfork/pitchfork_impact_flesh4.wav",
 "weapons/shovel/shovel_impact_flesh1.wav",
 "weapons/shovel/shovel_impact_flesh2.wav",
 "weapons/shovel/shovel_impact_flesh3.wav",
 "weapons/shovel/shovel_impact_flesh4.wav",
 "weapons/tonfa/melee_tonfa_01.wav",
 "weapons/tonfa/melee_tonfa_02.wav",
};
 for(const char* name:names)if(equal(sample,name))return true;return false;
}
inline bool owned(int source,int local,int weapon,int flags){
 return local>0 && weapon>0 && !(flags&7) && (source==-1||source==local||source==weapon);
}
}
