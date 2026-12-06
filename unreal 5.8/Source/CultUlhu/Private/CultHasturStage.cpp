#include "CultHasturStage.h"
#include "CultHasturPolicy.h"
#include "CultCharacterModel.h"
#include "CultUlhuPlayerPawn.h"
#include "CultUlhuGameInstance.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
ACultHasturStage::ACultHasturStage() {
 bReplicates=true;bNetUseOwnerRelevancy=true;SetReplicateMovement(true);SetNetUpdateFrequency(5);
 PrimaryActorTick.bCanEverTick=true;RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("StageOrigin"));
}
bool ACultHasturStage::Enabled(const ACultUlhuPlayerPawn* P) {
 const auto* G=P?Cast<UCultUlhuGameInstance>(P->GetGameInstance()):nullptr;
 return P&&!P->MatchDead()&&P->GetCharacterId()==TEXT("hastur")&&G&&G->SelectedMode==ECultPlayMode::Domination&&!P->GetWorld()->GetName().Contains(TEXT("L_MainMenu"));
}
void ACultHasturStage::Ensure(ACultUlhuPlayerPawn* P) {
 if(!Enabled(P)||!P->HasAuthority())return;
 TArray<AActor*> Attached;P->GetAttachedActors(Attached);
 for(auto* A:Attached) if(A->IsA<ACultHasturStage>()&&!A->IsActorBeingDestroyed())return;
 FActorSpawnParameters Params;Params.Owner=P;
 if(auto* Stage=P->GetWorld()->SpawnActor<ACultHasturStage>(P->GetActorLocation(),FRotator::ZeroRotator,Params)) Stage->AttachToActor(P,FAttachmentTransformRules::KeepWorldTransform);
}
void ACultHasturStage::Tick(float Dt) {
 Super::Tick(Dt);auto* P=Cast<ACultUlhuPlayerPawn>(GetOwner());if(!P)return;
 if(!Enabled(P)) {if(HasAuthority())Destroy();else SetActorHiddenInGame(true);return;}
 if(!Model.IsValid()) {TArray<AActor*> Attached;P->GetAttachedActors(Attached);for(auto* A:Attached) if(auto* M=Cast<ACultCharacterModel>(A))Model=M;}
 if(!Model.IsValid())return;
 if(!Mantle.IsValid()) for(const auto& Part:Model->Parts()) if(auto* C=Cast<UStaticMeshComponent>(Part);C&&C->GetStaticMesh()&&C->GetStaticMesh()->GetName()==TEXT("SM_KingMantle")) {
  Mantle=C;Rest=C->GetRelativeTransform();Bound=true;AddTickPrerequisiteActor(Model.Get());break;
 }
 if(!Mantle.IsValid()||!Bound)return;
 const auto& A=P->AttackPlayback();
 const bool Curtain=A.Move==CultAttackMotion::EMove::Heavy;
 const auto G=CultHastur::Stage(Curtain?GetWorld()->GetTimeSeconds()-A.Began:-1,A.Contact,A.Duration,P->IsAimingSecondary());
 auto* Cloth=Mantle.Get();
 FTransform Pose=Rest;
 Pose.SetScale3D(Rest.GetScale3D()*FVector(1-.12f*G.Gather+.16f*G.Reveal,1+.09f*G.Reveal,1+.035f*G.Reveal));
 Pose.SetRotation(Rest.GetRotation()*FQuat(FVector::UpVector,FMath::DegreesToRadians(6.f*G.Reveal)));
 Cloth->SetRelativeTransform(Pose);
 if(!Slit) {
  Slit=NewObject<UStaticMeshComponent>(this);Slit->SetupAttachment(RootComponent);
  Slit->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane")));
  Slit->SetCollisionEnabled(ECollisionEnabled::NoCollision);Slit->SetGenerateOverlapEvents(false);Slit->SetCanEverAffectNavigation(false);Slit->SetCastShadow(false);
  if(auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_AttackSignal"))) {
   Glow=UMaterialInstanceDynamic::Create(Material,this);Glow->SetVectorParameterValue(TEXT("Color"),FLinearColor(.85f,.62f,.23f));Slit->SetMaterial(0,Glow);
  }
  Slit->RegisterComponent();
 }
 const FBox Box=Cloth->CalcBounds(FTransform::Identity).GetBox();
 Slit->SetWorldLocation(Cloth->GetComponentTransform().TransformPosition(Box.GetCenter()+FVector(Box.GetExtent().X+1,0,Box.GetExtent().Z*.3f)));
 Slit->SetWorldRotation(Cloth->GetComponentRotation()+FRotator(90,0,0));
 Slit->SetWorldScale3D(FVector(.28,.02,1));Slit->SetVisibility(G.Gather>.01f&&!P->IsHidden()&&!P->IsIncapacitated()&&(!P->IsLocallyControlled()||P->IsThirdPerson()));
 if(Glow)Glow->SetScalarParameterValue(TEXT("Intensity"),.45f*G.Gather);
 if(P->IsLocallyControlled()) if(auto* Camera=P->FindComponentByClass<UCameraComponent>()) {
  while(Fabric.Num()<2) {
   auto* C=NewObject<UStaticMeshComponent>(this);C->SetupAttachment(Camera);C->SetStaticMesh(Cloth->GetStaticMesh());C->SetMaterial(0,Cloth->GetMaterial(0));
   C->SetOnlyOwnerSee(true);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetGenerateOverlapEvents(false);C->SetCanEverAffectNavigation(false);C->SetCastShadow(false);C->RegisterComponent();Fabric.Add(C);
  }
  const float Scale=22.f/FMath::Max(1.f,float(Box.GetSize().Z));
  for(int I=0;I<2;++I) {
   auto* C=Fabric[I].Get();C->SetVisibility(!P->IsThirdPerson()&&!P->IsIncapacitated()&&!P->IsHidden());
   C->SetRelativeRotation(FRotator(0,I?8:-8,0));C->SetWorldScale3D(FVector(Scale*(1+.07f*G.Reveal)));
   // Actual mantle geometry, centered low; not invented hands or a native crop.
   C->SetRelativeLocation(FVector(65,I?30:-30,-42)-Box.GetCenter()*Scale+FVector(-G.Gather*2,0,-G.Reveal*2));
  }
 }
}
void ACultHasturStage::EndPlay(const EEndPlayReason::Type Reason) {
 if(Mantle.IsValid()&&Bound)Mantle->SetRelativeTransform(Rest);
 Super::EndPlay(Reason);
}
