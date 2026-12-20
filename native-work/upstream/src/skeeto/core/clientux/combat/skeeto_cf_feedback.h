#pragma once
// CF 生化/挑战击杀反馈 · 零依赖状态机（移植自旧 2.2.23-1 skeeto_cf_feedback.h）。
// 仅依赖 <cstdint>/<cmath>，不引用任何引擎或菜单符号；Paint 线程持有并驱动。
#include <cstdint>
#include <cmath>
namespace skcfhud {
inline float clamp(float t){return t<0?0:t>1?1:t;}
inline float smooth(float t){t=clamp(t);return t*t*(3-2*t);}
inline float bioProgress(float t){float e=t*.29f;return clamp(e<.12f?.6f*e/.12f:e<.19f?.6f:.6f+.4f*(e-.19f)/.10f);}
inline float blueProgress(float t){return 1.f-std::pow(1.f-clamp(t),1.25f);}
struct Star {bool active=false;std::uint32_t at=0;int duration=0,lane=0,units=0;};
struct Bank {int key=-1,total=0;std::uint32_t used=0;bool dead=false;};
struct Arrival {std::uint32_t at=0;int total=0,bank=0;};
// 一条独立的千伤徽章轨道：普感与每个特感类型各一条，伤害/等级/触发时刻/音效各自独立。
// level/total 为累计基数（特感死亡清零，下一只重新算）；showLevel 为屏幕上正在显示的徽章，
// 独立保留，播完 1.4s 自然消失，避免击杀瞬间徽章被立刻抹掉。
struct BadgeTrack {int showLevel=0;std::uint32_t at=0;bool sound=false;};
struct State {
 int mode=0,scope=0,charge=0,displayed=0,displayBank=0,oldUnits=0,lane=0;
 float shown=0;std::uint32_t frame=0,nextEnergy=0,recordAt=0,killUntil=0,boostAt=0,defenseAt=0;
 bool boosting=false;int tankDamage=0;
 // 防化服“满血首次掉血”检测的上一帧快照：实体索引、上帧血量、上帧最大血量。
 int defEnt=-1,defPrevHp=-1,defPrevMax=-1;
 Star stars[24]{};Bank banks[128]{};Arrival arrivals[64]{};BadgeTrack badges[9]{};int head=0,count=0;
 bool accepts(bool special)const{return scope==0||(scope==1&&!special)||(scope==2&&special);}
 void reset(int m,int s){*this=State{};mode=m;scope=s;}
 int bank(int key,std::uint32_t now){
  int empty=-1,oldest=0;
  for(int i=0;i<128;++i){if(banks[i].key==key){banks[i].used=now;return i;}if(banks[i].key<0)empty=i;if(banks[i].used<banks[oldest].used)oldest=i;}
  int i=empty>=0?empty:oldest;banks[i]={key,0,now};return i;
 }
 void hit(std::uint32_t now,int key,int damage,int orbs,bool special,bool burn,bool host,int duration,int cat){
  if(!mode||!accepts(special)||damage<=0||key<0||cat<0||cat>8)return;
  const int index=bank(key,now),before=banks[index].total;
  if(banks[index].dead)return;
  banks[index].total=before>2000000000-damage?2000000000:before+damage;
  int after=banks[index].total;
  if(mode==1){
   Arrival a{now+std::uint32_t(duration),after,key};
   if(count){const auto last=arrivals[(head+count-1)%64].at;if(std::int32_t(a.at-last)<0)a.at=last;}
   duration=int(std::uint32_t(a.at-now));
   if(count<64){arrivals[(head+count)%64]=a;++count;}else arrivals[(head+63)%64]=a;
   BadgeTrack& bt=badges[cat];
   const int newLevel=after/1000;
   if(newLevel>before/1000){bt.showLevel=newLevel;bt.at=a.at;bt.sound=true;}
  }else if(!boosting){
   int credit=host?(!nextEnergy||std::int32_t(now-nextEnergy)>=0?1:0):(after/100-before/100);
   if(host&&credit)nextEnergy=now+500;
   charge+=credit;if(charge>40)charge=40;
  }
  if(mode==2&&burn)return;
  int active=0;for(const auto& star:stars)if(star.active&&std::uint32_t(now-star.at)<std::uint32_t(star.duration))++active;
  int cap=mode==1?5:16;
  if(mode==1){
   // 黄色星点(圆圈)只在右侧新增 100/500图标时生成，与新图标一一对应；
   // 整千(k%10==0)归 nano 徽章，不生成普通黄色星点。
   for(int k=before/100+1;k<=after/100&&active<cap;++k){
    int units=k%10;if(units==0)continue;
    for(auto& star:stars){
     if(star.active&&std::uint32_t(now-star.at)<std::uint32_t(star.duration))continue;
     star={true,now,duration,lane++%16,units};++active;break;
    }
   }
  }else{
   if(orbs>cap-active)orbs=cap-active;int added=0;
   for(auto& star:stars)if(!star.active||std::uint32_t(now-star.at)>=std::uint32_t(star.duration)){
    if(added>=orbs)break;star={true,now,duration,lane++%16,(after%1000)/100};++added;
   }
  }
 }
 void killed(std::uint32_t now){killUntil=now+1410;}
 // 特感死亡：清零该类型的累计基数与已触发等级，下一只同类特感从 0 重新累计、重新出 1KILL；
 // 保留 showLevel/at 让当前徽章播完。普感不调用，保持持续累计。
 void specialDeath(int key,std::uint32_t now){
  if(key<=0)return;
  // Synthetic boss tracks are reusable when no entity ID was available.
  if(key==1500000000||key==1500000001){reuseTarget(key);return;}
  banks[bank(key,now)].dead=true;
 }
 void reuseTarget(int key){for(auto& b:banks)if(b.key==key){b=Bank{};return;}}
 // 防化服提示：仅当本帧存活、上一帧处于满血(defPrevHp>=defPrevMax)、最大血量未变、
 // 且本帧血量下降(hp<defPrevHp)、同一玩家实体时触发一次。复刻原软件 FullHealthDamage；
 // 死亡/掉线会清空快照，复活重新满血后再次受伤可再次触发。
 void defensePoll(std::uint32_t now,int ent,int hp,int maxhp,bool alive){
  if(!alive||maxhp<=0||hp<0){defEnt=-1;defPrevHp=-1;defPrevMax=-1;return;}
  if(ent==defEnt&&defPrevHp>=0&&defPrevMax==maxhp&&defPrevHp>=defPrevMax&&hp<defPrevHp)defenseAt=now;
  defEnt=ent;defPrevHp=hp;defPrevMax=maxhp;
 }
 bool boost(std::uint32_t now){if(mode!=2||charge<40||boosting)return false;boosting=true;boostAt=now;charge=0;return true;}
 void advance(std::uint32_t now){
  float dt=frame?float(std::uint32_t(now-frame))*.001f:0;frame=now;if(dt>.1f)dt=.1f;
  for(auto& s:stars)if(s.active&&std::uint32_t(now-s.at)>=std::uint32_t(s.duration))s.active=false;
  while(count&&std::int32_t(now-arrivals[head].at)>=0){auto a=arrivals[head];head=(head+1)%64;--count;
   oldUnits=displayed/100%10;if(a.bank!=displayBank)oldUnits=0;
   if(displayed/100!=a.total/100||a.bank!=displayBank)recordAt=a.at;
   displayed=a.total;displayBank=a.bank;
  }
  if(boosting){float t=float(std::uint32_t(now-boostAt))/15000.f;if(t>=1){boosting=false;shown=0;}else shown=40*(1-t);}
  else shown+=(float(charge)-shown)*(1-std::exp(-dt*12.f));
  // 仅当徽章尚未开始显示(now<at)时，才因击杀窗口推迟，让竞技连杀图标优先；
  // 已经在显示的徽章不再打断，否则频繁击杀会把 at 反复推到未来，造成同一徽章重复弹出。
  for(BadgeTrack& bt:badges)
   if(bt.at&&std::int32_t(killUntil-bt.at)>0&&std::int32_t(now-bt.at)<0)bt.at=killUntil;
 }
};
}
