#include "CultYigFork.h"
#include "CultYigPolicy.h"
#include "CultUlhuPlayerPawn.h"
#include "CultSkillAttack.h"
#include "CultChaosShield.h"
#include "CultMatchUnit.h"
#include "CultPopulation.h"
#include "Engine/World.h"
#include "EngineUtils.h"
namespace CultYig {
namespace {
bool FriendlyBody(AActor* Source,AActor* Other){
 if(auto* Guard=Cast<ACultSkillAttack>(Other))return Guard->IsGuarding()&&(Guard->GetOwner()==Source||(ACultSkillAttack::Alive(Guard->GetOwner())&&!ACultSkillAttack::Enemy(Source,Guard->GetOwner())));
 const auto* Unit=Cast<ACultMatchUnit>(Other);const bool Body=Cast<ACultUlhuPlayerPawn>(Other)||Cast<ACultPopulation>(Other)||(Unit&&!Unit->IsStructure());
 return Body&&ACultSkillAttack::Alive(Other)&&!ACultSkillAttack::Enemy(Source,Other);
}
}
bool ForkStart(ACultUlhuPlayerPawn* Pawn,FVector Origin,FVector Candidate,float Radius,FVector& Result){
 Result=Origin;if(!IsValid(Pawn)||!Pawn->HasAuthority()||Origin.ContainsNaN()||Candidate.ContainsNaN()||!FMath::IsFinite(Radius)||Radius<=0)return false;
 auto* World=Pawn->GetWorld();const auto Shape=FCollisionShape::MakeSphere(Radius);
 FCollisionQueryParams Query(SCENE_QUERY_STAT(YigForkMuzzle),false,Pawn);
 for(TActorIterator<AActor> It(World);It;++It)if(FriendlyBody(Pawn,*It))Query.AddIgnoredActor(*It);
 FHitResult Shield;
 if(World->OverlapBlockingTestByChannel(Origin,FQuat::Identity,ECC_Visibility,Shape,Query)||ACultChaosShield::FirstHostile(World,Pawn,Origin,Origin,Shape,FQuat::Identity,Shield))return false;
 FHitResult Wall;const bool WallHit=World->SweepSingleByChannel(Wall,Origin,Candidate,FQuat::Identity,ECC_Visibility,Shape,Query);
 const bool ShieldHit=ACultChaosShield::FirstHostile(World,Pawn,Origin,Candidate,Shape,FQuat::Identity,Shield);
 if(!WallHit&&!ShieldHit){
  if(World->OverlapBlockingTestByChannel(Candidate,FQuat::Identity,ECC_Visibility,Shape,Query)||ACultChaosShield::FirstHostile(World,Pawn,Candidate,Candidate,Shape,FQuat::Identity,Shield))return false;
  Result=Candidate;return true;
 }
 const float Fraction=WallHit&&ShieldHit?FMath::Min(Wall.Time,Shield.Time):WallHit?Wall.Time:Shield.Time;
 const FVector Delta=Candidate-Origin;const float Length=Delta.Size();
 const float Tucked=Offset(true,true,Length,Fraction);if(Tucked<0)return false;
 Result=Origin+Delta.GetSafeNormal()*Tucked;
 // Recheck the shortened segment/end without erasing the blocker or wall-ignore grace.
 FHitResult Verify;
 if(World->OverlapBlockingTestByChannel(Result,FQuat::Identity,ECC_Visibility,Shape,Query)||World->SweepSingleByChannel(Verify,Origin,Result,FQuat::Identity,ECC_Visibility,Shape,Query)||ACultChaosShield::FirstHostile(World,Pawn,Origin,Result,Shape,FQuat::Identity,Verify))return false;
 return true;
}
}
