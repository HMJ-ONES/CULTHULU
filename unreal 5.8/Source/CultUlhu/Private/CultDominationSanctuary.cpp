#include "CultDominationSanctuary.h"
#include "Engine/World.h"
#include "Engine/StaticMesh.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "EngineUtils.h"

namespace {
void Cosmetic(UStaticMeshComponent* Mesh) {
 Mesh->SetMobility(EComponentMobility::Movable);
 Mesh->SetCollisionProfileName(TEXT("NoCollision"));
 Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
 Mesh->SetGenerateOverlapEvents(false);Mesh->SetCanEverAffectNavigation(false);
 Mesh->SetCastShadow(false);Mesh->bUseAsOccluder=false;Mesh->bReceivesDecals=false;
 Mesh->SetForceDisableNanite(true);
}
}
void CultDominationSanctuary::Build(UWorld* World) {
 if(!World||World->GetNetMode()==NM_DedicatedServer) return;
 const FName Tag(TEXT("CultDominationSanctuary"));
 for(TActorIterator<AActor> It(World);It;++It) if(It->ActorHasTag(Tag)) return;
 auto* Owner=World->SpawnActor<AActor>();
 Owner->Tags.Append({TEXT("MatchArena"),Tag});Owner->SetActorEnableCollision(false);
 auto* Root=NewObject<USceneComponent>(Owner);Owner->SetRootComponent(Root);Owner->AddInstanceComponent(Root);Root->RegisterComponent();
 TMap<FString,UStaticMesh*> Assets;
 TMap<FString,UInstancedStaticMeshComponent*> Groves;
 auto Place=[&](const TCHAR* Name,double X,double Y,double Width,double Depth,double Height,double Yaw) {
  const FString Id(Name);
  UStaticMesh* Asset=Assets.FindRef(Id);
  if(!Asset) {
   const FString Path=TEXT("/Game/CultUlhu/World/")+Id+TEXT("/StaticMeshes/")+Id+TEXT(".")+Id;
   Asset=LoadObject<UStaticMesh>(nullptr,*Path);
   if(!Asset) {UE_LOG(LogTemp,Warning,TEXT("Sanctuary missing existing mesh: %s"),*Path);return;}
   Assets.Add(Id,Asset);
  }
  const auto Bounds=Asset->GetBoundingBox();const FVector Size=Bounds.GetSize();
  if(Size.GetMin()<=.001) return;
  // Uniform scale preserves authored trunks/roots. A conservative rotated XY
  // envelope must remain beyond the existing 45,800cm outer wall face.
  const double Radius=FMath::Sqrt(Width*Width+Depth*Depth)*.5;
  if(FMath::Abs(Y)-Radius<46500) return;
  const double Scale=FMath::Min3(Width/Size.X,Depth/Size.Y,Height/Size.Z);
  const FRotator Rotation(0,Yaw,0);
  const FVector Pivot(Bounds.GetCenter().X,Bounds.GetCenter().Y,Bounds.Min.Z);
  const FTransform Transform(Rotation,FVector(X,Y,0)-Rotation.RotateVector(Pivot*Scale),FVector(Scale));
  const bool Tree=Id==TEXT("tree-dead-large")||Id==TEXT("pine-dead-crooked");
  if(Tree) {
   auto* Grove=Groves.FindRef(Id);
   if(!Grove) {
    Grove=NewObject<UInstancedStaticMeshComponent>(Owner);Owner->AddInstanceComponent(Grove);Grove->SetupAttachment(Root);
    Grove->SetStaticMesh(Asset);Cosmetic(Grove);
    // Existing copies already support instancing; preserve imported atlas detail.
    for(int Slot=0;Slot<Grove->GetNumMaterials();++Slot) {
     const FString Path=FString::Printf(TEXT("/Game/CultUlhu/Materials/M_Living_%s_%d"),*Id.Replace(TEXT("-"),TEXT("_")),Slot);
     if(auto* Material=LoadObject<UMaterialInterface>(nullptr,*Path)) Grove->SetMaterial(Slot,Material);
    }
    Grove->RegisterComponent();Groves.Add(Id,Grove);
   }
   Grove->AddInstance(Transform,true);
  } else {
   // Small rubble groups reuse the imported material directly; no new material
   // usage flags/shader permutations or per-prop dynamic materials are needed.
   auto* Mesh=NewObject<UStaticMeshComponent>(Owner);Owner->AddInstanceComponent(Mesh);Mesh->SetupAttachment(Root);
   Mesh->SetStaticMesh(Asset);Cosmetic(Mesh);Mesh->RegisterComponent();Mesh->SetWorldTransform(Transform);
  }
 };
#define CULT_SANCTUARY_PROP(Name,X,Y,W,D,H,Yaw) Place(TEXT(Name),X,Y,W,D,H,Yaw);
#include "CultDominationSanctuary.inl"
#undef CULT_SANCTUARY_PROP
}
