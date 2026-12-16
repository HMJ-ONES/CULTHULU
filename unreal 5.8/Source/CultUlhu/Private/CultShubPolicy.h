#pragma once
#include <algorithm>
#include <cmath>
namespace CultShub {
inline constexpr unsigned char BroodSignal=197;
inline float RootAngle(int index) {return index*(6.2831853f/3.f);}
inline float Rise(float phase) {
 const float t=std::clamp(phase,0.f,1.f);
 return 4*t*(1-t);
}
inline float Smooth(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
struct FTrunk{float Rise=0,Twist=0,Settle=0;};
inline FTrunk Trunk(float age,float contact,float duration){
 if(!std::isfinite(age)||!std::isfinite(contact)||!std::isfinite(duration)||age<=0||contact<=0||duration<=contact||age>=duration)return {};
 if(age<contact){const float t=age/contact;return {Smooth(t),std::sin(t*3.14159265358979323846f)*.8f,0};}
 const float t=(age-contact)/(duration-contact),wave=std::sin(t*3.14159265358979323846f);
 return {1-Smooth(t),-wave*.35f,wave};
}
}
