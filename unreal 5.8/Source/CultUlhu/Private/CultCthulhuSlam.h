#pragma once
#include "CoreMinimal.h"
class ACultUlhuPlayerPawn;
class AActor;
namespace CultCthulhu {
 bool Enabled(const ACultUlhuPlayerPawn* Owner);
 void ConfirmedShove(ACultUlhuPlayerPawn* Owner,AActor* Target,FVector LockedImpact,float Before,float After);
}
