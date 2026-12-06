#pragma once
#include <algorithm>
#include <cmath>
namespace CultHastur {
inline float Lane(float ContactDistance,float Radius,bool Penetrating) {
 if(Penetrating||!std::isfinite(ContactDistance)||!std::isfinite(Radius)||Radius<=0)return .8f;
 return ContactDistance>=0&&ContactDistance<=Radius*.35f?1.f:.8f;
}
struct FStage {float Gather=0,Reveal=0;};
inline FStage Stage(float Age,float Contact,float Duration,bool Aiming) {
 if(Aiming)return {.6f,0};
 if(Age<0||Age>=Duration||Contact<=0||Duration<=Contact)return {};
 auto Smooth=[](float X){X=std::clamp(X,0.f,1.f);return X*X*(3-2*X);};
 if(Age<Contact)return {Smooth(Age/Contact),0};
 const float T=(Age-Contact)/(Duration-Contact);
 return {0,T<.18f?Smooth(T/.18f):1-Smooth((T-.18f)/.82f)};
}
}
