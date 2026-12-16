#pragma once
#include <algorithm>
#include <cmath>
namespace CultGhatan {
inline constexpr unsigned char GazeSignal=195;
inline bool Warn(bool enemy,double gap,double body,double radius,double dx,double dy) {
 // A vertical flight has no horizontal facing counter.
 return enemy&&std::isfinite(gap)&&std::isfinite(body)&&std::isfinite(radius)&&
  body>0&&radius>0&&gap>=0&&gap<=body+radius&&std::isfinite(dx)&&std::isfinite(dy)&&std::hypot(dx,dy)>=.001;
}
inline bool Fresh(double now,double last){return std::isfinite(now)&&std::isfinite(last)&&last>0&&now>=last&&now-last<=.3;}
inline bool Averted(double fx,double fy,double dx,double dy){
 const double a=std::hypot(fx,fy),b=std::hypot(dx,dy);
 if(!std::isfinite(a)||!std::isfinite(b)||a<.001||b<.001)return false;
 const double facing=-(fx*dx+fy*dy)/(a*b);
 return facing<.5-1e-6;
}
inline float Duration(float base,bool trusted,double fx,double fy,double dx,double dy){
 return trusted&&std::isfinite(base)&&Averted(fx,fy,dx,dy)?std::min(base,.65f):base;
}
inline float Smooth(float x){x=std::clamp(x,0.f,1.f);return x*x*(3-2*x);}
struct FPose{float Gather=0,Settle=0;};
inline FPose Pose(float age,float contact,float duration){
 if(age<0||contact<=0||duration<=contact||age>=duration)return {};
 // Hold the gathered silhouette still over the final fifth of anticipation.
 if(age<contact)return {Smooth(age/(contact*.8f)),0};
 const float t=(age-contact)/(duration-contact);return {1-Smooth(t*3),std::sin(t*3.14159265358979323846f)*(1-t)};
}
}
