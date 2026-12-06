#pragma once
#include "CultBlackglassHUD.h"
#include "CultMatchUnit.h"
#include "Engine/World.h"
#include "Engine/Level.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Components/PrimitiveComponent.h"

namespace CultDominationMap {
struct FPiece {FBox Bounds;bool Walk=false;TWeakObjectPtr<UPrimitiveComponent> Source;};
struct FCache:public TSharedFromThis<FCache> {
 TWeakObjectPtr<UWorld> World;TWeakObjectPtr<AActor> Arena;
 TArray<FPiece> Pieces;TArray<TWeakObjectPtr<AActor>> Pending;
 TArray<TPair<TWeakObjectPtr<USceneComponent>,FDelegateHandle>> TransformHandles;
 TSet<TWeakObjectPtr<UPrimitiveComponent>> IgnoredMoves;
 CultBlackglass::FBoundsPolicy Policy;
 FDelegateHandle SpawnHandle,DestroyHandle,RegisterHandle,LevelHandle;
 FCache(UWorld* W,AActor* A):World(W),Arena(A){}
 void Changed(){Policy.Invalidate();}
 void Spawned(AActor* A) {
  // Tags are commonly assigned AFTER SpawnActor returns: inspect next HUD draw.
  // Never retain fighters, units, positions, team state or visibility snapshots.
  if(A&&!A->IsA<APawn>()&&!A->IsA<ACultMatchUnit>()) Pending.AddUnique(A);
 }
 void Destroyed(AActor* A){if(A&&A->ActorHasTag(TEXT("MatchArena"))) Changed();}
 void Moved(USceneComponent* C,EUpdateTransformFlags,ETeleportType) {
  // Cosmetic non-colliding animation never invalidates the physical map.
  if(auto* Mesh=Cast<UPrimitiveComponent>(C)) {
   if(Mesh->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) Changed();
   else IgnoredMoves.Add(Mesh);
  }
 }
 void ClearWatches() {for(const auto& Pair:TransformHandles) if(auto* C=Pair.Key.Get()) C->TransformUpdated.Remove(Pair.Value);TransformHandles.Reset();}
 void Connect() {
  if(auto* W=World.Get()) {
   SpawnHandle=W->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateSP(AsShared(),&FCache::Spawned));
   DestroyHandle=W->AddOnActorDestroyedHandler(FOnActorDestroyed::FDelegate::CreateSP(AsShared(),&FCache::Destroyed));
   RegisterHandle=W->AddOnPostRegisterAllActorComponentsHandler(FOnPostRegisterAllActorComponents::FDelegate::CreateSP(AsShared(),&FCache::Spawned));
   LevelHandle=W->OnLevelsChanged().AddSP(AsShared(),&FCache::Changed);
  }
 }
 ~FCache() {
  ClearWatches();
  if(auto* W=World.Get()) {
   W->RemoveOnActorSpawnedHandler(SpawnHandle);W->RemoveOnActorDestroyedHandler(DestroyHandle);
   W->RemoveOnPostRegisterAllActorComponentsHandler(RegisterHandle);W->OnLevelsChanged().Remove(LevelHandle);
  }
 }
 const TArray<FPiece>& Read() {
  auto* W=World.Get();auto* A=Arena.Get();if(!W||!A){Pieces.Reset();return Pieces;}
  for(const auto& Candidate:Pending) if(Candidate.IsValid()&&Candidate->ActorHasTag(TEXT("MatchArena"))) Changed();
  Pending.Reset();
  for(auto It=IgnoredMoves.CreateIterator();It;++It) {
   if(!It->IsValid()) It.RemoveCurrent();
   else if(It->Get()->GetCollisionEnabled()!=ECollisionEnabled::NoCollision) {Changed();It.RemoveCurrent();}
  }
  const CultBlackglass::FStamp Key{std::uint64_t(W->GetUniqueID()),std::uint64_t(A->GetUniqueID()),std::uint64_t(W->PersistentLevel?W->PersistentLevel->GetUniqueID():0)};
  if(!Policy.NeedsRefresh(Key)) return Pieces;
  Pieces.Reset();ClearWatches();IgnoredMoves.Reset();
  // Cold/revision path only. Empty/loading arenas commit too; spawn/level events
  // invalidate them later rather than scanning a missing arena every HUD frame.
  for(TActorIterator<AActor> It(W);It;++It) {
   if(!It->ActorHasTag(TEXT("MatchArena"))||It->ActorHasTag(TEXT("CultMatchFloor"))) continue;
   TInlineComponentArray<UPrimitiveComponent*,1> Components(*It);
   for(auto* Mesh:Components) {
    // Eligibility stays live in Draw, including collision toggles. Only bounds
    // and immutable route classification are retained; no actor visibility.
    const FBox Bounds=Mesh->Bounds.GetBox();
    Pieces.Add({Bounds,It->ActorHasTag(TEXT("CultMatchWalkSurface")),Mesh});
    TransformHandles.Add({Mesh,Mesh->TransformUpdated.AddSP(AsShared(),&FCache::Moved)});
   }
  }
  Policy.Commit(Key);return Pieces;
 }
};
inline const TArray<FPiece>& Bounds(UWorld* W,AActor* Arena) {
 static TMap<TWeakObjectPtr<UWorld>,TSharedPtr<FCache>> Caches;
 for(auto It=Caches.CreateIterator();It;++It) if(!It.Key().IsValid()||!It.Value()->Arena.IsValid()) It.RemoveCurrent();
 auto& Cache=Caches.FindOrAdd(W);
 if(!Cache.IsValid()||Cache->Arena.Get()!=Arena) {Cache=MakeShared<FCache>(W,Arena);Cache->Connect();}
 return Cache->Read();
}
}
