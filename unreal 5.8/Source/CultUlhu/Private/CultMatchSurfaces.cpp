#include "CultMatchSurfaces.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshActor.h"
#include "Components/MeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
namespace {
TAutoConsoleVariable<int32> StoneEnabled(TEXT("cult.Match.Stone"),1,TEXT("Procedural world-aligned stone on tagged arena surfaces. Zero uses the original flat material."));
TAutoConsoleVariable<int32> DominationFinish(TEXT("cult.Domination.Refinement"),1,TEXT("Original broad Domination stone and architectural relief. Zero retains the previous presentation."));
}
bool CultMatchSurfaces::Enabled() { return StoneEnabled.GetValueOnGameThread()!=0; }
bool CultMatchSurfaces::RefinedDomination() { return DominationFinish.GetValueOnGameThread()!=0; }
UMaterialInterface* CultMatchSurfaces::StoneMaterial(bool Domination) {
 if(Domination&&RefinedDomination()) if(auto* New=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_DominationStone_v2"))) return New;
 return LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_MatchStone"));
}
int CultMatchSurfaces::Apply(UWorld* World,bool Stone,bool Domination) {
 auto* Base=Stone?StoneMaterial(Domination):LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_ArenaSurface"));
 if(!World||!Base) return 0;
 int Count=0;
 TMap<FString,UMaterialInstanceDynamic*> Shared;
 auto* Ground=Domination&&Stone?LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_Ground_DarkWilds")):nullptr;
 for(TActorIterator<AActor> It(World);It;++It) if(It->ActorHasTag(TEXT("CultMatchStoneSurface"))) {
  TArray<UMeshComponent*> Meshes; It->GetComponents(Meshes);
  for(auto* Mesh:Meshes) {
  for(int Slot=0;Slot<Mesh->GetNumMaterials();++Slot) {
  auto* Current=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot));
  auto Color=Current?Current->K2_GetVectorParameterValue(TEXT("Color")):FLinearColor(.12f,.16f,.18f);
  const bool Floor=Domination&&Stone&&It->ActorHasTag(TEXT("CultMatchFloor"));
  const auto Position=It->GetActorLocation();
  const bool Soil=Floor&&Ground&&FMath::Abs(Position.Y)>24000;
  const bool Ash=Soil&&FMath::Abs(Position.X)>14000;
  const float Masonry=It->ActorHasTag(TEXT("CultMatchRockSurface"))?0.f:1.f;
  if(Floor&&!Soil) Color=FMath::Abs(Position.Y)>14000?FLinearColor(.115f,.12f,.12f):FLinearColor(.095f,.125f,.145f);
  // Domination-only shared variants retain stone weathering/normal detail.
  // The existing ground texture supplies damp earth and dry ash shoulders;
  // objective paint, collision and every other mode keep their current path.
  const FString Key=Soil?(Ash?TEXT("Ash"):TEXT("DampSoil")):Color.ToString()+FString::SanitizeFloat(Masonry);
  auto* Mat=Domination?Shared.FindRef(Key):nullptr;
  if(!Mat) {
   Mat=UMaterialInstanceDynamic::Create(Soil?Ground:Base,Domination?static_cast<UObject*>(World):static_cast<UObject*>(*It));
   if(Soil) Mat->SetScalarParameterValue(TEXT("Roughness"),Ash?.90f:.72f);
   else {Mat->SetVectorParameterValue(TEXT("Color"),Color);if(Stone) Mat->SetScalarParameterValue(TEXT("Masonry"),Masonry);}
   if(Domination) Shared.Add(Key,Mat);
  }
  Mesh->SetMaterial(Slot,Mat);
  }
  ++Count;
  }
 }
 return Count;
}
