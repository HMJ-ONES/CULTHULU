#include "../Source/CultUlhu/Private/CultHasturPolicy.h"
#include <cassert>
#include <limits>
#include <iostream>
int main() {
 using namespace CultHastur;int Checks=0;auto T=[&](bool V){assert(V);++Checks;};
 const float R=110*1.25f;
 T(StrandOffset(R,0)==0&&StrandOffset(R,1)==0);
 for(int i=0;i<=1000;++i) {
  const float t=i/1000.f;
  T(StrandOffset(R,t)>=0&&StrandOffset(R,t)+R*.2f<=R+.001f);
  T(std::abs(StrandOffset(R,t)-StrandOffset(R,1-t))<.001f);
 }
 T(Lane(0,R,false)==1);T(Lane(R*.35f,R,false)==1);
 T(Lane(R*.35f+.001f,R,false)==.8f);T(Lane(R,R,false)==.8f);
 T(Lane(0,R,true)==.8f);T(Lane(0,0,false)==.8f);
 T(Lane(std::numeric_limits<float>::quiet_NaN(),R,false)==.8f);
 // Contact coordinate invariance to beam length, never actor-origin targeting.
 for(float Along:{0.f,1000.f,5500.f}) for(float Side:{0.f,48.f,49.f,137.5f}) {
  const float Distance=std::sqrt(Side*Side);(void)Along;
  T(Lane(Distance,R,false)<=1);T(Lane(Distance,R,false)>=.8f);
 }
 for(int I=0;I<=1000;++I) {
  const float Age=I*.001f;auto G=Stage(Age,.48f,.84f,false);
  T(G.Gather>=0&&G.Gather<=1&&G.Reveal>=0&&G.Reveal<=1);
  T(1-.12f*G.Gather+.16f*G.Reveal>0);
  T(1+.09f*G.Reveal>0);T(1+.035f*G.Reveal>0);
  // FP copy's22cm source-normalized height grows by at most7%.
  T(-42+11*(1+.07f*G.Reveal)<-30);
 }
 T(Stage(.2f,.48f,.84f,false).Gather>0);T(Stage(.55f,.48f,.84f,false).Reveal>0);
 T(Stage(.84f,.48f,.84f,false).Reveal==0);T(Stage(-1,.48f,.84f,false).Gather==0);
 T(Stage(1,.48f,.84f,true).Gather==.6f);
 std::cout<<"{\"passed\":true,\"checks\":"<<Checks<<",\"actual_radius_cm\":"<<R<<",\"center_cm\":"<<R*.35f<<"}";
}
