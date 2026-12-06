#pragma once
#include <algorithm>
#include <cmath>

// Optional local drill, not match progression. Capture eligibility is supplied
// by InsideCapture; approach identity comes from the existing route geometry.
namespace CultPracticeTrial {
enum class ERoute { None,Low,High,Crypt };
enum class EStep { Offer,Approach,Influence,Regroup,Complete,Failed,Dismissed };
struct FInput {
 bool Domination=false,Standalone=false,OfflineChoice=false,Enabled=true;
 bool Alive=true,Blocked=false,Over=false,OnGround=false,Inside=false,Contested=false;
 int Team=0,Holder=-1;
 float X=0,Y=0,Z=0,Elapsed=0,Warmup=0;
 ERoute Route=ERoute::None;
 bool Eligible() const {return Domination&&Standalone&&OfflineChoice&&Enabled&&(Team==0||Team==1);}
};
class FDrill {
 EStep Current=EStep::Offer;
 ERoute Chosen=ERoute::None;
 bool Seeded=false;
 float PreviousElapsed=0,PreviousWarmup=0,StageSeconds=0,VisibleSeconds=0;
 float StartX=0,StartY=0;
 double Last=-1,HeldSince=-1;
 void Enter(EStep Step) {Current=Step;StageSeconds=0;VisibleSeconds=0;HeldSince=-1;}
 bool Held(bool Condition,double Now,double Seconds) {
  if(!Condition) {HeldSince=-1;return false;}
  if(HeldSince<0) HeldSince=Now;
  return Now-HeldSince>=Seconds;
 }
public:
 void Reset() {*this=FDrill{};}
 EStep Step() const {return Current;}
 ERoute Route() const {return Chosen;}
 bool Active() const {return Current>=EStep::Approach&&Current<=EStep::Regroup;}
 bool Visible() const {return Current!=EStep::Dismissed&&VisibleSeconds<(Active()?10000.f:Current==EStep::Offer?12.f:6.f);}
 void Observe(const FInput& I,double Now,bool Toggle) {
  if(!I.Eligible()||!std::isfinite(Now)) {Reset();return;}
  if(Seeded&&(I.Elapsed+1<PreviousElapsed||I.Warmup>PreviousWarmup+1)) Reset();
  const double Gap=Seeded?Now-Last:0;
  if(Gap<0) Reset();
  if(Gap>3&&Active()) Enter(EStep::Failed); // no progress across a missed observation
  const float Dt=Seeded?float(std::clamp(Gap,0.0,.25)):0;
  Seeded=true;Last=Now;PreviousElapsed=I.Elapsed;PreviousWarmup=I.Warmup;
  if(I.Over) {Enter(EStep::Dismissed);return;}
  if(!I.Alive) {if(Active()) Enter(EStep::Failed);HeldSince=-1;return;}
  if(I.Blocked||I.Warmup>0) {HeldSince=-1;return;}
  if(Toggle) {
   if(Active()) {Enter(EStep::Dismissed);return;}
   if(Current!=EStep::Dismissed) {
    Chosen=ERoute::None;StartX=I.X;StartY=I.Y;Enter(EStep::Approach);return;
   }
  }
  VisibleSeconds+=Dt;
  if(!Active()) return;
  StageSeconds+=Dt;
  if(StageSeconds>90) {Enter(EStep::Failed);return;}
  const float HomeX=I.X*(I.Team?1.f:-1.f);
  if(Current==EStep::Approach) {
   const float Walked=(I.X-StartX)*(I.X-StartX)+(I.Y-StartY)*(I.Y-StartY);
   if(Held(I.OnGround&&HomeX>=0&&I.Route!=ERoute::None&&Walked>=400*400,Now,.35)) {
    Chosen=I.Route;Enter(EStep::Influence);
   }
  } else if(Current==EStep::Influence) {
   // Presence must actually hold or stop scoring at a valid capture height.
   if(Held(I.Inside&&(I.Contested||I.Holder==I.Team),Now,.75)) Enter(EStep::Regroup);
  } else if(Current==EStep::Regroup) {
   // Existing own-side low firing-perch ramp, either mirrored flank. No new
   // goal actor, teleport, ally command or claim that nearby allies are safe.
   const float DX=HomeX-9000,DY=std::abs(I.Y)-5000;
   if(Held(!I.Inside&&I.OnGround&&std::abs(I.Z)<150&&DX*DX+DY*DY<=1800*1800,Now,.65)) Enter(EStep::Complete);
  }
 }
};
}
