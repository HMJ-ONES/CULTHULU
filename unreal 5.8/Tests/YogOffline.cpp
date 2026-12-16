#include "../Source/CultUlhu/Private/CultYogPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultYog;int n=0;auto check=[&](bool b){assert(b);++n;};
 check(Pull(0,1200)==0);check(Pull(100,1200)==0);check(Pull(180,1200)==0);check(Pull(300,1200)==120);check(Pull(1380,1200)==1200);check(Pull(3000,1200)==1200);check(Pull(300,0)==0);check(Pull(-1,1200)==0);check(Pull(300,-1)==0);
 auto nan=std::numeric_limits<double>::quiet_NaN();check(Pull(nan,1200)==0);check(Pull(300,nan)==0);
 for(int d=0;d<=10000;d+=5)for(int b=0;b<=1500;b+=50){double v=Pull(d,b);check(v>=0&&v<=std::min(d,b));check(v<=std::max(0.,d-Lip));check(d<=Lip?v==0:d-v>=Lip);}
 check(RiftSignal!=GateRimSignal&&RiftSignal>6);
 check(RiftScale(0)==.5f&&RiftScale(1)==.5f&&RiftScale(2)==.5f);
 check(RiftScale(float(nan))==.5f&&std::abs(RiftScale(RiftPeak)-1)<1e-6);
 double original=0,folded=0;
 for(int i=0;i<10000;++i){
  const float t=std::sqrt((i+.5f)/10000.f);
  const float scale=RiftScale(t);
  check(scale>=.5f&&scale<=1.f);
  original+=1-.5*t; folded+=scale;
 }
 check(std::abs(original-folded)/10000<1e-5);
 const float foldContact=.5f/.81f;
 check(std::abs(Phase(foldContact,foldContact,.5f)-.5f)<1e-6);
 float last=-1;const float contact=.85f/1.32f;for(int i=0;i<=1000;++i){float x=Phase(i/1000.f,contact,.5f);check(x>=last&&x>=0&&x<=1);last=x;}
 check(std::abs(Phase(contact,contact,.5f)-.5f)<1e-6);check(Phase(-1,contact,.5f)==0);check(Phase(2,contact,.5f)==1);check(Phase(float(nan),contact,.5f)==0);check(GateRimSignal>6&&Lip==180);
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"lip_cm\":180,\"max_pull_cm\":1200,\"never_increases_baseline\":true}";}
