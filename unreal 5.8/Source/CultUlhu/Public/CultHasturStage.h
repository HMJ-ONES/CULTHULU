#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CultHasturStage.generated.h"
class ACultUlhuPlayerPawn;
class ACultCharacterModel;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;
UCLASS()
class CULTULHU_API ACultHasturStage:public AActor {
 GENERATED_BODY()
public:
 ACultHasturStage();
 static bool Enabled(const ACultUlhuPlayerPawn* P);
 static void Ensure(ACultUlhuPlayerPawn* P);
 virtual void Tick(float Dt) override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
 TWeakObjectPtr<ACultCharacterModel> Model;
 TWeakObjectPtr<UStaticMeshComponent> Mantle;
 FTransform Rest;bool Bound=false;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Fabric;
 UPROPERTY() TObjectPtr<UStaticMeshComponent> Slit;
 UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Glow;
};
