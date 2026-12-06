#pragma once
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#if WITH_EDITOR
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkinWeightVertexBuffer.h"

// GetCPUSkinnedVertices recreates a render object and asserts under -nullrhi.
// This path measures the same base skin pose without creating GPU state.
inline bool CultPosedVertices(USkeletalMeshComponent& Skin,TArray<FVector3f>& Points) {
 const auto* Mesh=Skin.GetSkeletalMeshAsset();const auto* Data=Mesh?Mesh->GetResourceForRendering():nullptr;
 if(!Data||Data->LODRenderData.IsEmpty()) return false;
 const auto& LOD=Data->LODRenderData[0];const auto* Weights=Skin.GetSkinWeightBuffer(0);
 if(!Weights||!LOD.StaticVertexBuffers.PositionVertexBuffer.GetAllowCPUAccess()||!Weights->GetNeedsCPUAccess()) return false;
 TArray<FMatrix44f> Matrices;Skin.GetCurrentRefToLocalMatrices(Matrices,0);
 USkinnedMeshComponent::ComputeSkinnedPositions(&Skin,Points,Matrices,LOD,*Weights);
 return !Points.IsEmpty();
}
#endif

inline FBox CultPresentationBounds(const TArray<TObjectPtr<UMeshComponent>>& Parts,int32* SkinVertices=nullptr) {
 FBox Bounds(ForceInit);
 for(UMeshComponent* Part:Parts) {
  if(!Part) continue;
#if WITH_EDITOR
  if(auto* Skin=Cast<USkeletalMeshComponent>(Part)) {
   TArray<FVector3f> Points;
   if(CultPosedVertices(*Skin,Points)) {
    if(SkinVertices) *SkinVertices+=Points.Num();
    for(const auto& Point:Points) Bounds+=Part->GetComponentTransform().TransformPosition(FVector(Point));
    continue;
   }
  }
#endif
  if(auto* Static=Cast<UStaticMeshComponent>(Part)) {
   if(UStaticMesh* Mesh=Static->GetStaticMesh()) Bounds+=Mesh->GetBoundingBox().TransformBy(Part->GetComponentTransform());
  } else {Part->UpdateBounds();Bounds+=Part->Bounds.GetBox();}
 }
 return Bounds;
}
