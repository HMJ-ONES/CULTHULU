#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CultTwinAcid.generated.h"
class ACultUlhuPlayerPawn;
class ACultCharacterModel;
class ACultMatchDirector;
class UStaticMeshComponent;
class UMeshComponent;
USTRUCT()
struct FCultAcidPool {
 GENERATED_BODY()
 UPROPERTY() FVector Point=FVector::ZeroVector;
 UPROPERTY() float End=0;
 UPROPERTY() int32 Id=0;
};
// Only this actor owns Domination twin acid state. Damage is server-only;
// replicated pools/jet endpoints feed cosmetic meshes, not client hit tests.
UCLASS()
class CULTULHU_API ACultTwinAcid:public AActor {
 GENERATED_BODY()
public:
 ACultTwinAcid();
 static bool Enabled(const ACultUlhuPlayerPawn* Pawn);
 static ACultTwinAcid* Get(ACultUlhuPlayerPawn* Pawn,bool Create=false);
 bool Primary();
 void Collect(bool Held);
 UFUNCTION(Server,Unreliable) void ServerJetAim(FVector_NetQuantize Origin,FVector_NetQuantizeNormal Direction);
 UFUNCTION(Server,Reliable) void ServerCancelTwin();
 FString Hint() const;
 virtual void Tick(float Dt) override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
 UPROPERTY(Replicated) TArray<FCultAcidPool> Pools;
 UPROPERTY(Replicated) int32 Charges=0;
 UPROPERTY(Replicated) bool Inhaling=false;
 UPROPERTY(Replicated) bool Jet=false;
 UPROPERTY(Replicated) float JetUntil=0;
 UPROPERTY() TObjectPtr<class UProceduralMeshComponent> PoolRims;
 float NextRimUpdate=0;
 void DrawPools();
 UPROPERTY(Replicated) FVector JetStart=FVector::ZeroVector;
 UPROPERTY(Replicated) FVector JetEnd=FVector::ZeroVector;
 UPROPERTY(Replicated) float SpitAt=-100;
 UPROPERTY(Replicated) FVector CollectedFrom=FVector::ZeroVector;
 UPROPERTY(Replicated) float CollectedAt=-100;
 UPROPERTY() TArray<TObjectPtr<UMeshComponent>> Vents;
 UPROPERTY() TArray<TObjectPtr<UMeshComponent>> ViewVents;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> PoolMeshes;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> JetMesh;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> InhaleMesh;
 TWeakObjectPtr<ACultCharacterModel> Model;
 TWeakObjectPtr<ACultMatchDirector> Match;
 TWeakObjectPtr<ACultUlhuPlayerPawn> Pawn;
 FVector RestScale[2];bool HaveRest=false;
 UPROPERTY(Replicated) float ReleasedAt=-100;
 float YebPose=0;
 void CancelActions();
 int PulseSlots[2]={};float PulseSamples[2]={};uint32 PulseTargets[2]={};
 float NextAim=0,SteerAt=-100;FVector SteerPoint=FVector::ZeroVector;bool CancelSent=false;
 float Clock=0,NextStep=0,LastStep=0,NextSpit=0,HeldAt=-100;
 int32 Serial=0;
 bool SpitPending=false;float FireAt=0;
 struct FDot {TWeakObjectPtr<AActor> Target;float End=0,Next=0;};
 TArray<FDot> Dots;
 TArray<TWeakObjectPtr<AActor>> Shots;
 bool HasBodies() const;
 FVector Mouth(int Twin) const;
 void PoolAt(FVector Impact);
 void FireSpit();
 void Step();
 void Present(float Dt);
 UStaticMeshComponent* Mesh(const TCHAR* Name,bool View=false);
 UMeshComponent* Vent(const TCHAR* Name,bool View=false);
};
