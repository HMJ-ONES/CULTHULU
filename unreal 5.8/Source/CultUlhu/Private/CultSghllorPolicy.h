#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
namespace CultSghllor {
constexpr float ResidueSeconds=2.2f;
inline bool Valid(float Now,float End,int Life,int CurrentLife,bool Alive) {return Alive&&Now<End&&Life==CurrentLife;}
// The last cast-length is a warning. A beam already charging can still
// consume the mark until impact. This factor never changes eligibility.
inline float MistScale(float left,float windup) {
 if(!std::isfinite(left)||left<=0) return 0;
 if(!std::isfinite(windup)||windup<=0||left>=windup) return 1;
 const float t=left/windup;
 return .35f+.65f*t*t*(3-2*t);
}
inline float Power(bool Primed) {return Primed?1.f:.85f;}
inline bool SameFighter(std::uint32_t Marked,std::uint32_t Actual) {return Marked!=0&&Marked==Actual;}
inline bool Consume(std::uint32_t Marked,std::uint32_t Actual,float Now,float& End,bool Confirmed) {
 if(!Confirmed||!SameFighter(Marked,Actual)||Now>=End)return false;
 End=0;return true;
}
struct FGesture {float Draw=0,Snap=0,Vent=0;};
inline FGesture Gesture(float Age,float Contact,float Duration,bool Primary) {
 if(Age<=0||Age>=Duration||Contact<=0||Duration<=Contact)return {};
 const auto Smooth=[](float T){T=std::clamp(T,0.f,1.f);return T*T*(3-2*T);};
 if(Age<Contact) return {Smooth(Age/Contact),0,0};
 const float T=(Age-Contact)/(Duration-Contact);
 return {0,Primary?1-Smooth(T):0,Primary?0:1-Smooth(T)};
}
}
