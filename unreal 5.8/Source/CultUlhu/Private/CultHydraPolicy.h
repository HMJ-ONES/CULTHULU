#pragma once
#include <algorithm>
#include <cmath>
namespace CultHydra {
inline float Request(bool eligible,float budget,float allyActual,float missing,float intake){
 if(!eligible||!std::isfinite(budget)||!std::isfinite(allyActual)||!std::isfinite(missing)||!std::isfinite(intake)||budget<=0||allyActual<=0||missing<=0||intake<=0)return 0;
 return std::max(0.f,std::min({budget-allyActual,budget*.25f,missing,intake}));
}
inline float TideRadius(float phase,bool returning) {
 const float t=std::clamp(phase,0.f,1.f);
 const float wave=t*(2-t);
 return returning?1.f-.75f*wave:.25f+.75f*wave;
}
struct FBreath{float Rise=0,Settle=0;};
inline FBreath Breath(float age,float duration){
 if(!std::isfinite(age)||!std::isfinite(duration)||age<=0||duration<=0||age>=duration)return {};
 const float t=age/duration;
 return {std::sin(t*3.14159265358979323846f),std::sin(t*3.14159265358979323846f*2)*(1-t)};
}
}
