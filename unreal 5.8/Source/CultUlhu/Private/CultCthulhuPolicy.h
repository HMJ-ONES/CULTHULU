#pragma once
#include <algorithm>
#include <cmath>
namespace CultCthulhu {
constexpr float ShoveDistance=45.f;
constexpr unsigned char NightmareSignal=194;
constexpr float SupportRadius=1800.f;
inline float FearSeconds(float authored,bool supported) {
 if(!std::isfinite(authored)||authored<=0) return 0;
 return std::min(authored,2.5f)*(supported?.5f:1.f);
}
struct FNudge {float X=0,Y=0;};
inline FNudge Nudge(float X,float Y) {
 const float Length=std::hypot(X,Y);
 if(!std::isfinite(Length)||Length<=.01f)return {};
 return {X*ShoveDistance/Length,Y*ShoveDistance/Length};
}
inline bool Eligible(bool Authority,bool Mode,bool Enemy,bool Alive,bool Evading,bool Grounded,float Before,float After) {
 return Authority&&Mode&&Enemy&&Alive&&!Evading&&Grounded&&std::isfinite(Before)&&std::isfinite(After)&&Before>After&&After>0;
}
inline float Smooth(float T) {T=std::clamp(T,0.f,1.f);return T*T*(3-2*T);}
inline float Phase(float Progress,float Contact,float Authored) {
 return Progress<Contact?Authored*Smooth(Progress/Contact):Authored+(1-Authored)*Smooth((Progress-Contact)/(1-Contact));
}
struct FPose {float Gather=0,Drop=0;};
inline FPose Pose(float Age,float Contact,float Duration) {
 if(Age<=0||Age>=Duration||Contact<=0||Duration<=Contact)return {};
 if(Age<Contact)return {Smooth(Age/Contact),0};
 return {0,1-Smooth((Age-Contact)/(Duration-Contact))};
}
}
