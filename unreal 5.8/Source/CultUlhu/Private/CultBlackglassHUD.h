#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>

// Portable tactical layout/cache policy; tested without Unreal or a renderer.
namespace CultBlackglass {
struct FStamp {
 std::uint64_t World=0,Arena=0,Level=0;
 bool operator==(const FStamp& B)const{return World==B.World&&Arena==B.Arena&&Level==B.Level;}
};
struct FBoundsPolicy {
 FStamp Stored;bool Built=false,Dirty=true;
 bool NeedsRefresh(FStamp Key)const{return !Built||Dirty||!(Stored==Key);}
 void Invalidate(){Dirty=true;}
 void Commit(FStamp Key){Stored=Key;Built=true;Dirty=false;}
};
struct FRect {float X=0,Y=0,W=0,H=0;};
inline bool Intersects(FRect A,FRect B){return A.X<B.X+B.W&&A.X+A.W>B.X&&A.Y<B.Y+B.H&&A.Y+A.H>B.Y;}
struct FLayout {
 float Map=0,MapX=0,MapY=0,FeedY=0,TabX=0,TabY=0;
 int Rows=0;bool Compact=false,StackLegend=false,TabFallback=false;
 FRect Score,Frame;
};
inline FLayout Layout(float W,float H,float S,float CombatTop,float FeedRow,bool Eliminations,float TabWidth,float TabHeight) {
 FLayout L;L.Map=std::clamp(CombatTop-88*S-48*S,80*S,205*S);L.MapX=W-L.Map-24*S;L.MapY=88*S;
 L.Score={W*.5f-205*S,12*S,410*S,64*S};L.Frame={L.MapX-8*S,L.MapY-8*S,L.Map+16*S,L.Map+52*S};
 L.FeedY=L.MapY+L.Map+56*S;
 L.Rows=std::clamp(int(std::floor((CombatTop-12*S-L.FeedY)/std::max(FeedRow,1.f))),0,H<500?1:3);
 L.Compact=L.Rows==0&&Eliminations;L.StackLegend=L.Map<150*S;
 // Above the map, so TAB never shares the compact elimination row.
 L.TabX=L.MapX+L.Map-TabWidth;L.TabY=L.MapY-12*S-TabHeight;
 if(Intersects({L.TabX,L.TabY,TabWidth,TabHeight},L.Score)) {
  L.TabY=L.MapY+L.Map+44*S-TabHeight;L.TabFallback=true;
 }
 return L;
}
}
