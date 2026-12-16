#include "../Source/CultUlhu/Private/CultDagonPolicy.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultDagon;int checks=0;auto check=[&](bool v){assert(v);++checks;};
 for(int hp=0;hp<=1000;++hp) {
  float total=0;
  for(int rib=0;rib<4;++rib) {
   const float fill=ShellFill(hp,1000,rib);
   check(fill>=0&&fill<=1);
   check(rib==0||fill==0||ShellFill(hp,1000,rib-1)==1);
   total+=fill;
  }
  check(std::abs(total-4.f*hp/1000)<1e-6);
 }
 check(ShellFill(-1,100,0)==0&&ShellFill(999,100,3)==1);
 check(ShellFill(1,0,0)==0&&ShellFill(1,1,4)==0);
 check(ShellFill(std::numeric_limits<float>::quiet_NaN(),1,0)==0);
 for(int yaw=0;yaw<360;yaw+=5)for(int pitch=-90;pitch<=90;pitch+=5){double y=yaw*3.141592653589793/180,p=pitch*3.141592653589793/180;auto b=Basis({cos(p)*cos(y),cos(p)*sin(y),sin(p)});check(std::abs(Dot(b.X,b.Y))<1e-7);check(std::abs(Dot(b.X,b.Z))<1e-7);check(std::abs(Dot(b.Y,b.Z))<1e-7);check(std::abs(Dot(b.Z,b.Z)-1)<1e-7);for(int axis=0;axis<3;++axis){auto dir=axis==0?b.X:axis==1?b.Y:b.Z;double limit=axis==1?105:45;V inside=dir,outside=dir;for(int i=0;i<3;++i){inside[i]*=limit-.001;outside[i]*=limit+.001;}check(Contains(inside,b));check(!Contains(outside,b));}}
 for(auto a:{V{0,0,0},V{0,0,1},V{0,0,-1},V{std::numeric_limits<double>::quiet_NaN(),0,0}}){auto b=Basis(a);check(std::isfinite(Dot(b.X,b.X)));check(std::abs(Dot(b.Y,b.Y)-1)<1e-7);}
 auto b=Basis({1,0,0});check(Contains({0,104,0},b));check(!Contains({0,0,46},b));check(!Contains({46,0,0},b));
 const float contact=.28f,duration=.59f;check(std::abs(Phase(contact/duration,contact/duration,.44f)-.44f)<1e-6);check(Phase(0,contact/duration,.44f)==0);check(Phase(1,contact/duration,.44f)==1);
 float last=-1;for(int i=0;i<=1000;++i){float x=i/1000.f;auto phase=Phase(x,contact/duration,.44f);check(phase>=last&&phase>=0&&phase<=1);last=phase;auto pose=Pose(x*duration,contact,duration);check(pose.Gather>=0&&pose.Gather<=1&&pose.Exhale>=0&&pose.Exhale<=1);check(!(pose.Gather>0&&pose.Exhale>0));}
 check(Pose(-1,contact,duration).Gather==0);check(Pose(1,contact,duration).Exhale==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<checks<<",\"half_extents_cm\":[45,105,45]}";
}
