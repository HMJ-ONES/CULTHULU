#include "CultSghllorMist.h"
#include "CultSghllorPolicy.h"
#include "CultUlhuPlayerPawn.h"
#include "CultUlhuGameInstance.h"
#include "CultCharacterModel.h"
#include "CultMatchDirector.h"
#include "CultSkillAttack.h"
#include "CultAbilityFX.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
namespace {
float Now(UWorld* W) {const auto* S=W->GetGameState();return S?float(S->GetServerWorldTimeSeconds()):W->GetTimeSeconds();}
int Life(ACultUlhuPlayerPawn* T) {const auto* M=ACultMatchDirector::Find(T->GetWorld());const auto* F=M?M->Fighter(T):nullptr;return F?F->Deaths:-1;}
}
ACultSghllorMist::ACultSghllorMist() {
 bReplicates=true;bNetUseOwnerRelevancy=true;SetReplicateMovement(true);SetNetUpdateFrequency(10);
 PrimaryActorTick.bCanEverTick=true;RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("ColourRoot"));
}
bool ACultSghllorMist::Enabled(const ACultUlhuPlayerPawn* P) {
 const auto* G=P?Cast<UCultUlhuGameInstance>(P->GetGameInstance()):nullptr;
 return P&&!P->MatchDead()&&P->GetCharacterId()==TEXT("sghllor")&&G&&G->SelectedMode==ECultPlayMode::Domination&&!P->GetWorld()->GetName().Contains(TEXT("L_MainMenu"));
}
ACultSghllorMist* ACultSghllorMist::Get(ACultUlhuPlayerPawn* P,bool Create) {
 if(!Enabled(P))return nullptr;
 TArray<AActor*> Attached;P->GetAttachedActors(Attached);
 for(auto* A:Attached) if(auto* Mist=Cast<ACultSghllorMist>(A);Mist&&!Mist->IsActorBeingDestroyed())return Mist;
 if(!Create||!P->HasAuthority())return nullptr;
 FActorSpawnParameters Params;Params.Owner=P;
 auto* Mist=P->GetWorld()->SpawnActor<ACultSghllorMist>(P->GetActorLocation(),FRotator::ZeroRotator,Params);
 if(Mist)Mist->AttachToActor(P,FAttachmentTransformRules::KeepWorldTransform);
 return Mist;
}
void ACultSghllorMist::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(ACultSghllorMist,Residues);
}
void ACultSghllorMist::Mark(ACultUlhuPlayerPawn* P,AActor* Target) {
 if(!P||!P->HasAuthority())return;
 auto* T=Cast<ACultUlhuPlayerPawn>(Target);
 if(!T||!ACultSkillAttack::Enemy(P,T)||Life(T)<0)return;
 auto* Mist=Get(P,true);if(!Mist)return;
 const float End=Now(P->GetWorld())+CultSghllor::ResidueSeconds;
 if(auto* Mark=Mist->Residues.FindByPredicate([&](const auto& R){return R.Target==T;})) {Mark->End=End;Mark->Life=Life(T);}
 else if(Mist->Residues.Num()<8) Mist->Residues.Add({T,End,Life(T)});
}
bool ACultSghllorMist::Primed(ACultUlhuPlayerPawn* P,AActor* Target) {
 auto* T=Cast<ACultUlhuPlayerPawn>(Target);auto* Mist=Get(P);
 if(!T||!Mist||!P->HasAuthority()||!ACultSkillAttack::Enemy(P,T))return false;
 const auto* Mark=Mist->Residues.FindByPredicate([&](const auto& R){return R.Target==T;});
 return Mark&&CultSghllor::Valid(Now(P->GetWorld()),Mark->End,Mark->Life,Life(T),T->GetHealth()>0&&!T->MatchDead());
}
void ACultSghllorMist::Confirm(ACultUlhuPlayerPawn* P,AActor* Target,FVector Point) {
 auto* Mist=Get(P);if(!Mist||!P->HasAuthority())return;
 const int Index=Mist->Residues.IndexOfByPredicate([&](const auto& R){return R.Target.Get()==Target;});
 if(Index==INDEX_NONE||!Target||!Mist->Residues[Index].Target.IsValid())return;
 auto& Mark=Mist->Residues[Index];
 if(CultSghllor::Consume(Mark.Target->GetUniqueID(),Target->GetUniqueID(),Now(P->GetWorld()),Mark.End,true)) {
  Mist->Residues.RemoveAt(Index);
  P->EmitAbilityBurst(uint8(CultAbilityFX::ELook::Prism),uint8(CultAbilityFX::EEvent::Contact),Point,P->AimRotation().Vector(),160);
 }
}
UStaticMeshComponent* ACultSghllorMist::CopyMist(bool Local) {
 if(!Model.IsValid()||Model->Parts().Num()!=3)return nullptr;
 const auto* Source=Cast<UStaticMeshComponent>(Model->Parts()[1]);if(!Source)return nullptr;
 auto* C=NewObject<UStaticMeshComponent>(this);C->SetupAttachment(RootComponent);
 C->SetStaticMesh(Source->GetStaticMesh());C->SetMaterial(0,Source->GetMaterial(0));
 C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);C->SetOnlyOwnerSee(Local);
 C->ComponentTags.Add(Local?TEXT("CultColourFirstPersonMist"):TEXT("CultColourResidue"));C->RegisterComponent();return C;
}
void ACultSghllorMist::Tick(float Dt) {
 Super::Tick(Dt);auto* P=Cast<ACultUlhuPlayerPawn>(GetOwner());if(!P)return;
 if(!Enabled(P)||P->MatchDead()) {if(HasAuthority())Destroy();else SetActorHiddenInGame(true);return;}
 if(!Model.IsValid()) {TArray<AActor*> Attached;P->GetAttachedActors(Attached);for(auto* A:Attached) if(auto* M=Cast<ACultCharacterModel>(A))Model=M;}
 if(!Model.IsValid()||Model->Parts().Num()!=3)return;
 const float Time=Now(GetWorld());
 if(!Match.IsValid()) Match=ACultMatchDirector::Find(GetWorld());
 if(Match.IsValid()&&Match->IsOver()) {if(HasAuthority())Destroy();return;}
 if(HasAuthority()) Residues.RemoveAll([&](const auto& R){
  if(!R.Target.IsValid())return true;
  const auto* F=Match.IsValid()?Match->Fighter(R.Target.Get()):nullptr;
  return !F||!CultSghllor::Valid(Time,R.End,R.Life,F->Deaths,R.Target->GetHealth()>0&&!R.Target->MatchDead());
 });
 const auto& A=P->AttackPlayback();const float Age=GetWorld()->GetTimeSeconds()-A.Began;
 auto G=CultSghllor::Gesture(Age,A.Contact,A.Duration,A.Move==CultAttackMotion::EMove::Primary);
 if(P->IsAimingSecondary()) G={.65f,0,0};
 if(P->IsLocallyControlled()) if(auto* Camera=P->FindComponentByClass<UCameraComponent>()) {
  while(ViewMist.Num()<2) {auto* C=CopyMist(true);if(!C)break;C->AttachToComponent(Camera,FAttachmentTransformRules::KeepRelativeTransform);ViewMist.Add(C);}
  for(int I=0;I<ViewMist.Num();++I) {
   auto* C=ViewMist[I].Get();C->SetVisibility(!P->IsThirdPerson()&&!P->IsIncapacitated()&&!P->IsHidden());
   C->SetRelativeLocation(FVector(65-G.Draw*4+G.Snap*5,I?24:-24,-42-G.Vent*4));
   C->SetRelativeRotation(FRotator(90,I?10:-10,0));
   // 100cm source plane: top edge <=-14cm, always below the sightline.
   C->SetWorldScale3D(FVector(.45f+G.Vent*.1f,.45f+G.Snap*.1f,.45f));
  }
 }
 while(MarkMist.Num()<Residues.Num()*2) {auto* C=CopyMist(false);if(!C)break;MarkMist.Add(C);}
 for(int I=0;I<MarkMist.Num();++I) {
  const int Index=I/2;auto* C=MarkMist[I].Get();const bool Valid=Residues.IsValidIndex(Index)&&Residues[Index].Target.IsValid()&&Residues[Index].End>Time;
  C->SetVisibility(Valid);if(!Valid)continue;
  auto* T=Residues[Index].Target.Get();const float R=FMath::Clamp(T->GetSimpleCollisionRadius(),55.f,220.f);
  C->SetWorldLocation(T->GetActorLocation());C->SetWorldRotation(FRotator(90,Time*24+(I%2?90:0),0));C->SetWorldScale3D(FVector(R/50,R/50,1));
 }
}
