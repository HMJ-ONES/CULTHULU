#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace CultDagon {
// Four stacked ribs drain from the top. Keep a dim outline at zero fill.
inline float ShellFill(float remaining,float capacity,int rib) {
 if(!std::isfinite(remaining)||!std::isfinite(capacity)||capacity<=0||rib<0||rib>=4) return 0;
 return std::clamp(4.f*(remaining/capacity)-rib,0.f,1.f);
}
using V=std::array<double,3>;
inline double Dot(V a,V b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
inline V Cross(V a,V b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
inline V Unit(V a,V fallback){double n=std::sqrt(Dot(a,a));if(!std::isfinite(n)||n<1e-8)return fallback;for(auto&x:a)x/=n;return a;}
struct FBasis{V X,Y,Z;};
inline FBasis Basis(V aim){auto x=Unit(aim,{1,0,0});auto y=Unit(Cross({0,0,1},x),{0,1,0});return {x,y,Unit(Cross(x,y),{0,0,1})};}
inline bool Contains(V point,FBasis b){return std::abs(Dot(point,b.X))<=45&&std::abs(Dot(point,b.Y))<=105&&std::abs(Dot(point,b.Z))<=45;}
inline float Smooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
inline float Phase(float p,float contact,float authored){p=std::clamp(p,0.f,1.f);contact=std::clamp(contact,.05f,.95f);return p<contact?authored*Smooth(p/contact):authored+(1-authored)*Smooth((p-contact)/(1-contact));}
struct FPose{float Gather=0,Exhale=0;};
inline FPose Pose(float age,float contact,float duration){if(age<0||contact<=0||duration<=contact||age>duration)return {};return age<contact?FPose{Smooth(age/contact),0}:FPose{0,1-Smooth((age-contact)/(duration-contact))};}
}
