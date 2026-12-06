#include "CultHydraBrine.h"
#include "CultHydraPolicy.h"
#include "CultUlhuPlayerPawn.h"
#include "CultMatchDirector.h"
#include "CultAbilityFX.h"
namespace CultHydra {
float ShareUnused(ACultUlhuPlayerPawn* Source,ACultUlhuPlayerPawn* Ally,float Budget,float Actual,bool UnderPressure){
 if(!IsValid(Source)||!Source->HasAuthority()||Source->GetCharacterId()!=TEXT("mother_hydra")||!IsValid(Ally)||Ally==Source||Source->MatchDead()||Ally->MatchDead()||Source->GetHealth()<=0||Ally->GetHealth()<=0||Source->GetFaction()!=Ally->GetFaction())return 0;
 const auto* Match=ACultMatchDirector::Find(Source->GetWorld());
 if(!Match||Match->Mode()!=ECultPlayMode::Domination||!Match->CanAct(Source)||!Match->Fighter(Ally))return 0;
 const float Before=Source->GetHealth();
 const float Amount=Request(true,Budget,Actual,Source->GetMaxHealth()-Before,Source->GetMaxHealth()*(UnderPressure?.045f:.105f));
 if(Amount<=0)return 0;
 Source->HealMatch(Amount);
 const float Gained=FMath::Clamp(Source->GetHealth()-Before,0.f,Amount);
 if(Gained>0) Source->EmitAbilityBurst(uint8(CultAbilityFX::ELook::Mend),uint8(CultAbilityFX::EEvent::Recovery),Source->GetActorLocation(),FVector::UpVector,125.f);
 return Gained;
}
}
