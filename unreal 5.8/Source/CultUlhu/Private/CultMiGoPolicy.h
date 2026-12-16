#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace CultMiGo {
// At 30600 cm/s the 20 m lane adds at most 66 ms before contact.
// Put the readable warning on the committed cast, including point-blank shots.
inline constexpr float NeedleWindup=.20f;
using V=std::array<double,3>;
inline double Dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline V Unit(V a){double n=std::sqrt(Dot(a,a));if(!std::isfinite(n)||n<1e-6)return {};for(auto&x:a)x/=n;return a;}
inline V Reflect(V direction,V normal){auto d=Unit(direction),n=Unit(normal);double dot=Dot(d,n);for(int i=0;i<3;++i)d[i]-=2*dot*n[i];return Unit(d);}
inline bool Eligible(bool enabled,bool banked,bool staticWorld,bool stationary,bool actor,bool penetrating,double nz,double incidence,double fraction,double remaining,double timeLeft){return enabled&&!banked&&staticWorld&&stationary&&!actor&&!penetrating&&std::isfinite(nz)&&std::abs(nz)<=.1&&std::isfinite(incidence)&&incidence>=.15&&incidence<=.65&&std::isfinite(fraction)&&fraction>.001&&fraction<1&&std::isfinite(remaining)&&std::isfinite(timeLeft)&&remaining>1&&timeLeft>0;}
// Charge the one-centimetre restart against this tick and total range.
inline double BankRemainder(double step,double fraction,double remaining) {
 if(!std::isfinite(step)||!std::isfinite(fraction)||!std::isfinite(remaining)||
    step<=0||fraction<=0||fraction>=1||remaining<=0) return 0;
 return std::clamp(step*(1.-fraction)-1.,0.,remaining);
}
inline float Scale(bool banked){return banked?.75f:1.f;}
inline float Smooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
inline float Phase(float p,float contact){p=std::clamp(p,0.f,1.f);contact=std::clamp(contact,.05f,.95f);return p<contact?.5f*Smooth(p/contact):.5f+.5f*Smooth((p-contact)/(1-contact));}
}
