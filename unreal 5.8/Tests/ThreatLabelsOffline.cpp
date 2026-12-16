#include "../Source/CultUlhu/Private/CultThreatLabels.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

int main() {
 using namespace CultThreatLabels;
 assert(Priority(true,true)<Priority(true,false));
 assert(Priority(true,false)<Priority(false,true));
 int shown=0,hidden=0;
 for(float S:{.55f,.8f,1.f,1.2f,1.6f,2.f}) {
  const float Top=100*S,Bottom=600*S;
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
