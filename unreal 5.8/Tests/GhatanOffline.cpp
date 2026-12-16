#include "../Source/CultUlhu/Private/CultGhatanPolicy.h"
#include "../Source/CultUlhu/Private/CultDiskTiming.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultGhatan;int n=0;auto check=[&](bool v){assert(v);++n;};
 check(Duration(1.25f,true,1,0,-1,0)==1.25f);check(Duration(1.25f,true,-1,0,-1,0)==.65f);check(Duration(1.25f,true,0,1,-1,0)==.65f);
 for(int gap=0;gap<=500;++gap) {
  check(Warn(true,gap,160,85,1,0)==(gap<=245));
  check(!Warn(false,gap,160,85,1,0));
  check(!Warn(true,gap,160,85,0,0));
 }
 check(!Warn(true,std::numeric_limits<double>::quiet_NaN(),100,100,0,1));
 check(!Warn(true,0,0,100,1,0));
 for(int bearing=0;bearing<360;bearing+=3)for(int angle=0;angle<=180;++angle){double r=bearing*3.141592653589793/180,a=(bearing+angle)*3.141592653589793/180;check(Averted(cos(a),sin(a),-cos(r),-sin(r))==(angle>60));float v=Duration(1.25f,true,cos(a),sin(a),-cos(r),-sin(r));check(v==(angle>60?.65f:1.25f));check(Duration(1.25f,false,cos(a),sin(a),-cos(r),-sin(r))==1.25f);}
 check(Duration(.4f,true,-1,0,-1,0)==.4f);check(Duration(1.25f,true,0,0,-1,0)==1.25f);check(Duration(1.25f,true,1,0,0,0)==1.25f);
 auto nan=std::numeric_limits<double>::quiet_NaN();check(Duration(1.25f,true,nan,0,-1,0)==1.25f);check(Duration(1.25f,true,1,0,nan,0)==1.25f);
 check(!Averted(nan,1,1,0)&&!Averted(1,0,0,0)&&!Averted(0,0,1,0));
 // Gaze uses the same initial server clock as a disk. A late spawn
 // never grants a second charge interval, even during a frame hitch.
 for(int transit=0;transit<=500;++transit) {
  const float age=CultDiskTiming::InitialAge(.02f,10.f,10.02+transit/1000.);
  check(std::abs(age-(.02f+transit/1000.f))<.000001f);
  check((age<.34f)==(transit<320));
  check(CultDiskTiming::FirstStep(.25f,0)==0);
 }
 check(Fresh(10,9.8));check(!Fresh(10,9.6));check(!Fresh(10,11));check(!Fresh(0,0));check(!Fresh(nan,1));
 for(int i=0;i<=1000;++i){auto pose=Pose(i/1000.f*.65f,.34f,.65f);check(pose.Gather>=0&&pose.Gather<=1&&pose.Settle>=0&&pose.Settle<=1);check(std::isfinite(pose.Gather+pose.Settle));}
 check(Pose(.28f,.34f,.65f).Gather==1);check(Pose(.33f,.34f,.65f).Gather==1);check(Pose(.34f,.34f,.65f).Gather==1);check(Pose(.34f,.34f,.65f).Settle==0);check(Pose(.65f,.34f,.65f).Settle==0);check(Pose(-1,.34f,.65f).Gather==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"facing_base_seconds\":1.25,\"averted_base_seconds\":0.65}";}
