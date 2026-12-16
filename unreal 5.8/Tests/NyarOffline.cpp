#include "../Source/CultUlhu/Private/CultNyarPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultNyar;int n=0;auto check=[&](bool b){assert(b);++n;};
 check(Live(true,10,10,10.5,10.56));check(!Live(false,10.1,10,10.5,10.56));check(!Live(true,9.9,10,10.5,10.56));check(!Live(true,10.56,10,10.5,10.56));check(!Live(true,10.1,10,10,10.56));check(!Live(true,10.1,10,10.5,12));
 check(Fresh(10.44,10.5));check(!Fresh(10.45,10.5));check(!Fresh(10.5,10.5));check(!Fresh(10.6,10.5));
 auto nan=std::numeric_limits<double>::quiet_NaN();check(!Live(true,nan,10,10.5,10.56));check(!Fresh(nan,10.5));check(Weight(10.56,10,10.5,10.56)==0);
 check(std::abs(Weight(10.5,10,10.5,10.56)-.8f)<1e-6);check(Weight(10.54,10,10.5,10.56)<Weight(10.51,10,10.5,10.56));
 float last=-1;for(int i=0;i<=1000;++i){float x=i/1000.f;auto phase=Phase(x,.5f/.81f);check(std::isfinite(phase)&&phase>=0&&phase<=1&&phase>=last);last=phase;auto w=Weight(10+x*.56,10,10.5,10.56);check(std::isfinite(w)&&w>=0&&w<=.800001f);}
 check(std::abs(Phase(.5f/.81f,.5f/.81f)-.23f)<1e-6);check(Phase(0,.5f)==0&&Phase(1,.5f)==1);
 // A missing model can become ready before the cutoff. A backwards
 // server clock correction must never reopen the copy window.
 double shown=10.;
 check(!CanCopy(false,false,shown,10.5));
 shown=Advance(shown,10.24);
 check(CanCopy(false,true,shown,10.5));
 check(!CanCopy(true,true,shown,10.5));
 shown=Advance(shown,10.48);
 shown=Advance(shown,10.30);
 check(!CanCopy(false,true,shown,10.5));
 shown=Advance(shown,10.57);
 check(!Live(true,Advance(shown,10.2),10,10.5,10.56));
 check(Advance(shown,nan)==shown);
 // Snapshot arriving after contact can never construct a likeness.
 for(int i=0;i<100;++i){double now=10.5+i*.001;check(!Fresh(now,10.5));}
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"ghost_end_seconds\":0.56,\"late_spawn_allowed\":false}";}
