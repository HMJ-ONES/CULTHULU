#include "../Source/CultUlhu/Private/CultSghllorPolicy.h"
#include "../Source/CultUlhu/Private/CultSecondaryProfile.h"
#include <cassert>
#include <limits>
#include <cmath>
#include <iostream>
int main() {
 using namespace CultSghllor;int Checks=0;
 auto T=[&](bool V){assert(V);++Checks;};
 T(Valid(1,2.2f,3,3,true));T(!Valid(2.2f,2.2f,3,3,true));T(!Valid(3,2.2f,3,3,true));
 T(!Valid(1,2.2f,3,4,true));T(!Valid(1,2.2f,3,3,false));
 T(SameFighter(11,11));T(!SameFighter(11,12));T(!SameFighter(0,0));
 float End=2.2f;T(!Consume(11,12,1,End,true));T(End==2.2f);
 T(!Consume(11,11,1,End,false));T(Consume(11,11,1,End,true));T(End==0);T(!Consume(11,11,1,End,true));
 End=2.2f;T(!Consume(11,11,2.2f,End,true));
 const auto* Fracture=CultSecondary::Find("sghllor");
 T(Fracture&&Fracture->Delivery==CultSecondary::EDelivery::Beam);
 const float windup=Fracture->Windup;
 T(MistScale(ResidueSeconds,windup)==1&&MistScale(windup,windup)==1);
 T(MistScale(0,windup)==0&&MistScale(-1,windup)==0);
 T(MistScale(std::numeric_limits<float>::quiet_NaN(),windup)==0);
 float prior=1;
 for(int i=1000;i>0;--i) {
  const float left=windup*i/1000.f;
  const float scale=MistScale(left,windup);
  T(scale>=.35f&&scale<=prior);
  T(Valid(ResidueSeconds-left,ResidueSeconds,1,1,true));
  prior=scale;
 }
 T(Power(false)==.85f);T(Power(true)==1);T(Power(true)<=1);
 for(bool Primary:{false,true}) for(int I=0;I<=1000;++I) {
  float Age=I*.001f;auto G=Gesture(Age,.2f,.8f,Primary);
  T(std::isfinite(G.Draw)&&std::isfinite(G.Snap)&&std::isfinite(G.Vent));
  T(G.Draw>=0&&G.Draw<=1&&G.Snap>=0&&G.Snap<=1&&G.Vent>=0&&G.Vent<=1);
  T(1-.16f*G.Draw+.08f*G.Snap>0);
  T(1-.18f*G.Draw+.3f*G.Snap>0);T(1-.12f*G.Draw+.18f*G.Vent>0);
  // Exact local FP plane envelope: uppermost point stays below reticle plane.
  T(-42-G.Vent*4+(.45f+G.Snap*.1f)*50<=-14.f);
 }
 T(Gesture(0,.2f,.8f,true).Draw==0);T(Gesture(.8f,.2f,.8f,false).Vent==0);
 T(Gesture(.3f,.2f,.8f,true).Snap>0);T(Gesture(.3f,.2f,.8f,true).Vent==0);
 T(Gesture(.3f,.2f,.8f,false).Vent>0);T(Gesture(.3f,.2f,.8f,false).Snap==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<Checks<<"}";
}
