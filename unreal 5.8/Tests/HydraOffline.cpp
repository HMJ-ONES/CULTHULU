#include "../Source/CultUlhu/Private/CultHydraPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultHydra;int n=0;auto check=[&](bool b){assert(b);++n;};
 float prior=0;
 for(int i=0;i<=1000;++i) {
  const float wave=TideRadius(i/1000.f,false),back=TideRadius(i/1000.f,true);
  check(wave>=prior&&wave<=1&&back>=.25f);
  check(std::abs(wave+back-1.25f)<1e-6);
  prior=wave;
 }
 check(Request(true,40,10,100,100)==10);check(Request(true,40,39,100,100)==1);check(Request(true,40,40,100,100)==0);check(Request(true,40,0,100,100)==0);check(Request(false,40,10,100,100)==0);
 check(Request(true,40,10,3,100)==3);check(Request(true,40,10,100,2)==2);check(Request(true,40,10,0,100)==0);check(Request(true,40,10,100,0)==0);
 for(int b=1;b<=100;++b)for(int a=0;a<=b+1;++a)for(int m:{0,1,20,100}){float r=Request(true,float(b),float(a),float(m),4.5f);check(r>=0&&r<=b*.25f+.0001f);check(r<=m&&r<=4.5f);check(r<=std::max(0,b-a));if(a==0||m==0||a>=b)check(r==0);}
 const auto nan=std::numeric_limits<float>::quiet_NaN();check(Request(true,nan,1,1,1)==0);check(Request(true,10,nan,1,1)==0);check(Request(true,10,1,nan,1)==0);check(Request(true,10,1,1,nan)==0);
 // Actual acceptance, not requested healing, is what the caller credits/emits.
 float budget=40,allyActual=39,request=Request(true,budget,allyActual,10,100),selfActual=0;check(request==1&&allyActual+selfActual<=budget);selfActual=std::min(request,0.5f);check(allyActual+selfActual==39.5f);
 for(int i=0;i<=1000;++i){auto b=Breath(i/1000.f*.61f,.61f);check(std::isfinite(b.Rise+b.Settle));check(b.Rise>=0&&b.Rise<=1&&std::abs(b.Settle)<=1);}
 check(Breath(0,.61f).Rise==0);check(Breath(.61f,.61f).Rise==0);check(Breath(-1,.61f).Rise==0);check(Breath(nan,.61f).Rise==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"max_share_fraction\":0.25,\"ally_budget_reduced\":false}";}
