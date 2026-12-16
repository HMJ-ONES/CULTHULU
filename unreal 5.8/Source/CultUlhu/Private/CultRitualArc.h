#pragma once
#include <algorithm>
#include <cmath>

// Local presentation only. No score/timer authority or replicated event queue.
namespace CultRitual {
// Mirror the host tick between snapshots. The frame that finishes warmup
// never also advances play. The server alone decides overtime and victory.
inline void AdvanceGuest(float Dt,bool Ready,bool Over,float& Warmup,float& Elapsed,float& Notice) {
 if(!Ready||!std::isfinite(Dt)||Dt<=0) return;
 Notice=std::max(0.f,Notice-Dt);
 if(Over) return;
 if(Warmup>0) Warmup=std::max(0.f,Warmup-Dt);
 else Elapsed+=Dt;
}

inline float Banked(float Score) {
 return std::isfinite(Score)&&Score>0?std::floor(Score):0.f;
}

// Fractional hold time can decide a match even with equal whole points.
inline int FractionalLead(float Ally,float Enemy) {
 if(Banked(Ally)!=Banked(Enemy)) return 0;
 return Ally>Enemy?1:Ally<Enemy?-1:0;
}

enum class EBeat { None,Intro,Contested,SuddenDeath,Result };
struct FTruth {
 bool Domination=false,Ready=false,Contested=false,Overtime=false,Over=false;
 float Elapsed=0,Warmup=0;
};
class FArc {
 bool Seeded=false,IntroSeen=false,OvertimeSeen=false,ResultSeen=false,PressureSeen=false;
 FTruth Previous;
 double Last=-1,Began=0,Until=0,PressureSince=-1,NextPressure=0;
 EBeat Current=EBeat::None;
 void Start(EBeat Beat,double Now,double Seconds) { Current=Beat;Began=Now;Until=Now+Seconds; }
public:
 void Reset() { *this=FArc{}; }
 void Observe(const FTruth& T,double Now) {
  if(!T.Domination||!T.Ready||!std::isfinite(Now)) { Reset();return; }
  const bool NewRound=Seeded&&(T.Elapsed+1.f<Previous.Elapsed||
   T.Warmup>Previous.Warmup+1.f||(Previous.Over&&!T.Over));
  if(NewRound) Reset();
  // First/reconnected snapshots establish a baseline; never replay active or
  // completed battles. A still-fresh pre-match warmup may introduce the rite.
  if(!Seeded||Now<Last||Now-Last>3.0) {
   Reset();Seeded=true;Previous=T;Last=Now;
   OvertimeSeen=T.Overtime;ResultSeen=T.Over;PressureSeen=T.Contested;
   // Existing matches open with five seconds of warmup. A snapshot arriving
   // after its first second must not restart an already-expired introduction.
   if(T.Warmup>=4.f&&T.Elapsed<=.25f&&!T.Over&&!T.Overtime) {
    IntroSeen=true;Start(EBeat::Intro,Now,2.8);
   } else IntroSeen=T.Warmup<=0;
   return;
  }
  Last=Now;
  if(Now>=Until) Current=EBeat::None;
  if(T.Over) {
   if(!ResultSeen) { ResultSeen=true;Start(EBeat::Result,Now,2.8); }
  } else if(T.Overtime) {
   if(!OvertimeSeen) { OvertimeSeen=true;Start(EBeat::SuddenDeath,Now,3.2); }
   // Pressure cannot overwrite or follow the sudden-death call.
   PressureSeen=T.Contested;PressureSince=-1;
  } else if(T.Warmup<=0) {
   if(!IntroSeen&&Previous.Warmup>0) { IntroSeen=true;Start(EBeat::Intro,Now,2.8); }
   if(T.Contested) {
    if(!Previous.Contested) { PressureSince=Now;PressureSeen=false; }
    if(!PressureSeen&&PressureSince>=0&&Now-PressureSince>=.65) {
     // Consume a suppressed edge too; a held contest cannot queue a delayed
     // stinger for the moment the anti-oscillation cooldown expires.
     PressureSeen=true;
     if(Now>=NextPressure) {
      NextPressure=Now+12;
      if(Current==EBeat::None||Current==EBeat::Intro) Start(EBeat::Contested,Now,1.4);
     }
    }
   } else {
    PressureSince=-1;PressureSeen=false;
    if(Current==EBeat::Contested) Current=EBeat::None;
   }
  }
  Previous=T;
 }
 EBeat Beat(double Now) const { return Now>=Began&&Now<Until?Current:EBeat::None; }
 float Opacity(double Now) const {
  if(Beat(Now)==EBeat::None) return 0;
  // Gentle entry/exit only, no oscillation, full-screen flash or shake.
  return float(std::clamp(std::min((Now-Began)/.18,(Until-Now)/.35),0.0,1.0));
 }
};
}
