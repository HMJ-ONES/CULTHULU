#pragma once
#include "CoreMinimal.h"
class UWorld;
enum class ECultCombatCue : uint8 { Hit,Kill,Dash,Evade,Hurt,GateCannon,Barrier,Shatter,SealContest,SuddenDeath,Rift,Nightmare,Renewal,NeedleTurn,Remedy,Brine,Wake,BroodSurge,Count };
void PlayCultCombatCue(UWorld* World,ECultCombatCue Kind,float Volume=.24f);
