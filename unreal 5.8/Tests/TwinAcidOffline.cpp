#include "../Source/CultUlhu/Private/CultTwinAcidPolicy.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main() {
 using namespace CultTwinAcidPolicy;int Checks=0;
 auto Test=[&](bool V){assert(V);++Checks;};
 Test(Overlap(0,0));Test(Overlap(519,54));Test(!Overlap(520,0));
 Test(!Overlap(0,55));Test(!Overlap(0,5000));Test(!Overlap(900,0));
 for(float duration:{PoolSeconds,JetSeconds}) {
  Test(Remaining(10,10,duration)==0&&Remaining(10,11,duration)==0);
  Test(Remaining(10,0,duration)==1);
  float last=1;
  for(int i=0;i<=1000;++i) {
   const float fraction=Remaining(duration,duration*(i/1000.f),duration);
   Test(fraction<=last&&fraction>=0&&std::abs(fraction-(1-i/1000.f))<1e-6);
   last=fraction;
  }
 }
 int Charges=0;
 // Successive distinct pools, no requirement for simultaneous placement.
 for(int Cycle=0;Cycle<10;++Cycle) {
  for(int Pool=0;Pool<6;++Pool){Test(Claim(Charges));Test(!Spend(Charges)||Pool==5);}
  Test(Charges==0);Test(!Spend(Charges));
 }
 Charges=6;Test(!Claim(Charges));Test(Spend(Charges));Test(!Spend(Charges));
 for(int Hz:{10,30,60,144}) {
  float Total=0;const float Begin=2,End=6.5f;
  for(int I=1;I<=Hz*10;++I) Total+=Dose(float(I-1)/Hz,float(I)/Hz,Begin,End,2);
  Test(std::abs(Total-9)<.001);
 }
 Test(Dose(0,1,2,6.5f,2)==0);Test(Dose(7,8,2,6.5f,2)==0);
 Test(std::abs(Dose(6.4f,7,2,6.5f,2)-.2f)<.001);
 Test(Dose(3,2,2,6.5f,2)==0);
 for(int Hz:{10,30,60,144}) {
  int Slot=0,Hits=0;float Last=0;std::uint32_t Target=0;
  for(int I=0;I<=Hz*5;++I) if(Pulse(float(I)/Hz,0,4.5f,.5f,1,Slot,Last,Target)) ++Hits;
  Test(Hits==9);
 }
 auto Run=[&](float Now,std::uint32_t Id,int& Slot,float& Last,std::uint32_t& Prev){return Pulse(Now,0,4.5f,.5f,Id,Slot,Last,Prev);};
 int Slot=0;float Last=0;std::uint32_t Prev=0;
 Test(!Run(0,1,Slot,Last,Prev));Test(!Run(.49f,1,Slot,Last,Prev));Test(Run(.5f,1,Slot,Last,Prev));
 Test(!Run(.5f,1,Slot,Last,Prev)); // no duplicate same-frame hit
 Test(!Run(.6f,0,Slot,Last,Prev));Test(!Run(.8f,0,Slot,Last,Prev));Test(!Run(1,0,Slot,Last,Prev));
 Test(!Run(1.1f,2,Slot,Last,Prev));Test(!Run(1.3f,2,Slot,Last,Prev));Test(Run(1.5f,2,Slot,Last,Prev));
 Test(!Run(1.6f,2,Slot,Last,Prev));Test(!Run(1.8f,2,Slot,Last,Prev));Test(!Run(1.9f,2,Slot,Last,Prev));
 Test(!Run(2,3,Slot,Last,Prev)); // changed target cannot inherit a crossed deadline
 Test(!Run(3.6f,3,Slot,Last,Prev));Test(!Run(3.7f,3,Slot,Last,Prev));
 Test(!Run(3.8f,3,Slot,Last,Prev));Test(Run(4,3,Slot,Last,Prev));
 Test(!Run(4.1f,0,Slot,Last,Prev));Test(!Run(4.3f,0,Slot,Last,Prev));
 Test(!Run(4.5f,0,Slot,Last,Prev));Test(!Run(4.6f,3,Slot,Last,Prev));
 Test(!Run(5,3,Slot,Last,Prev));
 Slot=0;Last=0;Prev=0;int Impulses=0;
 for(int I=0;I<=50;++I) if(Pulse(I*.1f,0,4.5f,1,1,Slot,Last,Prev)) ++Impulses;
 Test(Impulses==4);
 std::cout<<"{\"passed\":true,\"checks\":"<<Checks<<",\"full_jet_direct_damage\":9}";
}
