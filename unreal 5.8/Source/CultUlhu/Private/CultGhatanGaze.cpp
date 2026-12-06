#include "CultGhatanGaze.h"
#include "CultGhatanPolicy.h"
#include "CultUlhuPlayerPawn.h"
#include "CultMatchDirector.h"
#include "CultSkillAttack.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
namespace CultGhatan {
float GazeDuration(ACultUlhuPlayerPawn* Source,AActor* Target,FVector Flight,float Base){
 auto* Defender=Cast<ACultUlhuPlayerPawn>(Target);
 if(!Source||!Source->HasAuthority()||Source->GetCharacterId()!=TEXT("ghatanothoa")||!Defender||Defender->MatchDead()||!ACultSkillAttack::Enemy(Source,Defender))return Base;
 const auto* Match=ACultMatchDirector::Find(Source->GetWorld());
 if(!Match||Match->Mode()!=ECultPlayMode::Domination||!Match->CanAct(Source)||!Match->Fighter(Defender))return Base;
 FVector Forward=FVector::ZeroVector;bool Trusted=false;
 if(Defender->IsBot()) {
  if(IsValid(Defender->GetBotAim())) {Forward=Defender->AimRotation().Vector();Trusted=true;}
 } else if(const auto* Controller=Defender->GetController()) {
  // UE ServerMove_PerformMovement sets this from accepted ClientControlRotation.
  // Combat-input NetworkAimDirection can be stale after a defender turns.
  if(Defender->IsLocallyControlled()) Trusted=true;
  else if(const auto* Movement=Defender->GetCharacterMovement();Movement&&Movement->HasPredictionData_Server()) {
   const auto* Data=Movement->GetPredictionData_Server_Character();
   Trusted=Data&&Fresh(Source->GetWorld()->GetTimeSeconds(),Data->ServerTimeStampLastServerMove);
  }
  Forward=Controller->GetControlRotation().Vector();
 }
 return Duration(Base,Trusted,Forward.X,Forward.Y,Flight.X,Flight.Y);
}
}
