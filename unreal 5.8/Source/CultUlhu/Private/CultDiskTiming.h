#pragma once
#include <algorithm>
#include <cmath>

namespace CultDiskTiming {
// A spawn sample is a floor. Elapsed server time already includes transit,
// so adding another ping estimate here would shorten the tell twice.
inline float InitialAge(float sample,float start,double now) {
 if(start<0.f||!std::isfinite(start)||!std::isfinite(now)) return sample;
 return std::max(sample,float(now-start));
}

inline float FirstStep(float delta,float sinceSpawn) {
 return std::clamp(sinceSpawn,0.f,std::max(0.f,delta));
}
}
