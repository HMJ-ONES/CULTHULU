#pragma once
#include "CoreMinimal.h"
class ACultUlhuPlayerPawn;
class AActor;
namespace CultCthulhu {
 bool Enabled(const ACultUlhuPlayerPawn* Owner);
 float NightmareDuration(ACultUlhuPlayerPawn* Owner,AActor* Target,float Base);
 void ConfirmedShove(ACultUlhuPlayerPawn* Owner,AActor* Target,FVector LockedImpact,float Before,float After);
}
