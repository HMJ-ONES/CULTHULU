#pragma once
#include <algorithm>
#include <cstdint>

// Cosmetic primary variants ride the existing attack-motion multicast. They
// never change limb identity, contact time, trajectory or gameplay recovery.
namespace CultDominationIntent {
enum class EKit : std::uint8_t { None=0, Bokrug=32, MiGo=64, Hastur=128 };
inline float Speed(float Current,EKit Kit,bool StraightBolt) {
 return Current*(StraightBolt?(Kit==EKit::MiGo?1.05f:Kit==EKit::Hastur?1.04f:1.f):1.f);
}
struct FBeat { float Gather=0,Recoil=0; };
inline FBeat Beat(float Age,float Contact,float Duration) {
 if(Age<=0||Age>=Duration||Contact<=0||Duration<=Contact) return {};
 const auto Smooth=[](float X) { X=std::clamp(X,0.f,1.f);return X*X*(3-2*X); };
 // Gather is gone at release. Recoil settles inside the original recovery.
 if(Age<Contact) {
  const float T=Age/Contact;
  return {T<.75f?Smooth(T/.75f):1-Smooth((T-.75f)/.25f),0};
 }
 const float T=(Age-Contact)/(Duration-Contact);
 return {0,T<.22f?Smooth(T/.22f):1-Smooth((T-.22f)/.78f)};
}
}
