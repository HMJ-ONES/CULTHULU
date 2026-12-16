#pragma once
#include <algorithm>
#include <cmath>
namespace CultBokrug {
constexpr float Delay=.55f,Radius=320.f,Damage=4.f,HeightLimit=90.f;
inline float Countdown(float now,float deadline) {
 if(!std::isfinite(now)||!std::isfinite(deadline)) return 0;
 return std::clamp((deadline-now)/Delay,0.f,1.f);
}
// Project a horizontal unit ray onto the accepted surface, clipping at
// the same vertical tolerance used by the feet check.
inline float Limit(float slope) {
 return std::abs(slope)*Radius<=HeightLimit?Radius:HeightLimit/std::abs(slope);
}
inline bool Floor(bool Blocking,bool Penetrating,bool Body,bool Static,float NormalZ) {return Blocking&&!Penetrating&&!Body&&Static&&NormalZ>=.8f;}
inline bool Due(bool Pending,float Now,float Deadline,bool Alive,bool SameLife,bool SameMode) {return Pending&&Now>=Deadline&&Alive&&SameLife&&SameMode;}
inline bool Height(float Feet,float FloorZ) {return std::abs(Feet-FloorZ)<HeightLimit;}
inline float Smooth(float T) {T=std::clamp(T,0.f,1.f);return T*T*(3-2*T);}
inline float Phase(float Progress,float Contact,float Pose=.38f) {
 return Progress<Contact?Pose*Smooth(Progress/Contact):Pose+(1-Pose)*Smooth((Progress-Contact)/(1-Contact));
}
struct FPose {float Lower=0,Recoil=0;};
inline FPose Pose(float Age,float Contact,float Duration,bool Aim) {
 if(Aim)return {.45f,0};
 if(Age<=0||Age>=Duration||Contact<=0||Duration<=Contact)return {};
 if(Age<Contact)return {Smooth(Age/Contact),0};
 return {0,1-Smooth((Age-Contact)/(Duration-Contact))};
}
}
