#pragma once
#include <algorithm>
namespace CultBokrug {
constexpr float Delay=.55f,Radius=320.f,Damage=4.f;
inline bool Floor(bool Blocking,bool Penetrating,bool Body,bool Static,float NormalZ) {return Blocking&&!Penetrating&&!Body&&Static&&NormalZ>=.8f;}
inline bool Due(bool Pending,float Now,float Deadline,bool Alive,bool SameLife,bool SameMode) {return Pending&&Now>=Deadline&&Alive&&SameLife&&SameMode;}
inline bool Height(float Feet,float FloorZ) {return Feet-FloorZ<90&&Feet-FloorZ>-90;}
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
