#include "../Source/CultUlhu/Private/CultBokrugPolicy.h"
#include <cassert>
#include <iostream>
int main() {
 using namespace CultBokrug;int Checks=0;auto T=[&](bool V){assert(V);++Checks;};
 for(int I=0;I<=1000;++I) {
  const float slope=1.5f*I/1000.f-.75f;
  const float extent=Limit(slope);
  T(extent<=Radius&&extent>0&&std::abs(extent*slope)<=90.001f);
  T(extent==Radius||std::abs(std::abs(extent*slope)-90.f)<.001f);
  T(std::abs(Countdown(Delay*I/1000.f,Delay)-(1-I/1000.f))<.00001f);
 }
 T(Countdown(1,1)==0&&Countdown(2,1)==0&&Countdown(0,2)==1);
 for(int Bits=0;Bits<16;++Bits) {
  const bool B=Bits&1,Pen=Bits&2,Body=Bits&4,Static=Bits&8;
  T(Floor(B,Pen,Body,Static,1)==(B&&!Pen&&!Body&&Static));
 }
 T(!Floor(true,false,false,true,-1));T(!Floor(true,false,false,true,.79f));T(Floor(true,false,false,true,.8f));
 bool Pending=true;T(!Due(Pending,.549f,.55f,true,true,true));T(Due(Pending,.55f,.55f,true,true,true));
 Pending=false;T(!Due(Pending,.56f,.55f,true,true,true));
 T(!Due(true,1,.55f,false,true,true));T(!Due(true,1,.55f,true,false,true));T(!Due(true,1,.55f,true,true,false));
 T(Height(0,0));T(!Height(90,0));T(!Height(-90,0));T(!Height(5000,0));
 for(int I=0;I<=1000;++I) {
  const float P=I/1000.f;T(Phase(P,.43f)>=0&&Phase(P,.43f)<=1);
  auto G=Pose(P,.27f,.63f,false);T(G.Lower>=0&&G.Lower<=1&&G.Recoil>=0&&G.Recoil<=1);
  T(-39-2*G.Lower+22<=-17); // authored/cropped view maximum upper bound
 }
 T(Phase(0,.43f)==0);T(Phase(.43f,.43f)==.38f);T(Phase(1,.43f)==1);
 T(Pose(.63f,.27f,.63f,false).Recoil==0);T(Pose(-1,.27f,.63f,false).Lower==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<Checks<<"}";
}
