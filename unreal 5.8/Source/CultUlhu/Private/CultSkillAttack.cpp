#include "CultSkillAttack.h"
#include "CultDiskTiming.h"
#include "CultGhatanPolicy.h"
#include "CultCthulhuPolicy.h"
#include "CultMiGoPolicy.h"
#include "CultYogPolicy.h"
#include "CultNodensPolicy.h"
#include "CultShubPolicy.h"
#include "CultDagonCrest.h"
#include "CultChaosShield.h"
#include "CultAbilityFX.h"
#include "CultReplicatedBody.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/GameStateBase.h"
#include "CultCombatCredit.h"
#include "CultUlhuPlayerPawn.h"
#include "CultCharacterModel.h"
#include "CultPopulation.h"
#include "CultFeralBeast.h"
#include "CultDestructible.h"
#include "CultMatchUnit.h"
#include "CultMatchDirector.h"
#include "CultBlastFX.h"
#include "EngineUtils.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "CultMovementTuning.h"
#include "CultCombatTuning.h"
#include "Misc/Parse.h"
#include "Misc/CommandLine.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace {
bool FriendlyBody(AActor* Source,AActor* Other) {
 if(auto* Attack=Cast<ACultSkillAttack>(Other)) {
  if(!Attack->IsGuarding()) return false;
  return Attack->GetOwner()==Source||(ACultSkillAttack::Alive(Attack->GetOwner())&&!ACultSkillAttack::Enemy(Source,Attack->GetOwner()));
 }
 const auto* Unit=Cast<ACultMatchUnit>(Other);
 const bool Body=Cast<ACultUlhuPlayerPawn>(Other)||Cast<ACultPopulation>(Other)||(Unit&&!Unit->IsStructure());
 return Body&&ACultSkillAttack::Alive(Other)&&!ACultSkillAttack::Enemy(Source,Other);
}
}
ACultSkillAttack::ACultSkillAttack() {
 bReplicates=true; SetReplicateMovement(true); SetNetUpdateFrequency(20.f); SetNetCullDistanceSquared(100000.f*100000.f); CreateDefaultSubobject<UCultReplicatedBody>(TEXT("NetworkBody"));
 PrimaryActorTick.bCanEverTick=true; RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("AttackOrigin"));
 Visual=CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AttackVisual")); Visual->SetupAttachment(RootComponent); Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision); Visual->SetCastShadow(false);
}
bool ACultSkillAttack::Alive(AActor* A) { if(!IsValid(A)) return false; if(auto* U=Cast<ACultMatchUnit>(A)) return U->Health>0&&!U->IsInTransit(); if(auto* P=Cast<ACultPopulation>(A)) return P->GetHealth()>0; if(auto* B=Cast<ACultFeralBeast>(A)) return !B->IsDead(); if(auto* P=Cast<ACultUlhuPlayerPawn>(A)) return P->GetHealth()>0; if(auto* B=Cast<ACultDestructible>(A)) return !B->IsDestroyed(); return false; }
bool ACultSkillAttack::Enemy(AActor* S,AActor* A) {
 if(!Alive(A)||A==S) return false;
 int F=-2; if(auto* U=Cast<ACultMatchUnit>(S)) F=U->Team; if(auto* P=Cast<ACultUlhuPlayerPawn>(S)) F=P->GetFaction(); if(auto* P=Cast<ACultPopulation>(S)) F=P->GetFaction();
 int Other=-1; if(auto* U=Cast<ACultMatchUnit>(A)) Other=U->Team; if(auto* P=Cast<ACultUlhuPlayerPawn>(A)) Other=P->GetFaction(); if(auto* P=Cast<ACultPopulation>(A)) Other=P->GetFaction(); if(auto* P=Cast<ACultDestructible>(A)) Other=P->GetFaction();
 return F<0||Other!=F;
}
bool ACultSkillAttack::Clear(UWorld* W,FVector A,FVector B,AActor* S,AActor* T) {
 FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(SkillCover),false,S); Q.AddIgnoredActor(T);
 for(TActorIterator<AActor> It(W);It;++It) if(FriendlyBody(S,*It)) Q.AddIgnoredActor(*It);
 return !W->LineTraceSingleByChannel(H,A,B,ECC_Visibility,Q);
}
bool ACultSkillAttack::GazeReaches(const AActor* Defender) const {
 if(!Defender||Shape!=EShape::Bolt||SignalStyle!=CultGhatan::GazeSignal||!IsWindingUp()) return false;
 // Called only for a local combat capsule intersecting the committed lane.
 // Match the bolt's swept radius, allies and shield tie-break without Absorb.
 const FVector Start=GetActorLocation(),End=Start+Direction*Reach;
 const auto Sphere=FCollisionShape::MakeSphere(Radius);
 FCollisionQueryParams Query(SCENE_QUERY_STAT(GazeWarning),false,GetOwner());
 Query.AddIgnoredActor(this);
 for(TActorIterator<AActor> It(GetWorld());It;++It)
  if(FriendlyBody(GetOwner(),*It)) Query.AddIgnoredActor(*It);
 FHitResult Body,Shield;
 if(!GetWorld()->SweepSingleByChannel(Body,Start,End,FQuat::Identity,ECC_Visibility,Sphere,Query)||
    Body.GetActor()!=Defender) return false;
 return !ACultChaosShield::FirstHostile(GetWorld(),GetOwner(),Start,End,Sphere,FQuat::Identity,Shield)||
        Shield.Time>Body.Time;
}

float ACultSkillAttack::HealthOf(AActor* A) {
 if(!IsValid(A)) return 0;
 if(auto* U=Cast<ACultMatchUnit>(A)) return FMath::Max(0.f,U->Health);
 if(auto* N=Cast<ACultPopulation>(A)) return FMath::Max(0.f,N->GetHealth());
 if(auto* N=Cast<ACultFeralBeast>(A)) return N->IsDead()?0.f:FMath::Max(0.f,N->GetHealth());
 if(auto* N=Cast<ACultUlhuPlayerPawn>(A)) return FMath::Max(0.f,N->GetHealth());
 if(auto* N=Cast<ACultDestructible>(A)) return N->IsDestroyed()?0.f:FMath::Max(0.f,N->GetHealth());
 return 0;
}
float ACultSkillAttack::Hurt(AActor* A,float D,AActor* S,FVector P) {
 const float Before=HealthOf(A);
 int F=-1; if(auto* C=Cast<ACultUlhuPlayerPawn>(S)) F=C->GetFaction(); if(auto* C=Cast<ACultPopulation>(S)) F=C->GetFaction();
 if(auto* U=Cast<ACultMatchUnit>(A)) U->Hurt(D,S);
 else if(auto* C=Cast<ACultPopulation>(A)) C->ReceiveAttack(D,F,false,Cast<ACultFeralBeast>(S)!=nullptr);
 else if(auto* Beast=Cast<ACultFeralBeast>(A)) Beast->ReceiveCombatDamage(D,S);
 else if(auto* Avatar=Cast<ACultUlhuPlayerPawn>(A)) Avatar->ReceiveDamage(D,S);
 else if(auto* Building=Cast<ACultDestructible>(A)) Building->ApplyDamage(D,P,F,S);
 const float After=HealthOf(A);
 const float Actual=FMath::Clamp(Before-After,0.f,Before);
 if(auto* Summon=Cast<ACultPopulation>(S)) if(Summon->IsSummoned()) if(auto* Summoner=CultCombatCredit::Hero(S)) Summoner->SummonLandedDamage(Actual);
 // Hero damage has already sent its single receipt through ReceiveDamage.
 if(!Cast<ACultUlhuPlayerPawn>(A)) if(auto* Player=CultCombatCredit::Hero(S)) Player->RecordCombatHit(A,P,Actual,After<=0);
 return Actual;
}
void ACultSkillAttack::BeginPlay() {
 Super::BeginPlay();
 if(HasAuthority()) InitialShape=uint8(Shape);
 else Shape=EShape(InitialShape);
 BornAt=GetWorld()->GetTimeSeconds();
 const bool Gaze=Shape==EShape::Bolt&&SignalStyle==CultGhatan::GazeSignal;
 if((Shape==EShape::GroundDisk||Gaze)&&Windup>0) {
  const auto* State=GetWorld()->GetGameState();
  if(HasAuthority()) {
   const auto* Match=ACultMatchDirector::Find(GetWorld());
   if(State&&Match&&Match->Mode()==ECultPlayMode::Domination)
    WarningServerStart=float(State->GetServerWorldTimeSeconds());
  } else if(State) {
   Age=CultDiskTiming::InitialAge(Age,WarningServerStart,State->GetServerWorldTimeSeconds());
  }
 }
 Origin=Previous=GetActorLocation();
 Direction.Normalize();
 if((Shape==EShape::Sweep||bTrackMuzzle)&&GetOwner()) SweepOffset=Origin-GetOwner()->GetActorLocation();
 if(HasAuthority()&&WardLocked) WardChargeRemaining=Windup;
 if(HasAuthority()&&FadeSeconds>0) {
  const auto* State=GetWorld()->GetGameState();
  FadeAt=(State?State->GetServerWorldTimeSeconds():BornAt)+Windup+Duration;
 }
 BuildPresentation();
 OnRep_RockGuard();
}

void ACultSkillAttack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME(ACultSkillAttack,WardTarget); DOREPLIFETIME(ACultSkillAttack,WardLocked); DOREPLIFETIME(ACultSkillAttack,WardChargeRemaining);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,InitialShape,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,Windup,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,Duration,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,Radius,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,Reach,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,Speed,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,HalfAngle,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,Direction,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,Age,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,WarningServerStart,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,SignalStyle,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,AbilityLook,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,bTrackMuzzle,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,bLimbStrike,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,bReportContactLane,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,bTideCrest,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,bNeedleBank,COND_InitialOnly);
 DOREPLIFETIME(ACultSkillAttack,NeedleBankDirection);
 DOREPLIFETIME(ACultSkillAttack,BeamOffset);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,RockExtents,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,FadeAt,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultSkillAttack,FadeSeconds,COND_InitialOnly);
 DOREPLIFETIME(ACultSkillAttack,bRockGuard);
}
void ACultSkillAttack::ConfigureProjectileFlight(float BaseReach,bool LongFlight) {
 Speed*=CultMovement::ProjectileSpeedMultiplier;
 // Long rounds stay solid through the playable engagement. A generous cap
 // still collects missed shots sent out into empty sky.
 Reach=LongFlight?FMath::Max(BaseReach*2.8f,Speed*18.f):BaseReach*1.35f;
 Duration=Reach/FMath::Max(1.f,Speed);
 FalloffStart=LongFlight?BaseReach*.65f:0.f;
 FadeSeconds=LongFlight?0.f:Duration*.22f;
}
float ACultSkillAttack::ProjectileDamageScale(FVector Contact) const {
 const float BankScale=CultMiGo::Scale(!NeedleBankDirection.IsNearlyZero());
 if(FalloffStart<=0) return BankScale;
 const float Distance=Travel+FVector::Dist(Previous,Contact);
 const float FalloffSpan=FalloffStart*((2.8f-.65f)/.65f);
 const float Progress=FMath::Clamp((Distance-FalloffStart)/FMath::Max(1.f,FalloffSpan),0.f,1.f);
 return FMath::Lerp(1.f,.4f,Progress)*BankScale;
}
float ACultSkillAttack::FlightVisibility() const {
 if(FadeSeconds<=0) return 1.f;
 if(HasAuthority()) {
  const float Remaining=FMath::Min((Reach-Travel)/FMath::Max(1.f,Speed),Duration-FMath::Max(0.f,Age-Windup));
  return FMath::Clamp(Remaining/FadeSeconds,0.f,1.f);
 }
 const auto* State=GetWorld()->GetGameState();
 const float Now=State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
 return FMath::Clamp((FadeAt-Now)/FadeSeconds,0.f,1.f);
}
void ACultSkillAttack::OnRep_WardCountdown() { WardCountdownReceivedAt=GetWorld()->GetTimeSeconds(); }
float ACultSkillAttack::WardReleaseRemaining() const {
 if(HasAuthority()) return WardChargeRemaining;
 const auto* PC=GetWorld()->GetFirstPlayerController(); const auto* State=PC?PC->PlayerState.Get():nullptr;
 const float Transit=State?State->GetPingInMilliseconds()*.0005f:0.f;
 return FMath::Max(0.f,WardChargeRemaining-(GetWorld()->GetTimeSeconds()-WardCountdownReceivedAt)-Transit);
}

void ACultSkillAttack::ShowSegment(FVector A,FVector B,float Width) { Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder"))); Visual->SetWorldLocation((A+B)*.5); Visual->SetWorldRotation(FRotationMatrix::MakeFromZ(B-A).Rotator()); Visual->SetWorldScale3D(FVector(Width/50,Width/50,FVector::Dist(A,B)/100)); }
void ACultSkillAttack::Sweep(FVector A,FVector B,float R) {
 if(bLimbStrike&&LimbBlockedByGuard) return;
 FCollisionQueryParams Q(SCENE_QUERY_STAT(SkillSweep),false,GetOwner()); Q.AddIgnoredActor(this);
 for(TActorIterator<AActor> It(GetWorld());It;++It) if(FriendlyBody(GetOwner(),*It)||(TargetFilter&&Alive(*It)&&!TargetFilter(*It))) Q.AddIgnoredActor(*It);
 const bool FlyingRock=Shape==EShape::Bolt&&RockExtents.X>0;
 const bool Crest=bTideCrest&&Shape==EShape::Bolt&&!FlyingRock;
 const FQuat SweepRotation=Crest?CultDagon::Rotation(Direction):FlyingRock?GetActorQuat():FQuat::Identity;
 const auto Collision=Crest?FCollisionShape::MakeBox(CultDagon::Extents()):FlyingRock?FCollisionShape::MakeBox(RockExtents*.87):FCollisionShape::MakeSphere(R);
 TArray<FHitResult> Hits; GetWorld()->SweepMultiByChannel(Hits,A,B,SweepRotation,ECC_Visibility,Collision,Q);
 if(Crest) {
  // Retain the original spherical environmental stopping margin. Bodies and
  // shields use only the true crest envelope, never this conservative query.
  auto Environment=Q;
  for(TActorIterator<AActor> It(GetWorld());It;++It)
   if(Alive(*It)||Cast<ACultChaosShield>(*It)||(Cast<ACultSkillAttack>(*It)&&Cast<ACultSkillAttack>(*It)->IsGuarding())) Environment.AddIgnoredActor(*It);
  FHitResult Stop;
  if(GetWorld()->SweepSingleByChannel(Stop,A,B,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(R),Environment)) {
   Hits.Add(Stop); Hits.StableSort([](const FHitResult& L,const FHitResult& Rhs){return L.Time<Rhs.Time;});
  }
 }
 if(Shape==EShape::Bolt||Shape==EShape::Beam) {
  FHitResult ShieldHit;
  if(ACultChaosShield::FirstHostile(GetWorld(),GetOwner(),A,B,Collision,SweepRotation,ShieldHit)) {
   const int32 Blocking=Hits.IndexOfByPredicate([](const FHitResult& Hit) { return Hit.bBlockingHit; });
   if(Blocking==INDEX_NONE||ShieldHit.Time<=Hits[Blocking].Time) {
    CastChecked<ACultChaosShield>(ShieldHit.GetActor())->Absorb(ImpactPower,GetOwner(),&ShieldHit);
    if(Shape==EShape::Bolt) { Destroy(); return; }
    Previous=ShieldHit.bStartPenetrating?A:FVector(ShieldHit.ImpactPoint);
    return;
   }
  }
 }
 // Tip chords can lie beyond a wall even when every radial trace is blocked.
 // A melee contact must also remain connected to the actual arm origin.
 for(const auto& H:Hits) {
  auto* Other=H.GetActor();
  const FVector Contact=H.bStartPenetrating?A:FVector(H.ImpactPoint);
  if(auto* Shield=Cast<ACultChaosShield>(Other)) {
   // A single sweep may sample the same solid shell many times.
   if(!Struck.Contains(Shield)) {
    Struck.Add(Shield);
    Shield->Absorb(ImpactPower,GetOwner(),&H);
   }
   if(bLimbStrike) LimbBlockedByGuard=true;
   if(Shape==EShape::Beam) Previous=Contact;
   break;
  }
  if(auto* Guard=Cast<ACultSkillAttack>(Other);Guard&&Guard->IsGuarding()) {
   if(!Struck.Contains(Guard)) {
    Struck.Add(Guard);
    Guard->DamageGuard(ImpactPower,GetOwner());
   }
   if(bLimbStrike) LimbBlockedByGuard=true;
  }
 if(Enemy(GetOwner(),Other)&&!Struck.Contains(Other)&&(Shape!=EShape::Sweep||Clear(GetWorld(),Origin,Contact,GetOwner(),Other))) {
   Struck.Add(Other);
   if(bReportContactLane) {ContactAxisDistance=FMath::PointDistToSegment(Contact,A,B);ContactPenetrating=H.bStartPenetrating;}
   const bool CheckContact=Shape==EShape::Sweep&&!SweepContactShown;
   const float Before=CheckContact?HealthOf(Other):0.f;
   if(Hit) Hit(Other,Contact);
   if(CheckContact&&HealthOf(Other)<Before) {
    SweepContactShown=true;
    EmitAbilityFX(uint8(CultAbilityFX::EEvent::Contact),Contact,-Direction,FMath::Max(130.f,Radius*3.2f));
   }
  }
  if(!H.bBlockingHit) continue;
  if(Shape==EShape::Bolt) {
   if(TryNeedleBank(H)) return;
   if(RockExtents.X>0&&!Hit) {
    EmitAbilityFX(uint8(CultAbilityFX::EEvent::Contact),H.ImpactPoint,FVector::UpVector,FMath::Min(780.f,Radius*1.8f));
    SetActorLocation(H.Location);
    SetActorTickEnabled(false);
    SetLifeSpan(.65f);
    return;
   }
   EmitAbilityFX(uint8(CultAbilityFX::EEvent::Contact),H.ImpactPoint,H.ImpactNormal,FMath::Clamp(Radius*3.2f,105.f,850.f));
   if(Impact) Impact(H);
   if(Finished) Finished(H.ImpactPoint);
   Destroy();
  }
  if(Shape==EShape::Beam) {
   Previous=Contact;
   EmitAbilityFX(uint8(CultAbilityFX::EEvent::Contact),Previous,H.ImpactNormal,FMath::Max(135.f,Radius*4.2f));
  }
  break;
 }
}
void ACultSkillAttack::UpdateLimbStrike() {
 auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner());
 if(!Pawn||Pawn->AttackPlayback().Move!=CultAttackMotion::EMove::Melee) return;
 if(!StrikeModel.IsValid()) {
  TArray<AActor*> Attached;
  Pawn->GetAttachedActors(Attached);
  for(auto* Actor:Attached) if(auto* Model=Cast<ACultCharacterModel>(Actor)) {
   StrikeModel=Model;
   for(const auto& Part:Model->Parts()) if(Part) AddTickPrerequisiteComponent(Part.Get());
   break;
  }
 }
 const int Stage=Pawn->AttackPlayback().Variant&3;
 FVector ExtraElbow,ExtraHand;
 const bool FourArms=Pawn->GetCharacterId()==TEXT("yig")&&StrikeModel.IsValid()&&StrikeModel->StrikeLimb(2,ExtraElbow,ExtraHand);
 const bool Active=Age>=Windup&&Age<=Windup+Duration;
 const bool WasActive=LastLimbAge>=Windup&&LastLimbAge<=Windup+Duration;
 FVector Facing=Direction.GetSafeNormal2D();
 if(Facing.IsNearlyZero()) Facing=Pawn->GetActorForwardVector();
 for(int Index=0;Index<(FourArms?4:2);++Index) {
  if(Stage<3?Index!=Stage-1:FourArms&&Index<2) continue;
  FLimbSample Current;
  Current.Valid=StrikeModel.IsValid()?StrikeModel->StrikeLimb(Index,Current.Elbow,Current.Hand):
   Pawn->FallbackStrikeLimb(Index,Current.Elbow,Current.Hand);
  // A legitimately static replacement model must not disable its whole kit.
  if(!Current.Valid) Current.Valid=Pawn->FallbackStrikeLimb(Index,Current.Elbow,Current.Hand);
  if(!Current.Valid) continue;
  const float Extension=Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*2*CultCombatTuning::MeleeExtensionFactor;
  Current.Hand+=(Current.Hand-Current.Elbow).GetSafeNormal()*Extension;
  auto& Last=LastLimbs[Index];
  const float SampleStart=FMath::Max(LastLimbAge,Windup),SampleEnd=FMath::Min(Age,Windup+Duration);
  if(HasAuthority()&&StrikeModel.IsValid()&&SampleEnd>SampleStart&&Age-LastLimbAge>1.f/30.f) {
   const int32 Steps=FMath::Clamp(FMath::CeilToInt((SampleEnd-SampleStart)*60.f),1,12);
   FLimbSample PreviousSample;
   for(int32 Step=0;Step<=Steps;++Step) {
    FLimbSample Sample;
    Sample.Valid=StrikeModel->SampleStrikeLimb(Index,FMath::Lerp(SampleStart,SampleEnd,float(Step)/Steps),Sample.Elbow,Sample.Hand);
    if(!Sample.Valid) break;
    Sample.Hand+=(Sample.Hand-Sample.Elbow).GetSafeNormal()*Extension;
    if(FVector::DotProduct(Sample.Hand-Pawn->GetActorLocation(),Facing)>0) {
     Origin=Sample.Elbow;
     Sweep(Sample.Elbow,Sample.Hand,Radius*.78f);
     if(PreviousSample.Valid) {
      Sweep(PreviousSample.Hand,Sample.Hand,Radius);
      Sweep((PreviousSample.Elbow+PreviousSample.Hand)*.5,(Sample.Elbow+Sample.Hand)*.5,Radius*.78f);
     }
     auto& Trail=HandTrails[Index]; Trail.Add(Sample.Hand); if(Trail.Num()>12) Trail.RemoveAt(0);
    }
    PreviousSample=Sample;
   }
  }
  const bool InFront=FVector::DotProduct(Current.Hand-Pawn->GetActorLocation(),Facing)>0;
  static const bool Probe=FParse::Param(FCommandLine::Get(),TEXT("CultMeleeContactProbe"));
  if(Probe&&Pawn->GetCharacterId()==TEXT("cthulhu_avatar")) {
   const FVector Local=Current.Hand-Pawn->FeetLocation();
   for(TActorIterator<ACultUlhuPlayerPawn> It(GetWorld());It;++It) if(Enemy(Pawn,*It)&&FVector::Dist2D(Pawn->GetActorLocation(),It->GetActorLocation())<5000) {
    FVector Closest; const float Distance=It->CombatCapsule()->GetClosestPointOnCollision(Current.Hand,Closest);
    UE_LOG(LogTemp,Display,TEXT("[MeleeContactProbe] age=%.3f active=%d front=%d stage=%d hand=%s distance=%.1f radius=%.1f role=%s"),Age,Active,InFront,Stage,*Local.ToString(),Distance,Radius,StrikeModel.IsValid()?*StrikeModel->AnimationRole():TEXT("fallback"));
   }
  }
  if(Active&&InFront) {
   auto& Trail=HandTrails[Index];
   if(Trail.IsEmpty()||!Trail.Last().Equals(Current.Hand,4.f)) Trail.Add(Current.Hand);
   if(Trail.Num()>8) Trail.RemoveAt(0);
   if(HasAuthority()) {
    Origin=Current.Elbow;
    Sweep(Current.Elbow,Current.Hand,Radius*.78f);
    if(Last.Valid&&WasActive&&FVector::DistSquared(Last.Hand,Current.Hand)<FMath::Square(Reach)) {
     Sweep(Last.Hand,Current.Hand,Radius);
     Sweep((Last.Elbow+Last.Hand)*.5,(Current.Elbow+Current.Hand)*.5,Radius*.78f);
    }
   }
  }
  Last=Current;
 }
 LastLimbAge=Age;
}
bool ACultSkillAttack::AreaContact(EShape Shape,FVector Origin,FVector Direction,float Reach,float Radius,float HalfAngle,AActor* Target,FVector& Point) {
  const auto* Hero=Cast<ACultUlhuPlayerPawn>(Target);
  auto* Capsule=Hero?Hero->CombatCapsule():Target->FindComponentByClass<UCapsuleComponent>();
  Point=Capsule?Capsule->GetComponentLocation():Target->GetActorLocation(); float Body=0; if(auto* C=Capsule) {
   Body=C->GetScaledCapsuleRadius();
   if(Shape==EShape::GroundDisk) Point.Z=FMath::Clamp(Origin.Z,Point.Z-C->GetScaledCapsuleHalfHeight(),Point.Z+C->GetScaledCapsuleHalfHeight());
   else { FVector Closest; if(C->GetClosestPointOnCollision(Origin,Closest)>=0) Point=Closest; Body=0; }
  }
  if(auto* B=Cast<ACultDestructible>(Target)) Point=B->GetComponentsBoundingBox(true).GetClosestPointTo(Origin);
  const FVector Offset=Point-Origin;
  bool In=Shape==EShape::GroundDisk?Offset.Size2D()<=Reach+Body&&FMath::Abs(Offset.Z)<=Radius:Offset.Size()<=Reach+Body;
  if(Shape==EShape::Cone) {
   const float Cos=FMath::Cos(FMath::DegreesToRadians(HalfAngle));
   In=In&&(Offset.IsNearlyZero()||FVector::DotProduct(Offset.GetSafeNormal(),Direction)>=Cos);
   // A giant capsule can intersect a cone even when its nearest point to the
   // caster lies outside the cone. Test actual collider points near the committed axis.
   if(!In&&Capsule) for(int I=0;I<=8;++I) {
    FVector Candidate; if(Capsule->GetClosestPointOnCollision(Origin+Direction*Reach*(I/8.f),Candidate)<0) continue;
    const FVector Delta=Candidate-Origin;
    if(Delta.SizeSquared()<=FMath::Square(Reach+1)&&(Delta.IsNearlyZero()||FVector::DotProduct(Delta.GetSafeNormal(),Direction)>=Cos)) { In=true; Point=Candidate; break; }
   }
  }
  return In;
}
void ACultSkillAttack::Area() {
 for(TActorIterator<ACultSkillAttack> It(GetWorld());It;++It) if(It->IsGuarding()&&!FriendlyBody(GetOwner(),*It)) {
  FVector Point;
  if(AreaContact(Shape,Origin,Direction,Reach,Radius,HalfAngle,*It,Point)&&Clear(GetWorld(),Origin+FVector(0,0,40),Point,GetOwner(),*It)) It->DamageGuard(ImpactPower);
 }
 for(TActorIterator<AActor> It(GetWorld());It;++It) if(Enemy(GetOwner(),*It)) {
  FVector Point;
  if(AreaContact(Shape,Origin,Direction,Reach,Radius,HalfAngle,*It,Point)&&Clear(GetWorld(),Origin+FVector(0,0,40),Point,GetOwner(),*It)&&!Struck.Contains(*It)) { Struck.Add(*It); if(Hit) Hit(*It,Point); }
 }
}
void ACultSkillAttack::Tick(float Dt) {
 Super::Tick(Dt);
 if(bLimbStrike) {
  const auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner());
  if(HasAuthority()&&(!Pawn||!Alive(GetOwner())||Pawn->IsIncapacitated()||Pawn->AttackPlayback().Move!=CultAttackMotion::EMove::Melee)) { Destroy(); return; }
  if(FirstTick) { Dt=FMath::Min(Dt,FMath::Max(0.f,GetWorld()->GetTimeSeconds()-BornAt)); FirstTick=false; }
  Age+=Dt;
  UpdateLimbStrike();
  UpdateFirstPersonSwing();
  UpdatePresentation();
  if(HasAuthority()&&Age>=Windup+Duration+CultAttackMotion::MeleeFollowThrough) Destroy();
  return;
 }
 if(!HasAuthority()) {
  // Initial/native bank state wins over a late generic body snapshot direction.
  if(!NeedleBankDirection.IsNearlyZero()) Direction=NeedleBankDirection;
  if(FirstTick&&WarningServerStart>=0.f) {
   Dt=CultDiskTiming::FirstStep(Dt,GetWorld()->GetTimeSeconds()-BornAt);
   FirstTick=false;
  }
  Age+=Dt;
  if(Shape==EShape::Bolt&&RockExtents.X<=0) { Previous=GetActorLocation(); Visual->SetWorldLocation(Previous); }
  UpdatePresentation();
  return;
 }
 if(!Alive(GetOwner())&&!(FalloffStart>0&&!IsWindingUp()&&IsValid(GetOwner()))) { Destroy(); return; }
 if(bRockGuard) { Age+=Dt; PositionGuard(); UpdateAbilityFilaments(); return; }
 if(Shape==EShape::Bolt&&bTrackMuzzle&&IsWindingUp()) {
  if(auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner()); Pawn&&(Pawn->IsIncapacitated()||Pawn->IsDashing())) { Destroy(); return; }
  Origin=Previous=GetOwner()->GetActorLocation()+SweepOffset;
  Direction=(PrimaryAim-Origin).GetSafeNormal();
  SetActorLocation(Origin);
 }
 // Spawned during an actor tick, an attack can tick again in that same frame.
 // Its first delta must exclude time before creation, especially on load hitches.
 if(FirstTick) { Dt=FMath::Min(Dt,FMath::Max(0.f,GetWorld()->GetTimeSeconds()-BornAt)); FirstTick=false; }
 if(Shape==EShape::Sweep) {
  Origin=GetOwner()->GetActorLocation()+SweepOffset;
  // Keep a step-assisted strike aligned to the committed world point as the
  // root advances. The point is fixed at input time, so opponents can evade.
  if(bTrackMuzzle) {
   const FVector Committed=(PrimaryAim-Origin).GetSafeNormal();
   if(!Committed.IsNearlyZero()) Direction=Committed;
  }
  SetActorLocation(Origin);
 }
 const float Old=Age; Age+=Dt;
 if(WardLocked) WardChargeRemaining=FMath::Max(0.f,Windup-Age);
 if(Age<Windup) { UpdatePresentation(); return; }
 const float Active=FMath::Min(Age-Windup,Duration);
 if(Shape==EShape::Bolt&&WardLocked) {
  auto* Target=WardTarget.Get();
  if(!Alive(Target)||!Enemy(GetOwner(),Target)) { Destroy(); return; }
  // A timed dash breaks this shot permanently; jumping and running do not.
  if(auto* Hero=Cast<ACultUlhuPlayerPawn>(Target)) if(Hero->IsDashing()) { Hero->ConfirmEvade(); Destroy(); return; }
  FVector Aim=Target->GetActorLocation();
  const auto* Hero=Cast<ACultUlhuPlayerPawn>(Target);
  if(auto* Capsule=Hero?Hero->CombatCapsule():Target->FindComponentByClass<UCapsuleComponent>()) {
   FVector Closest; if(Capsule->GetClosestPointOnCollision(Previous,Closest)>=0) Aim=Closest;
  }
  const float Step=Speed*(Age-FMath::Max(Old,Windup));
  Direction=(Aim-Previous).GetSafeNormal();
  const FVector Next=Previous+Direction*FMath::Min(FVector::Dist(Previous,Aim),double(Step));
  FHitResult ShieldHit;
  if(ACultChaosShield::FirstHostile(GetWorld(),GetOwner(),Previous,Next,FCollisionShape::MakeSphere(Radius),FQuat::Identity,ShieldHit)) {
   CastChecked<ACultChaosShield>(ShieldHit.GetActor())->Absorb(ImpactPower,GetOwner(),&ShieldHit);
   Destroy();
   return;
  }
  if(Hero&&Hero->HoldingRock()) {
   FHitResult Block;
   FCollisionQueryParams Query(SCENE_QUERY_STAT(CultWardGuard),false,GetOwner());
   if(GetWorld()->SweepSingleByChannel(Block,Previous,Next,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(Radius),Query)) {
    if(auto* Guard=Cast<ACultSkillAttack>(Block.GetActor());Guard&&Guard->IsGuarding()&&Guard->GetOwner()==Target) {
     Guard->DamageGuard(ImpactPower,GetOwner());
     Destroy();
     return;
    }
   }
  }
  if(FVector::Dist(Previous,Aim)<=Step+Radius) { if(Hit) Hit(Target,Aim); if(Finished) Finished(Aim); Destroy(); return; }
  Previous+=Direction*Step; SetActorLocation(Previous); Visual->SetWorldLocation(Previous);
 } else if(Shape==EShape::Bolt) {
  FVector Segment;
  if(Gravity>0) {
   const float Start=FMath::Max(0.f,Old-Windup);
   if(LaunchVelocity.IsNearlyZero()) {
    const float Flight=FMath::Max(.05f,FMath::Min(float(FVector::Dist(PrimaryAim,Origin)),Reach*.93f)/Speed);
    LaunchVelocity=Direction*Speed+FVector(0,0,.5f*Gravity*Flight);
   }
   Segment=(LaunchVelocity-FVector(0,0,Gravity*(Active+Start)*.5f))*FMath::Max(0.f,Active-Start);
  } else {
   Segment=Direction*(Speed*FMath::Max(0.f,Active-FMath::Max(0.f,Old-Windup)));
  }
  Segment=Segment.GetClampedToMaxSize(FMath::Max(0.f,Reach-Travel));
  const FVector Next=Previous+Segment;
  BankedThisSweep=false;
  Sweep(Previous,Next,Radius);
  if(IsActorBeingDestroyed()||!IsActorTickEnabled()) return;
  Travel+=BankedThisSweep?Segment.Size()*BankFraction+1.f:Segment.Size();
  Previous=BankedThisSweep?BankStart:Next;
  if(BankedThisSweep) {
   // Resolve the reflected leg in this tick. Previous and Travel now refer
   // to the restart, so falloff and cover checks use the correct path.
   const double Left=CultMiGo::BankRemainder(Segment.Size(),BankFraction,Reach-Travel);
   if(Left>0) {
    const FVector End=Previous+Direction*Left;
    Sweep(Previous,End,Radius);
    if(IsActorBeingDestroyed()||!IsActorTickEnabled()) return;
    Travel+=float(Left);
    Previous=End;
   }
  }
  SetActorLocation(Previous);
  if(RockExtents.X<=0) Visual->SetWorldLocation(Previous);
  if(Travel>=Reach-.01f||Active>=Duration) { if(Finished) Finished(Previous); Destroy(); return; }
 } else if(Shape==EShape::Sweep) {
  const float Start=FMath::Max(0.f,Old-Windup), End=Active;
  const int Steps=FMath::Max(1,FMath::CeilToInt((End-Start)/.012f));
  for(int I=0;I<=Steps;++I) { const float T=FMath::Lerp(Start,End,I/float(Steps))/Duration; FVector D=Direction.RotateAngleAxis(FMath::Lerp(-HalfAngle,HalfAngle,T),FVector::UpVector); FVector Tip=Origin+D*Reach; if(I>0) Sweep(Previous,Tip,Radius); Sweep(Origin+D*Radius,Tip,Radius);
   Previous=Tip; }
 } else if(!InstantDeliveryResolved&&Age>Old) {
  InstantDeliveryResolved=true;
  if(Shape==EShape::Beam) {
   Previous=Origin+Direction*Reach;
   Sweep(Origin,Previous,Radius);
   // Generic body samples can arrive late or out of order. Replicate the
   // final offset directly and never extrapolate a blocked cast to full reach.
   BeamOffset=Previous-Origin;
   ForceNetUpdate();
  } else {
   Area();
   const float Size=Shape==EShape::Cone?Reach*.60f:Reach;
   const auto Event=SignalStyle==CultShub::BroodSignal?CultAbilityFX::EEvent::BroodSurge:
    SignalStyle==CultNodens::WakeSignal?CultAbilityFX::EEvent::Wake:
    SignalStyle==CultCthulhu::NightmareSignal?CultAbilityFX::EEvent::Nightmare:
    SignalStyle==CultYog::RiftSignal?CultAbilityFX::EEvent::Fold:CultAbilityFX::EEvent::Release;
   EmitAbilityFX(uint8(Event),Origin,Direction,Size);
  }
 }
 if(!IsActorBeingDestroyed()) UpdatePresentation();
 if(Age>=Windup+Duration) { if(Finished&&Shape!=EShape::Bolt) Finished(Origin); Destroy(); }
}
