#pragma once
#include <algorithm>
#include <cmath>
namespace CultNyar {
inline float Smooth(float t){t=std::clamp(t,0.f,1.f);return t*t*(3-2*t);}
inline bool Live(bool valid,double now,double began,double contact,double end){return valid&&std::isfinite(now)&&std::isfinite(began)&&std::isfinite(contact)&&std::isfinite(end)&&contact>began&&end>contact&&end-began<=1.5&&now>=began&&now<end;}
inline bool Fresh(double now,double contact){return std::isfinite(now)&&std::isfinite(contact)&&now<contact-.05;}
// Do not replay anticipation when the estimated server clock moves back.
inline double Advance(double shown,double sample) {
 return std::isfinite(sample)?std::max(shown,sample):shown;
}
inline bool CanCopy(bool attempted,bool ready,double now,double contact) {
 return !attempted&&ready&&Fresh(now,contact);
}
inline float Weight(double now,double began,double contact,double end){if(!Live(true,now,began,contact,end))return 0;return now<contact?.25f+.55f*Smooth(float((now-began)/(contact-began))):.8f*(1-Smooth(float((now-contact)/(end-contact))));}
inline float Phase(float p,float contact){p=std::clamp(p,0.f,1.f);contact=std::clamp(contact,.05f,.95f);return p<contact?.23f*Smooth(p/contact):.23f+.77f*Smooth((p-contact)/(1-contact));}
}
