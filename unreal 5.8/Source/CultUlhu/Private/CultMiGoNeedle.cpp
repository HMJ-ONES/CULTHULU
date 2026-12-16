#include "CultSkillAttack.h"
#include "CultMiGoPolicy.h"
#include "CultAbilityFX.h"
#include "CultChaosShield.h"
#include "CultUlhuPlayerPawn.h"
#include "CultMatchUnit.h"
#include "CultPopulation.h"
#include "CultFeralBeast.h"
#include "CultDestructible.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
bool ACultSkillAttack::TryNeedleBank(const FHitResult& Contact) {
 if(!Contact.bBlockingHit||Contact.Location.ContainsNaN()||!HasAuthority()||!bNeedleBank||Shape!=EShape::Bolt||Gravity!=0||WardLocked||RockExtents.X>0)return false;
 auto* Surface=Contact.GetComponent();auto* Other=Contact.GetActor();
 if(!Surface||!Other)return false;
 const FVector Normal=Contact.ImpactNormal.GetSafeNormal(),Flight=Direction.GetSafeNormal();
 if(Normal.IsNearlyZero()||Flight.IsNearlyZero()||Normal.ContainsNaN()||Flight.ContainsNaN())return false;
 const bool Actor=Cast<ACultChaosShield>(Other)||Cast<ACultSkillAttack>(Other)||Cast<ACultUlhuPlayerPawn>(Other)||Cast<ACultMatchUnit>(Other)||Cast<ACultPopulation>(Other)||Cast<ACultFeralBeast>(Other)||Cast<ACultDestructible>(Other);
 // BuildArena constructs fixed cover as Movable for runtime assembly. Only
 // tagged, unticked arena mesh roots qualify; never arbitrary movable props.
 const auto* Arena=Cast<AStaticMeshActor>(Other);
 const bool FixedArena=Arena&&Arena->ActorHasTag(TEXT("MatchArena"))&&(!Arena->PrimaryActorTick.bCanEverTick||!Arena->IsActorTickEnabled())&&Arena->GetStaticMeshComponent()==Surface;
 const bool Stationary=(Surface->Mobility==EComponentMobility::Static||FixedArena)&&!Surface->IsSimulatingPhysics()&&Surface->GetComponentVelocity().IsNearlyZero()&&Other->GetVelocity().IsNearlyZero();
 // Straight, constant-speed first leg. Evaluate expiry at wall contact,
 // even if the end of this server tick crosses the lifetime limit.
 const double AtWall=Travel+FVector::Dist(Previous,Contact.Location);
 if(Speed<=0||!CultMiGo::Eligible(bNeedleBank,!NeedleBankDirection.IsNearlyZero(),Surface->GetCollisionObjectType()==ECC_WorldStatic,Stationary,Actor,Contact.bStartPenetrating,Normal.Z,-FVector::DotProduct(Flight,Normal),Contact.Time,Reach-AtWall,Duration-AtWall/Speed))return false;
 // Reject rounded edge/corner normals and a blocked restart; never ignore the wall.
 if(FVector::DotProduct(Contact.Normal.GetSafeNormal(),Normal)<.98f)return false;
 const auto Reflection=CultMiGo::Reflect({Flight.X,Flight.Y,Flight.Z},{Normal.X,Normal.Y,Normal.Z});
 const FVector Reflected(Reflection[0],Reflection[1],Reflection[2]);
 if(Reflected.IsNearlyZero()||Reflected.ContainsNaN())return false;
 const FVector Start=Contact.Location+Normal;
 FCollisionQueryParams Query(SCENE_QUERY_STAT(NeedleBankRestart),false,GetOwner());Query.AddIgnoredActor(this);
 FHitResult Block;
 if(GetWorld()->SweepSingleByChannel(Block,Contact.Location,Start,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(Radius),Query))return false;
 NeedleBankDirection=Direction=Reflected;BankedThisSweep=true;BankFraction=Contact.Time;BankStart=Start;
 ImpactPower*=CultMiGo::Scale(true); // same bank penalty for subsequent shields/guards
 ForceNetUpdate();
 EmitAbilityFX(uint8(CultAbilityFX::EEvent::NeedleTurn),Contact.ImpactPoint,Reflected,45.f);
 return true;
}
