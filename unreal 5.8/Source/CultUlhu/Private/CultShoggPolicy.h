#pragma once
#include <algorithm>
#include <cmath>
namespace CultShogg {
// Effective Q footprint is 1240 cm; accepted casts extend to ~18000 cm.
// One footprint is the close tell; beyond 6000 cm the extra tell is capped.
inline float Delay(double distance){if(!std::isfinite(distance)||distance<0)return .5f;return .5f+.22f*float(std::clamp((distance-1200.)/4800.,0.,1.));}
inline float Smooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
// Instant heal. The bound two-hand spread crests during the visual afterpulse.
inline constexpr float RenewalDuration=.61f;
inline constexpr float SpreadTime=.16f;
inline float StitchWidth(float u){return 4.f*u*(1.f-u);}
inline float Phase(float p,float contact,float authored){p=std::clamp(p,0.f,1.f);contact=std::clamp(contact,.05f,.95f);authored=std::clamp(authored,.05f,.95f);return p<contact?authored*Smooth(p/contact):authored+(1-authored)*Smooth((p-contact)/(1-contact));}
}
