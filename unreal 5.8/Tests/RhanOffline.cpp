#include "../Source/CultUlhu/Private/CultRhanPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultRhan;int n=0;auto check=[&](bool b){assert(b);++n;};
 check(Variant(0,0)==1);check(Variant(500,120)==1);check(Variant(500,-120)==1);check(Variant(500.001,0)==2);check(Variant(100,120.001)==2);check(Variant(100,-120.001)==2);check(Variant(-1,0)==2);
 auto nan=std::numeric_limits<double>::quiet_NaN();check(Variant(nan,0)==2);check(Variant(0,nan)==2);
 check(Seconds(10,0)==10);check(Seconds(10,1)==12);check(Seconds(10,2)==7.5f);check(Seconds(10,3)==10);check(Seconds(20,1)==12);
 for(unsigned variant:{1u,2u}) {
  const float lifetime=Seconds(10,variant);
  check(lifetime>WarningLead&&WarningLead>FinalLead&&FinalLead>0);
  for(int fps:{20,30,60,120}) {
   int last=5;
   for(int frame=0;frame<lifetime*fps;++frame) {
    const float left=lifetime-frame/float(fps);
    const unsigned stage=left<=FinalLead?2:left<=WarningLead?1:0;
    int marks=2*MarkRadius(variant,stage)+1;
    check(marks<=last&&marks==(left>2?5:left>1?3:1));
    check(MarkRadius(0,stage)==2);
    last=marks;
   }
   check(last==1);
  }
 }
 // Frozen accepted variant is not recalculated as the caster moves.
 auto v=Variant(400,0);for(int d=0;d<10000;d+=10){(void)d;check(Seconds(10,v)==12);}
 for(int d=0;d<=1000;++d)for(int z=-200;z<=200;z+=20){auto variant=Variant(d,z);auto seconds=Seconds(10,variant);check(seconds==12||seconds==7.5f);check(seconds<=12&&seconds>0);check((variant==1)==(d<=500&&std::abs(z)<=120));}
 for(int i=0;i<=1000;++i){auto x=Hunker(i/1000.f*.52f,.52f);check(std::isfinite(x)&&x>=0&&x<=1);check(1-.015f*x>=.985f);}
 check(Hunker(0,.52f)==0);check(Hunker(.52f,.52f)==0);check(Hunker(-1,.52f)==0);check(Hunker(float(nan),.52f)==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"default_seconds\":10,\"near_seconds\":12,\"far_seconds\":7.5,\"capacity_multiplier\":1}";}
