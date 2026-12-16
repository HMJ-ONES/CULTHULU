#include "CultCthulhuSlam.h"
#include "CultCthulhuPolicy.h"
#include "CultUlhuPlayerPawn.h"
#include "CultUlhuGameInstance.h"
#include "CultMatchDirector.h"
#include "CultSkillAttack.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"
namespace CultCthulhu {
bool Enabled(const ACultUlhuPlayerPawn* P) {
 const auto* G=P?Cast<UCultUlhuGameInstance>(P->GetGameInstance()):nullptr;
 return P&&!P->MatchDead()&&P->GetCharacterId()==TEXT("cthulhu_avatar")&&G&&G->SelectedMode==ECultPlayMode::Domination&&!P->GetWorld()->GetName().Contains(TEXT("L_MainMenu"));
}
float NightmareDuration(ACultUlhuPlayerPawn* Owner,AActor* Target,float Base) {
 auto* Victim=Cast<ACultUlhuPlayerPawn>(Target);
 if(!Victim||!Enabled(Owner)||!Owner->HasAuthority()) return Base;
 const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());
 if(!Match||Match->Mode()!=ECultPlayMode::Domination||!Match->Fighter(Victim)) return Base;
 // Check at impact. One living teammate with a clear link suffices.
 const FVector From=Victim->GetActorLocation();
 for(const auto& F:Match->Fighters()) {
  auto* Ally=F.Pawn.Get();
  if(!Ally||Ally==Victim||F.Team!=Victim->GetFaction()||!Match->CanAct(Ally)) continue;
  const FVector To=Ally->GetActorLocation();
  if(FVector::DistSquared(From,To)>FMath::Square(SupportRadius)) continue;
  FCollisionQueryParams Query(SCENE_QUERY_STAT(NightmareSupport),false,Victim);
  Query.AddIgnoredActor(Ally);
  if(!Owner->GetWorld()->LineTraceTestByChannel(From,To,ECC_Visibility,Query)) return FearSeconds(Base,true);
 }
 return FearSeconds(Base,false);
}
void ConfirmedShove(ACultUlhuPlayerPawn* P,AActor* Target,FVector LockedImpact,float Before,float After) {
 auto* T=Cast<ACultUlhuPlayerPawn>(Target);if(!P||!T)return;
 auto* Move=T->GetCharacterMovement();auto* Capsule=T->GetCapsuleComponent();
 if(!Eligible(P->HasAuthority(),Enabled(P),ACultSkillAttack::Enemy(P,T),!T->MatchDead(),T->IsEvading(),Move&&Move->IsMovingOnGround(),Before,After))return;
 const auto* Match=ACultMatchDirector::Find(P->GetWorld());
 if(!Match||Match->Mode()!=ECultPlayMode::Domination||!Match->CanAct(P)||!Match->Fighter(T))return;
 if(!Capsule||Move->UpdatedComponent.Get()!=Capsule||Capsule->GetCollisionEnabled()==ECollisionEnabled::NoCollision||!Move->CurrentFloor.IsWalkableFloor()||Move->CurrentFloor.HitResult.bStartPenetrating)return;
 const FVector Outward=T->FeetLocation()-LockedImpact;
 const auto N=Nudge(float(Outward.X),float(Outward.Y));
 if(N.X==0&&N.Y==0)return; // no arbitrary direction at exact center
 const FVector Delta(N.X,N.Y,0);
 if(!Move->ConstrainDirectionToPlane(Delta).Equals(Delta,.001))return;
 const FVector Start=T->GetActorLocation(),End=Start+Delta;
 FCollisionQueryParams Q(SCENE_QUERY_STAT(CthulhuShove),false,T);
 const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
 FHitResult Path;
 // Reject blocked/penetrating paths before SafeMove can depenetrate. No wall
 // sliding, teleport, launch, velocity impulse or added movement mode change.
 if(P->GetWorld()->SweepSingleByChannel(Path,Start,End,T->GetActorQuat(),Capsule->GetCollisionObjectType(),Shape,Q))return;
 FHitResult Support;
 if(!P->GetWorld()->SweepSingleByObjectType(Support,End+FVector(0,0,4),End-FVector(0,0,8),T->GetActorQuat(),FCollisionObjectQueryParams(ECC_WorldStatic),Shape,Q))return;
 if(Support.bStartPenetrating||!Move->IsWalkable(Support)||Support.GetComponent()!=Move->CurrentFloor.HitResult.GetComponent()||FMath::Abs(Support.ImpactPoint.Z-Move->CurrentFloor.HitResult.ImpactPoint.Z)>2)return;
 FHitResult Hit;Move->SafeMoveUpdatedComponent(Delta,T->GetActorQuat(),true,Hit);
 T->ForceNetUpdate();
}
}
