#include "../Source/CultUlhu/Private/CultShoggPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultShogg;int n=0;auto check=[&](bool b){assert(b);++n;};
 check(Delay(0)==.5f);check(Delay(1200)==.5f);check(std::abs(Delay(3600)-.61f)<1e-6);check(std::abs(Delay(6000)-.72f)<1e-6);check(std::abs(Delay(18000)-.72f)<1e-6);check(Delay(-1)==.5f);
 auto nan=std::numeric_limits<double>::quiet_NaN();check(Delay(nan)==.5f);check(Delay(std::numeric_limits<double>::infinity())==.5f);
 float last=.5;for(int d=0;d<=18000;d+=10){float x=Delay(d);check(std::isfinite(x)&&x>=.5f&&x<=.720001f);check(x>=last);last=x;}
 const float captured=Delay(3600);for(int d=0;d<20000;d+=100){(void)d;check(std::abs(captured-.61f)<1e-6);}
 for(float delay:{.5f,.61f,.72f}){float duration=delay+.31f,contact=delay/duration;check(std::abs(Phase(contact,contact,.5f)-.5f)<1e-6);check(Phase(0,contact,.5f)==0&&Phase(1,contact,.5f)==1);float previous=-1;for(int i=0;i<=1000;++i){float p=Phase(i/1000.f,contact,.5f);check(p>=previous&&p>=0&&p<=1);previous=p;}}
 check(Phase(-1,0,.5f)==0);check(Phase(2,1,.5f)==1);
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"near_cm\":1200,\"far_cm\":6000,\"min_delay\":0.50,\"max_delay\":0.72}";}
