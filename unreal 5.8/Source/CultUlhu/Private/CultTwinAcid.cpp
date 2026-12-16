#include "CultTwinAcid.h"
#include "CultTwinAcidPolicy.h"
#include "CultUlhuPlayerPawn.h"
#include "CultCharacterModel.h"
#include "CultMatchDirector.h"
#include "CultUlhuGameInstance.h"
#include "CultSkillAttack.h"
#include "CultChaosShield.h"
#include "CultAbilityFX.h"
#include "CultAbilityFilaments.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/OverlapResult.h"
#include "Net/UnrealNetwork.h"

namespace {
using CultTwinAcidPolicy::PoolSeconds;
using CultTwinAcidPolicy::JetSeconds;
constexpr float PoolRadius=260,CollectReach=2600,JetReach=18000;
TArray<TWeakObjectPtr<ACultTwinAcid>>& LiveAcid() {static TArray<TWeakObjectPtr<ACultTwinAcid>> Actors;return Actors;}
bool Visible(UWorld* W,FVector A,FVector B,AActor* Source,AActor* Target=nullptr) {
 FHitResult H;FCollisionQueryParams Q(SCENE_QUERY_STAT(TwinAcidCover),false,Source);Q.AddIgnoredActor(Target);
 return !W->LineTraceSingleByChannel(H,A,B,ECC_Visibility,Q);
}
TArray<AActor*> Nearby(UWorld* W,FVector P,float R,AActor* Owner) {
 TArray<FOverlapResult> Hits;TArray<AActor*> Out;FCollisionQueryParams Q(SCENE_QUERY_STAT(TwinAcidArea),false,Owner);
 W->OverlapMultiByObjectType(Hits,P,FQuat::Identity,FCollisionObjectQueryParams::AllDynamicObjects,FCollisionShape::MakeSphere(R),Q);
 for(const auto& H:Hits) if(H.GetActor()&&ACultSkillAttack::Enemy(Owner,H.GetActor())) {
  if(const auto* Hero=Cast<ACultUlhuPlayerPawn>(H.GetActor());Hero&&Hero->IsEvading()) continue;
  Out.AddUnique(H.GetActor());
 }
 return Out;
}
}
ACultTwinAcid::ACultTwinAcid() {
 bReplicates=true;SetReplicateMovement(true);bNetUseOwnerRelevancy=true;SetNetUpdateFrequency(10);PrimaryActorTick.bCanEverTick=true;
 RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("TwinAcidRoot"));
}
bool ACultTwinAcid::Enabled(const ACultUlhuPlayerPawn* P) {
 const auto* G=P?Cast<UCultUlhuGameInstance>(P->GetGameInstance()):nullptr;
 return P&&P->GetCharacterId()==TEXT("nug_and_yeb")&&G&&G->SelectedMode==ECultPlayMode::Domination&&!P->GetWorld()->GetName().Contains(TEXT("L_MainMenu"));
}
ACultTwinAcid* ACultTwinAcid::Get(ACultUlhuPlayerPawn* P,bool Create) {
 if(!Enabled(P)) return nullptr;
 TArray<AActor*> Attached;P->GetAttachedActors(Attached);
 for(auto* A:Attached) if(auto* Acid=Cast<ACultTwinAcid>(A);Acid&&!Acid->IsActorBeingDestroyed()) return Acid;
 if(!Create||!P->HasAuthority()) return nullptr;
 FActorSpawnParameters Params;Params.Owner=P;
 auto* Acid=P->GetWorld()->SpawnActor<ACultTwinAcid>(P->GetActorLocation(),FRotator::ZeroRotator,Params);
 if(Acid) {
  Acid->AttachToActor(P,FAttachmentTransformRules::KeepWorldTransform);
  auto& Live=LiveAcid();Live.RemoveAll([](auto A){return !A.IsValid();});
  if(Live.Num()<32) Live.Add(Acid);
 }
 return Acid;
}
void ACultTwinAcid::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME(ACultTwinAcid,Pools);DOREPLIFETIME(ACultTwinAcid,Charges);DOREPLIFETIME(ACultTwinAcid,Inhaling);
 DOREPLIFETIME(ACultTwinAcid,JetUntil);
 DOREPLIFETIME(ACultTwinAcid,Jet);DOREPLIFETIME(ACultTwinAcid,JetStart);DOREPLIFETIME(ACultTwinAcid,JetEnd);DOREPLIFETIME(ACultTwinAcid,SpitAt);
 DOREPLIFETIME(ACultTwinAcid,ReleasedAt);
 DOREPLIFETIME(ACultTwinAcid,CollectedFrom);DOREPLIFETIME(ACultTwinAcid,CollectedAt);
}
bool ACultTwinAcid::HasBodies() const {
 if(!Model.IsValid()) return false;
 const auto& Parts=Model->Parts();
 return Parts.Num()>=2&&IsValid(Parts[0].Get())&&IsValid(Parts.Last().Get());
}
FVector ACultTwinAcid::Mouth(int Twin) const {
 if(!Model.IsValid()||!HaveRest) return FVector::ZeroVector;
 const auto& Parts=Model->Parts();const int Index=Twin?Parts.Num()-1:0;
 if(!Parts.IsValidIndex(Index)||!Parts[Index]) return FVector::ZeroVector;
 // Deliberately NEW acid vent, not a guessed existing jaw bone. Same local
 // mount drives the visible lip and authoritative muzzle on this body part.
 auto* Part=Parts[Index].Get();const FBox B=Part->CalcBounds(FTransform::Identity).GetBox();
 const FVector Mount=B.GetCenter()+FVector(B.GetExtent().X*.88,0,B.GetExtent().Z*.06);
 return Part->GetComponentTransform().TransformPosition(Mount);
}
bool ACultTwinAcid::Primary() {
 if(!HasAuthority()||!Pawn.IsValid()||!HaveRest||!HasBodies()||SpitPending||Jet||(Inhaling&&Charges<6)) return false;
 auto* P=Pawn.Get();auto* M=Match.Get();
 if(!Enabled(P)||!M||!M->CanAct(P)||P->IsIncapacitated()) return false;
 // Primary may run before this actor ticks. Use this frame for both cooldown and windup.
 Clock=GetWorld()->GetTimeSeconds();
 if(Clock<NextSpit) return false;
 if(CultTwinAcidPolicy::Spend(Charges)) {
  Inhaling=false;Jet=true;JetUntil=Clock+JetSeconds;NextSpit=JetUntil;
  JetStart=JetEnd=Mouth(1);
  ForceNetUpdate();
  for(int I=0;I<2;++I) {PulseSlots[I]=0;PulseSamples[I]=Clock;PulseTargets[I]=0;}
  return true;
 }
 SpitAt=Clock;SpitPending=true;
 FireAt=SpitAt+CultTwinAcidPolicy::SpitWindup;NextSpit=SpitAt+1.76f;ForceNetUpdate();return true;
}
void ACultTwinAcid::FireSpit() {
 auto* P=Pawn.Get();if(!P||P->IsIncapacitated())return;
 const FVector Origin=Mouth(0);if(Origin.IsNearlyZero()) return;
 const FHitResult Aim=P->CameraAim(8500);const FVector Target=Aim.bBlockingHit?Aim.ImpactPoint:Aim.TraceEnd;
 const FVector Direction=(Target-Origin).GetSafeNormal();if(Direction.IsNearlyZero()) return;
 // Physical sweep starts at the visible vent; nearby cover cannot be skipped.
 auto* Shot=GetWorld()->SpawnActorDeferred<ACultSkillAttack>(ACultSkillAttack::StaticClass(),FTransform(Direction.Rotation(),Origin),P,P,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
 if(!Shot)return;
 Shot->Direction=Direction;Shot->PrimaryAim=Target;Shot->Speed=6500/1.70f;
 Shot->Radius=65;Shot->Gravity=2200;Shot->Windup=0;Shot->ImpactPower=10;
 Shot->ConfigureProjectileFlight(8500/1.35f,false);Shot->AbilityLook=uint8(CultAbilityFX::ELook::Venom);Shot->SignalStyle=2;
 const TWeakObjectPtr<ACultTwinAcid> Self(this);
 const TSharedRef<bool> Spent=MakeShared<bool>(false);
 const auto Splash=[Self,Spent](FVector Center,FVector Normal) {
  if(*Spent||!Self.IsValid()||!Self->Pawn.IsValid())return;
  *Spent=true;
  auto* Owner=Self->Pawn.Get();
  for(auto* A:Nearby(Self->GetWorld(),Center,PoolRadius,Owner))
   if(Visible(Self->GetWorld(),Center+Normal*12,A->GetActorLocation(),Owner,A)) ACultSkillAttack::Hurt(A,10,Owner,Center);
  Self->PoolAt(Center);
 };
 const TWeakObjectPtr<ACultSkillAttack> Flying(Shot);
 Shot->Hit=[Splash,Flying,Origin](AActor*,FVector Point) {Splash(Point,(Origin-Point).GetSafeNormal());if(Flying.IsValid()) Flying->Destroy();};
 Shot->Impact=[Splash](const FHitResult& H) {Splash(H.ImpactPoint,H.ImpactNormal);};
 Shot->FinishSpawning(FTransform(Direction.Rotation(),Origin));Shots.Add(Shot);
 ReleasedAt=Clock;ForceNetUpdate();
 P->MarkCombat();
}
void ACultTwinAcid::Collect(bool Held) {if(HasAuthority()) {Inhaling=Held&&!Jet&&!SpitPending;HeldAt=Clock;}}
FString ACultTwinAcid::Hint() const {
 if(Jet&&Clock<JetUntil) return FString::Printf(TEXT("YEB JET  %.1fs"),FMath::Max(.1f,JetUntil-Clock));
 return FString::Printf(TEXT("RMB inhale  %d/6%s"),Charges,Charges==6?TEXT(" | LMB JET READY"):TEXT(""));}
void ACultTwinAcid::ServerJetAim_Implementation(FVector_NetQuantize Origin,FVector_NetQuantizeNormal Direction) {
 auto* P=Pawn.Get();if(!P||!Jet||Clock-SteerAt<.08f||Origin.ContainsNaN()||Direction.ContainsNaN()||Direction.IsNearlyZero())return;
 if(FVector::Dist(Origin,P->GetActorLocation())>P->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*5)return;
 FHitResult H;FCollisionQueryParams Q(SCENE_QUERY_STAT(TwinSteer),false,P);
 const FVector End=FVector(Origin)+FVector(Direction).GetSafeNormal()*JetReach;
 GetWorld()->LineTraceSingleByChannel(H,Origin,End,ECC_Visibility,Q);
 SteerPoint=H.bBlockingHit?H.ImpactPoint:End;SteerAt=Clock;
}
void ACultTwinAcid::ServerCancelTwin_Implementation() {CancelActions();}
void ACultTwinAcid::CancelActions() {
 if(!Inhaling&&!Jet&&!SpitPending) return;
 if(SpitPending) SpitAt=-100;
 Inhaling=false;Jet=false;SpitPending=false;
 ForceNetUpdate();
}
void ACultTwinAcid::PoolAt(FVector Impact) {
 if(!HasAuthority()||Pools.Num()>=24)return;
 FHitResult H;FCollisionQueryParams Q(SCENE_QUERY_STAT(TwinPoolFloor),false,Pawn.Get());
 if(!GetWorld()->LineTraceSingleByObjectType(H,Impact+FVector(0,0,60),Impact-FVector(0,0,4500),FCollisionObjectQueryParams(ECC_WorldStatic),Q)||H.ImpactNormal.Z<.65)return;
 const FVector Point=H.ImpactPoint+FVector(0,0,3);
 // Bounded registry of twin controllers, consulted only on impact. Other
 // owners' pools cannot stack here and never become collectible by this owner.
 for(auto Controller:LiveAcid()) if(Controller.IsValid()&&Controller->GetWorld()==GetWorld())
  for(const auto& Pool:Controller->Pools) if(Pool.End>Controller->Clock&&CultTwinAcidPolicy::Overlap(FVector::Dist2D(Pool.Point,Point),Pool.Point.Z-Point.Z)&&Visible(GetWorld(),Pool.Point+FVector(0,0,10),Point+FVector(0,0,10),Pawn.Get())) return;
 Pools.Add({Point,Clock+PoolSeconds,++Serial});ForceNetUpdate();
}
void ACultTwinAcid::Step() {
 auto* P=Pawn.Get();if(!P)return;
 Pools.RemoveAll([&](const auto& Pool){return Pool.End<=Clock;});
 Shots.RemoveAll([](auto A){return !A.IsValid();});
 if(P->IsBot()) Inhaling=!Jet&&!SpitPending&&Clock-SpitAt>.9f&&Charges<6&&!Pools.IsEmpty()&&Match.IsValid()&&Match->CanAct(P);
 else if(!P->IsLocallyControlled()&&Clock-HeldAt>.35f) Inhaling=false;
 if(!HaveRest||P->IsIncapacitated()) Inhaling=false;
 if(Inhaling) for(int I=Pools.Num()-1;I>=0&&Charges<6;--I) {
  const auto& Pool=Pools[I];const FVector MouthPoint=Mouth(1);
  if(FVector::Dist(MouthPoint,Pool.Point)<=CollectReach&&FMath::Abs(P->FeetLocation().Z-Pool.Point.Z)<150&&Visible(GetWorld(),MouthPoint,Pool.Point+FVector(0,0,12),P)&&CultTwinAcidPolicy::Claim(Charges)) {CollectedFrom=Pool.Point;CollectedAt=Clock;Pools.RemoveAt(I);ForceNetUpdate();}
 }
 for(const auto& Pool:Pools) for(auto* A:Nearby(GetWorld(),Pool.Point,PoolRadius,P)) {
  const FBox B=A->GetComponentsBoundingBox(true);const FVector Feet(A->GetActorLocation().X,A->GetActorLocation().Y,B.Min.Z);
  if(FMath::Abs(Feet.Z-Pool.Point.Z)<150&&Visible(GetWorld(),Pool.Point+FVector(0,0,12),Feet+FVector(0,0,35),P,A)) ACultSkillAttack::Hurt(A,FMath::Min(.25f,Clock-LastStep),P,Feet);
 }
 if(Jet) {
  JetStart=Mouth(1);const auto Aim=P->CameraAim(JetReach);
  const FVector Target=!P->IsLocallyControlled()&&!P->IsBot()&&Clock-SteerAt<.35f?SteerPoint:FVector(Aim.bBlockingHit?Aim.ImpactPoint:Aim.TraceEnd);
  if(!P->IsLocallyControlled()&&!P->IsBot()&&Clock-SteerAt>=.35f&&Clock>JetUntil-JetSeconds+.5f) Jet=false;
  FVector D=(Target-JetStart).GetSafeNormal();
  FHitResult H;FCollisionQueryParams Q(SCENE_QUERY_STAT(TwinJet),false,P);GetWorld()->LineTraceSingleByChannel(H,JetStart,JetStart+D*JetReach,ECC_Visibility,Q);
  ACultChaosShield* HitShield=nullptr;
  FHitResult Shield;
  if(ACultChaosShield::FirstHostile(GetWorld(),P,JetStart,JetStart+D*JetReach,FCollisionShape::MakeSphere(6),FQuat::Identity,Shield)&&(!H.bBlockingHit||Shield.Time<=H.Time)) {
   HitShield=Cast<ACultChaosShield>(Shield.GetActor());
   H=Shield;
  }
  JetEnd=H.bBlockingHit?H.ImpactPoint:JetStart+D*JetReach;
  auto* A=H.GetActor();const auto* Hero=Cast<ACultUlhuPlayerPawn>(A);
  const bool Contact=Jet&&A&&ACultSkillAttack::Enemy(P,A)&&(!Hero||!Hero->IsEvading());
  const uint32 ContactId=Contact?A->GetUniqueID():Jet&&HitShield?HitShield->GetUniqueID():0;
  const bool DirectPulse=CultTwinAcidPolicy::Pulse(Clock,JetUntil-JetSeconds,JetUntil,.5f,ContactId,PulseSlots[0],PulseSamples[0],PulseTargets[0]);
  const bool ImpulsePulse=CultTwinAcidPolicy::Pulse(Clock,JetUntil-JetSeconds,JetUntil,1.f,ContactId,PulseSlots[1],PulseSamples[1],PulseTargets[1]);
  if(DirectPulse&&Jet&&HitShield) HitShield->Absorb(1.f,P,&Shield);
  if(Contact) {
   if(DirectPulse) ACultSkillAttack::Hurt(A,1.f,P,JetEnd);
   bool Refreshed=false;
   for(auto Controller:LiveAcid()) if(Controller.IsValid()&&Controller->GetWorld()==GetWorld())
    if(auto* Dot=Controller->Dots.FindByPredicate([&](const auto& V){return V.Target.Get()==A&&V.End>Controller->Clock;})) {
     Dot->End=Controller->Clock+2.5f;Refreshed=true;break;
    }
   if(!Refreshed&&Dots.Num()<32) Dots.Add({A,Clock+2.5f,Clock+.5f});
   if(ImpulsePulse) if(auto* ImpulseHero=Cast<ACultUlhuPlayerPawn>(A)) ImpulseHero->GetCharacterMovement()->AddImpulse(D.GetSafeNormal2D()*40,true);
  }
 }
 if(Jet&&Clock>=JetUntil) Jet=false;
 for(auto& Dot:Dots) if(Dot.Target.IsValid()&&Dot.End>Clock&&Clock>=Dot.Next) {
  Dot.Next=Clock+.5f;auto* A=Dot.Target.Get();if(ACultSkillAttack::Enemy(P,A)) ACultSkillAttack::Hurt(A,.25f,P,A->GetActorLocation());
 }
 Dots.RemoveAll([&](const auto& V){return !V.Target.IsValid()||V.End<=Clock;});
}
UStaticMeshComponent* ACultTwinAcid::Mesh(const TCHAR* Name,bool View) {
 auto* C=NewObject<UStaticMeshComponent>(this,Name?FName(Name):NAME_None);C->SetupAttachment(RootComponent);
 C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere")));
 C->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_VisceralOrgan")));
 C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);C->SetOnlyOwnerSee(View);C->RegisterComponent();return C;
}
UMeshComponent* ACultTwinAcid::Vent(const TCHAR* Name,bool View) {
 auto* C=NewObject<UProceduralMeshComponent>(this,FName(Name));C->SetupAttachment(RootComponent);
 C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);C->SetOnlyOwnerSee(View);
 C->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_VisceralOrgan")));
 if(View) C->ComponentTags.Add(TEXT("CultFirstPersonAnatomy"));
 TArray<FVector> V,N;TArray<int32> T;TArray<FVector2D> UV;
 const float X[]={-24,-8,0,-7},R[]={12,17,14,8};
 for(int Ring=0;Ring<4;++Ring) for(int I=0;I<24;++I) {
  const float A=I*2*PI/24;V.Add(FVector(X[Ring],FMath::Cos(A)*R[Ring],FMath::Sin(A)*R[Ring]));N.Add(FVector(Ring==3?1:0,FMath::Cos(A),FMath::Sin(A)).GetSafeNormal());UV.Add(FVector2D(I/24.f,Ring/3.f));
  if(Ring<3) {int A0=Ring*24+I,B=Ring*24+(I+1)%24;T.Append({A0,B,A0+24,B,B+24,A0+24});}
 }
 C->CreateMeshSection(0,V,T,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);C->RegisterComponent();return C;
}
void ACultTwinAcid::DrawPools() {
 if(GetNetMode()==NM_DedicatedServer) return;
 bool Changed=false;
 while(PoolMeshes.Num()<Pools.Num()) PoolMeshes.Add(Mesh(nullptr));
 for(int I=0;I<PoolMeshes.Num();++I) {
  auto* C=PoolMeshes[I].Get();
  const bool Active=Pools.IsValidIndex(I)&&Pools[I].End>Clock;
  Changed|=C->IsVisible()!=Active;
  C->SetVisibility(Active);
  if(!Active) continue;
  C->SetWorldLocation(Pools[I].Point);
  C->SetWorldScale3D(FVector(PoolRadius/50.f,PoolRadius/50.f,.05));
 }
 if(Pools.IsEmpty()) {if(PoolRims) PoolRims->SetVisibility(false);return;}
 if(!Changed&&Clock<NextRimUpdate) return;
 NextRimUpdate=Clock+.05f;
 if(!PoolRims) {
  auto* Material=CultAbilityFX::FilamentMaterial();
  if(!Material) return;
  PoolRims=NewObject<UProceduralMeshComponent>(this);
  PoolRims->SetupAttachment(RootComponent);
  PoolRims->SetAbsolute(true,true,true);
  PoolRims->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  PoolRims->SetGenerateOverlapEvents(false);
  PoolRims->SetCanEverAffectNavigation(false);
  PoolRims->SetCastShadow(false);
  PoolRims->SetMaterial(0,Material);
  PoolRims->RegisterComponent();
 }
 const auto* PC=GetWorld()->GetFirstPlayerController();
 const auto* Local=PC?Cast<ACultUlhuPlayerPawn>(PC->GetPawn()):nullptr;
 const bool Own=Local&&Local==Pawn.Get();
 const bool Ally=Local&&Local->GetFaction()==Pawn->GetFaction();
 const FLinearColor Tint=Own?FLinearColor(.68f,1.f,.09f,.9f):
  Ally?FLinearColor(.08f,.73f,.88f,.75f):FLinearColor(1.f,.21f,.05f,.95f);
 const FVector Anchor=Pools[0].Point;
 PoolRims->SetWorldLocation(Anchor);
 CultAbilityFX::FFilaments Lines;
 for(const auto& Pool:Pools) {
  const float Left=CultTwinAcidPolicy::Remaining(Pool.End,Clock,PoolSeconds);
  if(Left<=0) continue;
  const FVector Center=Pool.Point-Anchor+FVector(0,0,8);
  // The outer rim always marks the full footprint. Only the inner arc drains.
  Lines.Arc(Center,FVector::ForwardVector,FVector::RightVector,PoolRadius,0,2*PI,5,Tint,Tint,24);
  Lines.Arc(Center,FVector::ForwardVector,FVector::RightVector,PoolRadius*.84f,0,2*PI*Left,7,
   CultAbilityFX::Alpha(Tint,.32f),Tint,16);
  if(Own) for(int Side:{-1,1}) {
   const FVector Tip=Center+FVector(Side*122,0,0);
   for(int End:{-1,1}) Lines.Ribbon(Tip+FVector(Side*50,End*38,0),Tip,4,8,Tint,Tint);
  }
 }
 Lines.Apply(PoolRims);
}

void ACultTwinAcid::Present(float Dt) {
 auto* P=Pawn.Get();if(!P)return;
 DrawPools();
 if(!HaveRest) {
  for(auto& VentMesh:Vents) if(VentMesh) VentMesh->SetVisibility(false);
  for(auto& VentMesh:ViewVents) if(VentMesh) VentMesh->SetVisibility(false);
  if(JetMesh) JetMesh->SetVisibility(false);
  if(InhaleMesh) InhaleMesh->SetVisibility(false);
  return;
 }
 const bool ShowingJet=Jet&&Clock<JetUntil;
 const float Since=Clock-SpitAt;
 constexpr float Windup=CultTwinAcidPolicy::SpitWindup;
 const float Nug=Since>=0&&Since<.9f?(Since<Windup?FMath::Sin(PI*.5f*Since/Windup):1-FMath::SmoothStep(Windup,.9f,Since)):0;
 const float Kick=CultTwinAcidPolicy::VentPulse(Clock-ReleasedAt,.065f,.28f);
 const float Swallow=CultTwinAcidPolicy::VentPulse(Clock-CollectedAt,.10f,.25f);
 YebPose=FMath::FInterpTo(YebPose,ShowingJet?.7f:Inhaling?.4f:0,Dt,ShowingJet?12.f:6.f);
 const float Yeb=YebPose;
 const auto& Parts=Model->Parts();
 for(int I=0;I<2;++I) {
  auto* Body=Parts[I?Parts.Num()-1:0].Get();const float Load=I?Yeb:Nug;
  Body->SetRelativeScale3D(RestScale[I]*FVector(1-Load*.13f,1+Load*.08f,1+Load*.10f));
  if(Vents.Num()<2) Vents.Add(Vent(I?TEXT("YebAcidVent"):TEXT("NugAcidVent")));
  const auto At=Mouth(I);Vents[I]->SetWorldLocation(At);Vents[I]->SetWorldRotation(P->AimRotation());
  const float VentScale=FMath::Clamp(float(Body->Bounds.BoxExtent.Z)*.22f/17.f,.4f,6.f);
  const float Pulse=I?Swallow:Kick;
  const float Width=VentScale*(1+Load*.15f+Pulse*.18f);
  Vents[I]->SetWorldScale3D(FVector(VentScale*(1+Load*.25f-Pulse*.22f),Width,Width));
  Vents[I]->SetVisibility(P->IsThirdPerson()||!P->IsLocallyControlled());
 }
 if(P->IsLocallyControlled()) if(auto* Camera=P->FindComponentByClass<UCameraComponent>()) {
  for(int I=0;I<2;++I) {
   if(ViewVents.Num()<2) {auto* V=Vent(I?TEXT("YebLocalVent"):TEXT("NugLocalVent"),true);V->AttachToComponent(Camera,FAttachmentTransformRules::KeepRelativeTransform);ViewVents.Add(V);}
   const float Load=I?Yeb:Nug,Pulse=I?Swallow:Kick;
   const float Width=.5f+I*.1f+Pulse*.10f;
   ViewVents[I]->SetRelativeLocation(FVector(70-Load*6-Pulse*4,I?28+Pulse*2:-28,-24-Load*3+(I?-2:3)*Pulse));
   ViewVents[I]->SetWorldScale3D(FVector(.65f+Load*.15f-Pulse*.14f,Width,Width));
   ViewVents[I]->SetVisibility(!P->IsThirdPerson()&&!P->IsHidden()&&!P->IsIncapacitated());
  }
 }
 if(!JetMesh) JetMesh=Mesh(TEXT("TwinAcidJet"));JetMesh->SetVisibility(ShowingJet&&!JetEnd.Equals(JetStart));
 if(ShowingJet) {const FVector D=JetEnd-JetStart;JetMesh->SetWorldLocation((JetStart+JetEnd)*.5f);JetMesh->SetWorldRotation(D.Rotation());JetMesh->SetWorldScale3D(FVector(D.Size()/100,.12,.12));}
 if(!InhaleMesh) InhaleMesh=Mesh(TEXT("PoolInhaleTrail"));
 const bool Trail=Clock-CollectedAt>=0&&Clock-CollectedAt<.25f;InhaleMesh->SetVisibility(Trail);
 if(Trail) {const FVector End=Mouth(1),D=End-CollectedFrom;InhaleMesh->SetWorldLocation((End+CollectedFrom)*.5f);InhaleMesh->SetWorldRotation(D.Rotation());InhaleMesh->SetWorldScale3D(FVector(D.Size()/100,.06,.06));}
}
void ACultTwinAcid::Tick(float Dt) {
 Super::Tick(Dt);Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner());auto* P=Pawn.Get();
 if(!P)return;
 if(!Enabled(P)||P->MatchDead()) {if(HasAuthority()) Destroy();else SetActorHiddenInGame(true);return;}
 if(!HasAuthority()&&IsHidden()) SetActorHiddenInGame(false);
 const auto* State=GetWorld()->GetGameState();
 Clock=State?float(State->GetServerWorldTimeSeconds()):GetWorld()->GetTimeSeconds();
 if(!HasAuthority()&&P->IsLocallyControlled()) {
  const auto* PC=Cast<APlayerController>(P->GetController());const bool Disabled=!P->InputEnabled()||P->IsIncapacitated()||(PC&&PC->bShowMouseCursor);
  if(Disabled) {if(!CancelSent) ServerCancelTwin();CancelSent=true;}
  else {CancelSent=false;if(Jet&&Clock>=NextAim) {NextAim=Clock+.1f;const auto A=P->CameraAim(JetReach);ServerJetAim(A.TraceStart,((A.bBlockingHit?A.ImpactPoint:A.TraceEnd)-A.TraceStart).GetSafeNormal());}}
 }
 if(!Match.IsValid()) Match=ACultMatchDirector::Find(GetWorld());
 if(!Model.IsValid()) {HaveRest=false;TArray<AActor*> Attached;P->GetAttachedActors(Attached);for(auto* A:Attached) if(auto* M=Cast<ACultCharacterModel>(A)) Model=M;}
 if(!HasBodies()) HaveRest=false;
 else if(!HaveRest) {
  for(int I=0;I<2;++I) {
   auto* Part=Model->Parts()[I?Model->Parts().Num()-1:0].Get();
   const float Height=Part->CalcBounds(FTransform::Identity).BoxExtent.Z*2*Part->GetRelativeScale3D().Z;
   RestScale[I]=Part->GetRelativeScale3D()*((I?122.f:138.f)/FMath::Max(1.f,Height));
  }
  HaveRest=true;AddTickPrerequisiteActor(Model.Get());
 }
 if(HasAuthority()) {
  auto* M=Match.Get();
  if(!M||M->IsOver()) {Destroy();return;}
  const auto* PC=Cast<APlayerController>(P->GetController());
  if(!HaveRest||!M->CanAct(P)||P->IsIncapacitated()||(PC&&PC->bShowMouseCursor)||
     (!P->IsBot()&&P->IsLocallyControlled()&&!P->InputEnabled())) CancelActions();
 }
 Present(Dt);
 if(HasAuthority()) {
  // Present updates the mouth transform. Release immediately after that, independent of pool cadence.
  if(CultTwinAcidPolicy::TakeSpit(SpitPending,Clock,FireAt)) FireSpit();
  if(Clock>=NextStep) {NextStep=Clock+.1f;Step();LastStep=Clock;}
 }
}
void ACultTwinAcid::EndPlay(const EEndPlayReason::Type Why) {
 if(HasAuthority()) for(auto A:Shots) if(A.IsValid()) A->Destroy();
 LiveAcid().RemoveAll([&](auto A){return !A.IsValid()||A.Get()==this;});
 if(HaveRest&&HasBodies()) {Model->Parts()[0]->SetRelativeScale3D(RestScale[0]);Model->Parts().Last()->SetRelativeScale3D(RestScale[1]);}
 Super::EndPlay(Why);
}
