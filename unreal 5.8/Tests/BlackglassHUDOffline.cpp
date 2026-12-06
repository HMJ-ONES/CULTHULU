#include "../Source/CultUlhu/Private/CultBlackglassHUD.h"
#include <cassert>
#include <cstdio>
using namespace CultBlackglass;
int main() {
 int layouts=0,compact=0,stacked=0;
 const float Views[][2]={{640,360},{640,480},{800,600},{1024,576},{1280,720},{1920,1080},{2560,1440},{3440,1440},{900,1600},{512,512}};
 for(const auto& V:Views) for(float Reserve:{150.f,220.f,280.f}) for(bool Eliminations:{false,true}) {
  const float W=V[0],H=V[1],S=std::clamp(std::min(W/1600.f,H/900.f),.55f,2.f),Top=H-Reserve*S,Row=28*S;
  const auto L=Layout(W,H,S,Top,Row,Eliminations,96*S,12*S);
  assert(L.MapX>=0&&L.Frame.X+L.Frame.W<=W&&L.Frame.Y+L.Frame.H<=Top+.01f);
  assert(!Intersects(L.Score,L.Frame));
  const FRect Tab{L.TabX,L.TabY,96*S,12*S};assert(!Intersects(Tab,L.Score)&&!Intersects(Tab,{L.MapX,L.MapY,L.Map,L.Map}));
  const float CopyRight=34*S+std::min(740*S,L.MapX-58*S);assert(CopyRight+16*S<=L.Frame.X+.01f);
  const int OriginalRows=std::clamp(int(std::floor((Top-12*S-(88*S+L.Map+56*S))/Row)),0,H<500?1:3);
  assert(L.Rows==OriginalRows&&L.Compact==(OriginalRows==0&&Eliminations));
  if(L.Compact) {
   const FRect Feed{L.MapX-8*S,L.MapY+L.Map+5*S,L.Map+16*S,Row-2*S};assert(!Intersects(Tab,Feed));++compact;
  } else if(L.Rows>0) assert(L.FeedY+L.Rows*Row<=Top-12*S+.01f);
  if(L.StackLegend) {assert(L.Map>=80*S);assert(L.MapY+L.Map+23*S+14*S<=L.Frame.Y+L.Frame.H);++stacked;}
  ++layouts;
 }
 // Two-row legend under severe ability-panel pressure, both with and without
 // the elimination fallback. Preserve complete labels rather than truncating.
 for(bool Eliminations:{false,true}) {
  const float S=.55f;const auto L=Layout(640,360,S,214*S,28*S,Eliminations,96*S,12*S);
  assert(L.StackLegend&&L.Rows==0&&L.Compact==Eliminations);
  assert(L.Frame.Y+L.Frame.H<=214*S+.01f);
  assert(L.MapY+L.Map+23*S+14*S<=L.Frame.Y+L.Frame.H);
  ++layouts;++stacked;if(L.Compact)++compact;
 }
 // Measured caption fallback for a tiny render target; the rest of the combat
 // HUD is intentionally outside this layout contract at320px width.
 const auto Tiny=Layout(320,240,.55f,190,28*.55f,true,96*.55f,12*.55f);
 assert(Tiny.TabFallback&&Tiny.Compact);
 assert(!Intersects({Tiny.TabX,Tiny.TabY,96*.55f,12*.55f},{Tiny.MapX-8*.55f,Tiny.MapY+Tiny.Map+5*.55f,Tiny.Map+16*.55f,26*.55f}));
 // An empty/loading arena is a committed fallback, not a frame-by-frame scan.
 FBoundsPolicy Cache;FStamp A{1,2,3};assert(Cache.NeedsRefresh(A));Cache.Commit(A);
 int scans=1;for(int I=0;I<10000;++I) if(Cache.NeedsRefresh(A)){++scans;Cache.Commit(A);}assert(scans==1);
 for(auto Key:{FStamp{9,2,3},FStamp{1,9,3},FStamp{1,2,9}}) assert(Cache.NeedsRefresh(Key));
 Cache.Invalidate();assert(Cache.NeedsRefresh(A));Cache.Commit(A);assert(!Cache.NeedsRefresh(A));
 std::printf("{\"passed\":true,\"layout_cases\":%d,\"compact_cases\":%d,\"stacked_legend_cases\":%d,\"tiny_caption_fallback\":true,\"unchanged_key_reads\":10000,\"unchanged_key_rebuilds\":0,\"identity_dimensions_tested\":3,\"event_invalidation\":true}\n",layouts,compact,stacked);
}
