#pragma once
#include <cmath>

namespace CultThreatLabels {
struct FAnchor { float X,Y; };

inline int Priority(bool Enemy,bool NearPlayer) {
 return Enemy?(NearPlayer?0:1):2;
}

inline bool Overlaps(FAnchor A,FAnchor B,float Scale) {
 return std::abs(A.X-B.X)<108.f*Scale&&std::abs(A.Y-B.Y)<30.f*Scale;
}

// Keep the earlier threat anchored. Move the second by at most one row
// from its projection and leave it out if neither side has room.
inline bool Place(FAnchor& Label,const FAnchor* First,float Scale,float Top,float Bottom) {
 if(Label.Y<Top||Label.Y>Bottom) return false;
 if(!First||!Overlaps(Label,*First,Scale)) return true;
 const float Gap=32.f*Scale;
 float Y=First->Y+(Label.Y>First->Y?Gap:-Gap);
 if(Y<Top||Y>Bottom) Y=First->Y+(Y<Top?Gap:-Gap);
 if(Y<Top||Y>Bottom||std::abs(Y-Label.Y)>Gap+.01f) return false;
 Label.Y=Y;
 return true;
}
}
