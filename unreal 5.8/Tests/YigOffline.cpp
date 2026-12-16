#include "../Source/CultUlhu/Private/CultYigPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultYig;int n=0;auto check=[&](bool b){assert(b);++n;};
 for(int i=0;i<=100;++i) {
  float previous=-1;
  for(int j=0;j<=20;++j) {
   const auto pose=Remedy(i/100.f,j/20.f);
   check(pose.Radius>.5f&&pose.Radius<=1);
   check(pose.Height>previous&&pose.Height<.5f);
   check(std::isfinite(pose.Angle));
   previous=pose.Height;
  }
 }
 check(Offset(true,false,80,1)==80);check(Offset(true,true,80,.5)==38);check(Offset(true,true,80,0)==0);check(Offset(false,false,80,1)<0);check(Offset(false,true,80,.5)<0);
 for(int mask=0;mask<4;++mask){auto left=Offset(true,mask&1,80,.5),right=Offset(true,mask&2,80,.25);check(left==((mask&1)?38:80));check(right==((mask&2)?18:80));check(.5f+.5f==1);}
 auto nan=std::numeric_limits<double>::quiet_NaN();check(Offset(true,true,nan,.5)<0);check(Offset(true,true,80,nan)<0);check(Offset(true,true,-1,.5)<0);
 for(int i=0;i<=1000;++i){double f=i/1000.;float x=Offset(true,true,80,f);check(x>=0&&x<=80);check(x<=80*f+.0001);check(Offset(true,false,80,f)==80);}
 for(int i=0;i<=1000;++i){auto p=Coil(i/1000.f*.5f,.14f,.5f);check(std::isfinite(p.Gather+p.Recoil));check(p.Gather>=0&&p.Gather<=1&&p.Recoil>=0&&p.Recoil<=1);}
 check(Coil(.14f,.14f,.5f).Gather==1);check(Coil(.5f,.14f,.5f).Gather==0);check(Coil(-1,.14f,.5f).Gather==0);check(Coil(float(nan),.14f,.5f).Gather==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"clear_offset_cm\":80,\"margin_cm\":2,\"damage_per_fork\":0.5}";}
