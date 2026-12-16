#include "../Source/CultUlhu/Private/CultShubPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultShub;int n=0;auto check=[&](bool b){assert(b);++n;};
 float x=0,y=0;
 for(int i=0;i<3;++i) {x+=std::cos(RootAngle(i));y+=std::sin(RootAngle(i));}
 check(std::abs(x)<1e-5&&std::abs(y)<1e-5);
 check(Rise(0)==0&&Rise(.5f)==1&&Rise(1)==0);
 for(int i=0;i<=1000;++i) check(Rise(i/1000.f)>=0&&Rise(i/1000.f)<=1);
 check(Trunk(0,.55f,.86f).Rise==0);check(Trunk(.55f,.55f,.86f).Rise==1);check(Trunk(.55f,.55f,.86f).Settle==0);check(Trunk(.86f,.55f,.86f).Rise==0);check(Trunk(-1,.55f,.86f).Rise==0);check(Trunk(.2f,0,.86f).Rise==0);check(Trunk(.2f,.55f,.5f).Rise==0);
 auto nan=std::numeric_limits<float>::quiet_NaN();check(Trunk(nan,.55f,.86f).Rise==0);check(Trunk(.2f,nan,.86f).Rise==0);
 for(int i=0;i<=1000;++i){auto p=Trunk(i/1000.f*.86f,.55f,.86f);check(std::isfinite(p.Rise+p.Twist+p.Settle));check(p.Rise>=0&&p.Rise<=1&&p.Settle>=0&&p.Settle<=1);check(p.Twist>=-.350001f&&p.Twist<=.800001f);check(1+.02f*p.Rise>=1&&1+.02f*p.Rise<=1.020001f);}
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"wedge_implemented\":false,\"scope\":\"eruption contact pose and root timing\"}";}
