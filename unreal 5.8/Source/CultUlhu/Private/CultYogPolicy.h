#pragma once
#include <algorithm>
#include <cmath>
namespace CultYog {
inline constexpr double Lip=180.;
// Reserved cosmetic style in the existing uint8 initial-only SignalStyle channel.
// Current CultPrimary ESignal values are 0..6; no gameplay field is repurposed.
inline constexpr unsigned char GateRimSignal=192;
inline constexpr unsigned char RiftSignal=193;
inline constexpr float RiftPeak=.70710678f;
// Squared radius is uniform over a disk. Fold the two equal-area halves
// together and square the crest to retain the old 2/3 area mean.
inline float RiftScale(float fraction) {
 if(!std::isfinite(fraction)) return .5f;
 const float t=std::clamp(fraction,0.f,1.f);
 const float crest=1.f-std::abs(2.f*t*t-1.f);
 return .5f+.5f*crest*crest;
}
inline double Pull(double distance,double budget){if(!std::isfinite(distance)||!std::isfinite(budget)||distance<=0||budget<=0)return 0;return std::min(budget,std::max(0.,distance-Lip));}
inline float Smooth(float p){p=std::clamp(p,0.f,1.f);return p*p*(3-2*p);}
inline float Phase(float p,float contact,float authored){if(!std::isfinite(p)||!std::isfinite(contact)||!std::isfinite(authored))return 0;p=std::clamp(p,0.f,1.f);contact=std::clamp(contact,.05f,.95f);authored=std::clamp(authored,.05f,.95f);return p<contact?authored*Smooth(p/contact):authored+(1-authored)*Smooth((p-contact)/(1-contact));}
}
