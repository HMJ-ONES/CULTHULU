#include "CultModelAuditCommandlet.h"
#include "CultCharacterModel.h"
#include "CultModelGeometry.h"
#include "CultUlhuGameInstance.h"
#include "Components/MeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "HAL/FileManager.h"
#if WITH_EDITOR
#include "SkeletalRenderPublic.h"
#endif

UCultModelAuditCommandlet::UCultModelAuditCommandlet() {
 IsClient=false;IsEditor=true;LogToConsole=true;
}
int32 UCultModelAuditCommandlet::Main(const FString& Params) {
#if WITH_EDITOR
 const auto Values=UWorld::InitializationValues().AllowAudioPlayback(false).CreatePhysicsScene(false).CreateNavigation(false).CreateAISystem(false).ShouldSimulatePhysics(false).SetTransactional(false);
 auto* World=UWorld::CreateWorld(EWorldType::EditorPreview,false,TEXT("CultModelGeometryAudit"),nullptr,true,ERHIFeatureLevel::Num,&Values);
 if(!World) return 1;
 TArray<TSharedPtr<FJsonValue>> Rows;bool Passed=true;
 for(const auto& Entry:UCultUlhuGameInstance::Roster()) {
  auto Row=MakeShared<FJsonObject>();Row->SetStringField(TEXT("id"),Entry.Id);Row->SetNumberField(TEXT("canonical_height_m"),Entry.HeightM);
  auto* Model=World->SpawnActor<ACultCharacterModel>();
  const bool Loaded=Model&&Model->Initialize(Entry.Id,true);
  Row->SetBoolField(TEXT("loaded"),Loaded);FBox Actual(ForceInit);int32 Parts=0,Vertices=0;
  if(Loaded) for(UMeshComponent* Part:Model->Parts()) {
   if(!Part) continue;++Parts;
   if(auto* Skin=Cast<USkeletalMeshComponent>(Part)) {
    Skin->TickAnimation(0,false);Skin->RefreshBoneTransforms();
    TArray<FVector3f> Points;
    if(CultPosedVertices(*Skin,Points)) {
     Vertices+=Points.Num();
     for(const auto& Point:Points) Actual+=Skin->GetComponentTransform().TransformPosition(FVector(Point));
    } else {Skin->UpdateBounds();Actual+=Skin->Bounds.GetBox();}
   } else if(auto* Static=Cast<UStaticMeshComponent>(Part)) {
    if(UStaticMesh* Mesh=Static->GetStaticMesh()) Actual+=Mesh->GetBoundingBox().TransformBy(Static->GetComponentTransform());
   }
  }
  const bool Finite=Actual.IsValid&&!Actual.Min.ContainsNaN()&&!Actual.Max.ContainsNaN()&&Actual.GetSize().Z>.001;
  Row->SetNumberField(TEXT("mesh_parts"),Parts);Row->SetNumberField(TEXT("cpu_skin_vertices"),Vertices);
  Row->SetBoolField(TEXT("finite_geometry"),Finite);
  if(Finite) {
   Row->SetNumberField(TEXT("normalized_height_cm"),Actual.GetSize().Z);
   Row->SetNumberField(TEXT("feet_z_cm"),Actual.Min.Z);
   Row->SetNumberField(TEXT("center_xy_cm"),Actual.GetCenter().Size2D());
   TArray<TSharedPtr<FJsonValue>> Bounds;for(double V:{Actual.Min.X,Actual.Min.Y,Actual.Min.Z,Actual.Max.X,Actual.Max.Y,Actual.Max.Z}) Bounds.Add(MakeShared<FJsonValueNumber>(V));
   Row->SetArrayField(TEXT("actual_bounds"),Bounds);
   const bool Special=Entry.Id==TEXT("nug_and_yeb")||Entry.Id==TEXT("sghllor");
   const bool Fit=Special||(FMath::Abs(Actual.GetSize().Z-180.)<18.&&FMath::Abs(Actual.Min.Z)<18.&&Actual.GetCenter().Size2D()<100.);
   Row->SetBoolField(TEXT("height_and_origin_fit"),Fit);Passed&=Fit;
  }
  Passed&=Loaded&&Parts>0&&Finite;Rows.Add(MakeShared<FJsonValueObject>(Row));
  UE_LOG(LogTemp,Display,TEXT("[CultModelAudit] %s loaded=%d parts=%d height=%.3f feet=%.3f"),*Entry.Id,Loaded,Parts,Finite?Actual.GetSize().Z:0.,Finite?Actual.Min.Z:0.);
  if(Model) Model->Destroy();
 }
 auto Root=MakeShared<FJsonObject>();Root->SetBoolField(TEXT("passed"),Passed);Root->SetArrayField(TEXT("characters"),Rows);
 Root->SetStringField(TEXT("limits"),TEXT("Asset-only CPU posed geometry; no gameplay, rendering, preview pixels, FPS or multiplayer test."));
 FString Text;FJsonSerializer::Serialize(Root,TJsonWriterFactory<>::Create(&Text));
 const FString Folder=FPaths::ProjectSavedDir()/TEXT("RosterModelAudit20261203");IFileManager::Get().MakeDirectory(*Folder,true);
 FFileHelper::SaveStringToFile(Text,*(Folder/TEXT("actual_geometry.json")));
 World->DestroyWorld(false);return Passed?0:1;
#else
 return 1;
#endif
}
