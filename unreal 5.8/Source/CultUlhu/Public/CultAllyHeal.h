#pragma once
#include <algorithm>
#include <cmath>

// Cosmetic receipt for a confirmed ally spell. Keep the local expiry fixed
// after delivery so a clock correction cannot bring a faded label back.
struct FCultAllyHeal {
 float Amount=0;
 double LastServerTime=-1,Until=-1;

 void Receive(float gained,double sent,double serverNow,double localNow) {
  if(!std::isfinite(gained)||gained<=0||!std::isfinite(sent)||sent<0||
     !std::isfinite(serverNow)||!std::isfinite(localNow)||sent<LastServerTime) return;
  const double remaining=1.0-std::max(0.0,serverNow-sent);
  if(remaining<=0) return;
  const bool combine=localNow<Until&&sent-LastServerTime<=.25;
  Amount=combine?Amount+gained:gained;
  LastServerTime=sent;
  Until=localNow+remaining;
 }

 float Opacity(double localNow) const {
  return float(std::clamp((Until-localNow)/.3,0.,1.));
 }
};
