#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CultChaosShield.generated.h"

UCLASS()
class ACultChaosShield : public AActor {
 GENERATED_BODY()
public:
 static constexpr float HalfWidth=1900.f;
 static constexpr float Height=3250.f;
 static constexpr float Lifetime=10.f;
 ACultChaosShield();
 void Initialize(int InFaction,float Integrity);
 void MakeShell(float ShellHeight);
 // Deferred accepted placement only; no later resnapshot.
 void ConfigureFossilVeil(FVector Ground);
 void Absorb(float Amount,AActor* Source=nullptr,const FHitResult* Contact=nullptr);
 float Durability() const { return Remaining; }
 static bool FirstHostile(UWorld* World,AActor* Source,FVector Start,FVector End,
  const FCollisionShape& Shape,FQuat Rotation,FHitResult& Hit);
 void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
protected:
 void BeginPlay() override;
private:
 UPROPERTY() TObjectPtr<class UBoxComponent> Collision;
 UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Surface;
 UPROPERTY() TObjectPtr<class UStaticMeshComponent> ShellArt;
 UPROPERTY(Replicated) int Faction=INDEX_NONE;
 UPROPERTY(ReplicatedUsing=UpdateAppearance) uint8 FossilVariant=0;
 UPROPERTY(ReplicatedUsing=UpdateAppearance) uint8 ErosionStage=0;
 void AdvanceErosion(uint8 Stage);
 UPROPERTY(ReplicatedUsing=UpdateAppearance) float Remaining=1.f;
 UPROPERTY(Replicated) float Capacity=1.f;
 UPROPERTY(ReplicatedUsing=UpdateAppearance) bool SolidShell=false;
 UPROPERTY(ReplicatedUsing=UpdateAppearance) float ShellHeight=Height;
 float BuiltShellHeight=-1.f;
 void DrawShellIntegrity();
 UFUNCTION() void UpdateAppearance();
};
