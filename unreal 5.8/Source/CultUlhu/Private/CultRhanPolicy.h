#pragma once
#include <algorithm>
#include <cmath>
namespace CultRhan {
inline unsigned Variant(double horizontal,double height){return std::isfinite(horizontal)&&std::isfinite(height)&&horizontal>=0&&horizontal<=500&&std::abs(height)<=120?1:2;}
inline float Seconds(float base,unsigned variant){if(variant==1)return std::min(base*1.2f,12.f);if(variant==2)return base*.75f;return base;}
// Timed erosion is independent of damage. The outer frame stays solid.
inline constexpr float WarningLead=2.f;
inline constexpr float FinalLead=1.f;
inline int MarkRadius(unsigned variant,unsigned stage) {
 if(variant!=1&&variant!=2) return 2;
 return stage>=2?0:stage==1?1:2;
}
inline float Hunker(float age,float duration){if(!std::isfinite(age)||!std::isfinite(duration)||age<=0||duration<=0||age>=duration)return 0;const float t=age/duration;return std::sin(t*3.14159265358979323846f);}
}
