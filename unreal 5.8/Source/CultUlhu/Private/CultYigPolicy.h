#pragma once
#include <algorithm>
#include <cmath>
namespace CultYig {
// Negative means suppress. Otherwise stay on original center-to-side segment.
inline float Offset(bool centerClear,bool blocked,double length,double fraction){if(!centerClear||!std::isfinite(length)||length<0||!std::isfinite(fraction))return -1;if(!blocked)return float(length);return float(std::max(0.,length*std::clamp(fraction,0.,1.)-2.));}
inline float Smooth(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
struct FRemedy {float Radius,Height,Angle;};
inline FRemedy Remedy(float phase,float along) {
 const float t=Smooth(phase),u=std::clamp(along,0.f,1.f);
 return {(.98f-.36f*t)*(.84f+.16f*u),-.72f+.78f*u+.36f*t,6.2831853f*(.8f*u+.5f*t)};
}
struct FCoil{float Gather=0,Recoil=0;};
inline FCoil Coil(float age,float contact,float duration){if(!std::isfinite(age)||!std::isfinite(contact)||!std::isfinite(duration)||age<=0||contact<=0||duration<=contact||age>=duration)return {};if(age<contact)return {Smooth(age/contact),0};const float t=(age-contact)/(duration-contact);return {1-Smooth(t*3),std::sin(t*3.14159265358979323846f)*(1-t)};}
}
