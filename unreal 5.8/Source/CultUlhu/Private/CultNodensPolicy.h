#pragma once
#include <algorithm>
#include <cmath>
namespace CultNodens {
inline constexpr unsigned char WakeSignal=196;
inline float Crest(float phase) {
 const float t=std::clamp(phase,0.f,1.f);
 return .14f+.82f*(1-(1-t)*(1-t));
}
// Cosmetic commitment only: live spells do not debit stamina, so no refund.
inline bool Committed(bool grounded,bool dash,bool disabled,double speed,double base,double distance,double minDistance,double alignment,double intent){return grounded&&!dash&&!disabled&&std::isfinite(speed)&&std::isfinite(base)&&std::isfinite(distance)&&std::isfinite(alignment)&&std::isfinite(intent)&&std::isfinite(minDistance)&&minDistance>0&&base>0&&speed>=base*.5&&distance>=minDistance&&alignment>=.85&&intent>=.5;}
inline float Smooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
struct FWake{float Dip=0,Lift=0;};
inline FWake Wake(float age,float contact,float duration){
 if(!std::isfinite(age)||!std::isfinite(contact)||!std::isfinite(duration)||age<=0||contact<=0||duration<=contact||age>=duration)return {};
 if(age<contact){const float t=age/contact;return {std::sin(t*3.14159265358979323846f),Smooth((t-.6f)/.4f)};}
 return {0,1-Smooth((age-contact)/(duration-contact))};
}
}
