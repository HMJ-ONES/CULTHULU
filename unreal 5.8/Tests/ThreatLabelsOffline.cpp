#include "../Source/CultUlhu/Private/CultThreatLabels.h"
#include "../Source/CultUlhu/Private/CultDiskTiming.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main() {
 using namespace CultThreatLabels;
 using namespace CultDiskTiming;
 assert(InitialAge(.1f,-1.f,5.)==.1f);
 assert(InitialAge(.1f,5.f,4.95)==.1f);
 assert(InitialAge(.1f,5.f,5.04)==.1f);
 assert(InitialAge(.1f,5.f,5.5)==.5f);
 for(float dt:{1.f/30,1.f/60,1.f/120,.25f}){
  const float age=InitialAge(.05f,42.f,42.15);
  assert(std::abs(age-.15f)<.00001f);
  assert(FirstStep(dt,0.f)==0.f);
  assert(FirstStep(dt,dt*2)==dt);
  assert(FirstStep(dt,dt*.5f)==dt*.5f);
  assert(FirstStep(dt,-dt)==0.f);
 }
 assert(Priority(true,true)<Priority(true,false));
 assert(Priority(true,false)<Priority(false,true));
 assert(Priority(true,false,true)<Priority(true,true));
 assert(Priority(false,false,true)==Priority(false,false));
 int shown=0,hidden=0;
 for(float S:{.55f,.8f,1.f,1.2f,1.6f,2.f}) {
  const float Top=100*S,Bottom=600*S;
  FAnchor projected{300*S,200*S};
  assert(AnchorDisk(projected,true,true,800*S,450*S,S,Top,Bottom));
  assert(projected.X==300*S&&projected.Y==200*S);
  for(bool visible:{false,true}) {
   FAnchor off{0,Bottom+S};
   assert(!AnchorDisk(off,visible,false,800*S,450*S,S,Top,Bottom));
   assert(AnchorDisk(off,visible,true,800*S,450*S,S,Top,Bottom));
   assert(off.X==800*S&&off.Y<450*S-100*S);
   FAnchor second=off;
   assert(Place(second,&off,S,Top,Bottom)&&!Overlaps(second,off,S));
   off={0,Bottom+S};
   assert(!AnchorDisk(off,visible,true,800*S,150*S,S,Top,Bottom));
  }
  for(int Y=100;Y<=600;Y+=5) {
   FAnchor First{500*S,Y*S};
   assert(Place(First,nullptr,S,Top,Bottom));
   for(int DY=-35;DY<=35;++DY) for(int DX:{-110,-80,0,80,110}) {
    FAnchor Next{First.X+DX*S,First.Y+DY*S};
    const float Original=Next.Y;
    if(Place(Next,&First,S,Top,Bottom)) {
     ++shown;
     assert(!Overlaps(First,Next,S));
     assert(Next.Y>=Top&&Next.Y<=Bottom&&std::abs(Original-Next.Y)<=32*S+.01f);
     if(std::abs(DX)>=110) assert(Next.Y==Original);
    } else {
     ++hidden;
     assert(DY!=0);
    }
   }
  }
  FAnchor First{100*S,Top},Next=First;
  assert(!Place(Next,&First,S,Top,Top+20*S));
 }
 std::printf("%d placed, %d suppressed near edges\n",shown,hidden);
}
