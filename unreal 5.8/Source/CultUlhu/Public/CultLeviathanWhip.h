#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CultLeviathanWhip.generated.h"
class ACultUlhuPlayerPawn;
UCLASS()
class ACultLeviathanWhip : public AActor {
 GENERATED_BODY()
public:
 ACultLeviathanWhip();
 static ACultLeviathanWhip* Find(const ACultUlhuPlayerPawn* Pawn);
 bool Active() const;
 bool Strike(bool Lateral);
 virtual void BeginPlay() override;
 virtual void Tick(float Delta) override;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
private:
 UPROPERTY() TObjectPtr<class UProceduralMeshComponent> Flesh;
 UPROPERTY() TObjectPtr<class UPoseableMeshComponent> Creature;
 UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> PoisonSurface;
 UFUNCTION(NetMulticast,Unreliable) void PoisonSplash(FVector Point,FVector Normal,float Size);
 UPROPERTY(Replicated) float Expires=0;
 UPROPERTY(Replicated) float Started=-100;
 UPROPERTY(Replicated) bool SideSwing=false;
 UPROPERTY(Replicated) int32 SwingSign=1;
 UPROPERTY(Replicated) FVector Aim=FVector::ForwardVector;
 float LastAge=-1,NextAttack=0;
 bool Cracked=false;
 TSet<TWeakObjectPtr<AActor>> Struck;
 struct FPoison {int Ticks=0,Buildup=0;float Next=0;};
 TMap<TWeakObjectPtr<AActor>,FPoison> Poison;
 float Now() const;
 FVector Hand() const;
 FVector Origin() const;
 FVector Tip(float Age) const;
 void Contact(AActor* Target,FVector Point);
 void Present();
};
