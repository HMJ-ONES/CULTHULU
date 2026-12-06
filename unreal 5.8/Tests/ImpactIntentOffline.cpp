#include "../Source/CultUlhu/Private/CultDominationIntent.h"
#include <cassert>
#include <cmath>
#include <iostream>
int main() {
 using namespace CultDominationIntent;
 int Checks=0;
 for(auto K:{EKit::None,EKit::Bokrug,EKit::MiGo,EKit::Hastur}) {
  assert(Speed(18000,K,false)==18000);++Checks;
  for(int I=0;I<=1000;++I) {
   const auto B=Beat(float(I)/1000,.21f,.96f);
   assert(std::isfinite(B.Gather)&&std::isfinite(B.Recoil));
   assert(B.Gather>=0&&B.Gather<=1&&B.Recoil>=0&&B.Recoil<=1);
   if(float(I)/1000>=.21f) assert(B.Gather==0);
   if(float(I)/1000<=.21f) assert(B.Recoil==0);
   ++Checks;
  }
 }
 assert(Speed(18065,EKit::MiGo,true)>18065);
 assert(Speed(18000,EKit::Hastur,true)>18000);
 assert(Speed(18000,EKit::Bokrug,true)==18000);
 const auto Start=Beat(0,.17f,.6992f),End=Beat(.6992f,.17f,.6992f);
 assert(Start.Gather==0&&Start.Recoil==0&&End.Gather==0&&End.Recoil==0);
 std::cout<<"{\"envelope_and_policy_checks\":"<<Checks+4<<",\"passed\":true}";
}
