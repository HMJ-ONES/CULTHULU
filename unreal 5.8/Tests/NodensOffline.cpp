#include "../Source/CultUlhu/Private/CultNodensPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultNodens;int n=0;auto check=[&](bool b){assert(b);++n;};
 float lastCrest=0;
 for(int i=0;i<=1000;++i) {
  const float radius=Crest(i/1000.f);
  check(radius>=lastCrest&&radius+.014f<1);
  lastCrest=radius;
 }
 for(int bits=0;bits<8;++bits){bool ground=bits&1,dash=bits&2,disabled=bits&4;check(Committed(ground,dash,disabled,600,1000,1000,300,.9,1)==(ground&&!dash&&!disabled));}
 check(Committed(true,false,false,500,1000,300,300,.85,.5));check(!Committed(true,false,false,499,1000,1000,300,1,1));check(!Committed(true,false,false,600,1000,299,300,1,1));check(!Committed(true,false,false,600,1000,1000,300,.849,1));check(!Committed(true,false,false,600,1000,1000,300,1,.49));
 check(!Committed(true,false,false,0,1000,1000,300,1,1));check(!Committed(true,false,false,600,1000,1000,300,-1,1));check(!Committed(true,false,false,600,1000,1000,300,1,0));
 auto nan=std::numeric_limits<double>::quiet_NaN();check(!Committed(true,false,false,nan,1000,1000,300,1,1));check(!Committed(true,false,false,600,1000,1000,300,nan,1));
 for(int i=0;i<=1000;++i){auto p=Wake(i/1000.f*.81f,.5f,.81f);check(std::isfinite(p.Dip+p.Lift));check(p.Dip>=0&&p.Dip<=1&&p.Lift>=0&&p.Lift<=1);check((-4*p.Dip+3*p.Lift)*1.25f>=-5&&(-4*p.Dip+3*p.Lift)*1.25f<=3.75f);}
 check(Wake(0,.5f,.81f).Dip==0);check(Wake(.5f,.5f,.81f).Lift==1);check(Wake(.81f,.5f,.81f).Lift==0);check(Wake(-1,.5f,.81f).Lift==0);check(Wake(float(nan),.5f,.81f).Lift==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"refund_implemented\":false,\"scope\":\"cosmetic pursuit and contact pose\"}";}
