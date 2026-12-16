#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
namespace CultTwinAcidPolicy {
inline constexpr float PoolSeconds=3.f;
inline constexpr float JetSeconds=4.5f;
inline float Remaining(float end,float now,float duration) {
 if(!std::isfinite(end)||!std::isfinite(now)||!std::isfinite(duration)||duration<=0) return 0;
 return std::clamp((end-now)/duration,0.f,1.f);
}
inline constexpr float SpitWindup=.30f;
inline bool TakeSpit(bool& pending,float now,float deadline) {
 if(!pending||now<deadline) return false;
 pending=false;
 return true;
}
// A fast squeeze and slower recovery. Negative ages and late snapshots stay quiet.
inline float VentPulse(float age,float peak,float end) {
 if(!(age>0&&age<end&&peak>0&&peak<end)) return 0;
 const float t=age<peak?age/peak:(end-age)/(end-peak);
 return t*t*(3-2*t);
}
inline bool Overlap(float Distance,float Height) {return Distance<520&&std::abs(Height)<55;}
inline bool Spend(int& Charges) {if(Charges!=6)return false;Charges=0;return true;}
inline bool Claim(int& Charges) {if(Charges>=6)return false;++Charges;return true;}
inline float Dose(float Previous,float Now,float Begin,float End,float Rate) {
 return std::max(0.f,std::min(Now,End)-std::max(Previous,Begin))*Rate;
}
// Phase deadlines, consumed even on misses. Only a continuously sampled
// current contact can receive a crossed deadline; never catch up old hits.
inline bool Pulse(float Now,float Begin,float End,float Period,std::uint32_t Target,
                  int& Seen,float& Last,std::uint32_t& PreviousTarget) {
 const int Slot=std::max(0,int(std::floor((std::min(Now,End)-Begin+.0001f)/Period)));
 const bool Hit=Slot==Seen+1&&Target!=0&&PreviousTarget==Target&&
  Now>=Last&&Now-Last<=.25f&&Now<=End+.25f;
 Seen=std::max(Seen,Slot);Last=Now;PreviousTarget=Target;
 return Hit;
}
}
