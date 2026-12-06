#pragma once
#include "CoreMinimal.h"

namespace CultViewHands {
// Serialized Side is a bone LABEL, not an anatomical or camera-space side.
// Use the same explicit labels for future bakes; unknown limbs stay unclassified.
inline int32 LabelSide(const FString& Name) {
 if(Name.Contains(TEXT("scimitar"))) {
  if(Name.EndsWith(TEXT("005"))||Name.EndsWith(TEXT("008"))) return -1;
  if(Name.EndsWith(TEXT("006"))||Name.EndsWith(TEXT("009"))) return 1;
  return 0;
 }
 if(Name.Contains(TEXT("left"))||Name.EndsWith(TEXT("_l"))||Name.Contains(TEXT(".l"))||Name.Contains(TEXT("_l_"))) return -1;
 if(Name.Contains(TEXT("right"))||Name.EndsWith(TEXT("_r"))||Name.Contains(TEXT(".r"))||Name.Contains(TEXT("_r_"))) return 1;
 return 0;
}
inline int32 AnatomicalSide(const FString& SourceAsset,int32 SerializedLabelSide) {
#define CULT_VIEW_HAND_SOURCE(Asset,Polarity) if(SourceAsset==TEXT(Asset)) return SerializedLabelSide*Polarity;
#include "CultViewHandSources.inl"
#undef CULT_VIEW_HAND_SOURCE
 // Unreviewed imported anatomy retains its existing presentation. Do not infer
 // physical handedness from a camera view, an animated pose or a character ID.
 return SerializedLabelSide;
}
}
