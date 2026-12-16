#include "../Source/CultUlhu/Private/CultCthulhuPolicy.h"
#include <cassert>
#include <limits>
#include <iostream>
int main() {
 using namespace CultCthulhu;int Checks=0;auto T=[&](bool V){assert(V);++Checks;};
 T(FearSeconds(4,false)==2.5f&&FearSeconds(4,true)==1.25f);
 T(FearSeconds(0,false)==0&&FearSeconds(-1,true)==0);
 T(FearSeconds(std::numeric_limits<float>::quiet_NaN(),false)==0);
 T(FearSeconds(.75f,true)==.375f);
 T(SupportRadius==1800.f);
 const float contact=.55f/.86f;
 T(std::abs(Phase(contact,contact,.45f)-.45f)<1e-6f);
 for(int Bits=0;Bits<64;++Bits) {
  bool A=Bits&1,M=Bits&2,E=Bits&4,L=Bits&8,V=Bits&16,G=Bits&32;
  T(Eligible(A,M,E,L,V,G,100,90)==(A&&M&&E&&L&&!V&&G));
 }
 T(!Eligible(true,true,true,true,false,true,100,100));
 T(!Eligible(true,true,true,true,false,true,100,0));
 T(!Eligible(true,true,true,true,false,true,90,100));
 T(!Eligible(true,true,true,true,false,true,std::numeric_limits<float>::infinity(),90));
 auto Zero=Nudge(0,0);T(Zero.X==0&&Zero.Y==0);
 auto Tiny=Nudge(.001f,0);T(Tiny.X==0&&Tiny.Y==0);
 auto N=Nudge(3,4);T(std::abs(N.X-27)<.001&&std::abs(N.Y-36)<.001);
 for(int I=0;I<360;++I) {
  float A=I*3.14159265f/180;auto D=Nudge(std::cos(A)*100,std::sin(A)*100);
  T(std::abs(std::hypot(D.X,D.Y)-45)<.001);
 }
 for(int I=0;I<=1000;++I) {
  float P=I/1000.f;T(Phase(P,.5f/.81f,.52f)>=0&&Phase(P,.5f/.81f,.52f)<=1);
  auto G=Pose(P,.5f,.81f);T(G.Gather>=0&&G.Gather<=1&&G.Drop>=0&&G.Drop<=1);
  T(-G.Gather-G.Drop*3<=0); // new FP framing never raises geometry toward reticle
 }
 T(Phase(.5f/.81f,.5f/.81f,.52f)==.52f);
 T(Pose(.81f,.5f,.81f).Drop==0);T(Pose(-1,.5f,.81f).Gather==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<Checks<<",\"max_shove_cm\":45}";
}
