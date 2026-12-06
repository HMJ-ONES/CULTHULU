#pragma once
#include <algorithm>
#include <cmath>
namespace CultYog {
inline constexpr double Lip=180.;
// Reserved cosmetic style in the existing uint8 initial-only SignalStyle channel.
// Current CultPrimary ESignal values are 0..6; no gameplay field is repurposed.
inline constexpr unsigned char GateRimSignal=192;
inline double Pull(double distance,double budget){if(!std::isfinite(distance)||!std::isfinite(budget)||distance<=0||budget<=0)return 0;return std::min(budget,std::max(0.,distance-Lip));}
inline float Smooth(float p){p=std::clamp(p,0.f,1.f);return p*p*(3-2*p);}
inline float Phase(float p,float contact,float authored){if(!std::isfinite(p)||!std::isfinite(contact)||!std::isfinite(authored))return 0;p=std::clamp(p,0.f,1.f);contact=std::clamp(contact,.05f,.95f);authored=std::clamp(authored,.05f,.95f);return p<contact?authored*Smooth(p/contact):authored+(1-authored)*Smooth((p-contact)/(1-contact));}
}
