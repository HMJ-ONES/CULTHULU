#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CultBokrugDrowned.generated.h"
class ACultUlhuPlayerPawn;
class ACultCharacterModel;
class ACultMatchDirector;
class UPrimitiveComponent;
class UProceduralMeshComponent;
UCLASS()
class CULTULHU_API ACultBokrugDrowned:public AActor {
 GENERATED_BODY()
public:
 ACultBokrugDrowned();
 static bool Enabled(const ACultUlhuPlayerPawn* P);
 static ACultBokrugDrowned* Get(ACultUlhuPlayerPawn* P,bool Create=false);
 static void Land(ACultUlhuPlayerPawn* P,const FHitResult& Hit,bool BodyContact);
 static bool HasView(ACultUlhuPlayerPawn* P);
 virtual void Tick(float Dt) override;
 virtual void EndPlay(const EEndPlayReason::Type Reason) override;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
 UPROPERTY(Replicated) bool Pending=false;
 UPROPERTY(Replicated) FVector Point=FVector::ZeroVector;
 UPROPERTY(Replicated) float Deadline=0;
 UPROPERTY(Replicated) FVector_NetQuantizeNormal FloorNormal=FVector::UpVector;
 UPROPERTY() TObjectPtr<UProceduralMeshComponent> ViewMuzzle;
 TWeakObjectPtr<UPrimitiveComponent> Floor;
 TWeakObjectPtr<ACultCharacterModel> Model;
 TWeakObjectPtr<ACultMatchDirector> Match;
 UPROPERTY() TObjectPtr<UProceduralMeshComponent> Signal;
 TArray<FTransform> Rest;
 int32 SourceLife=-1;
 float NextDraw=0;
 void DrawRipple(ACultUlhuPlayerPawn* P,float Time);
 bool ViewAttempted=false;
 void Resolve(ACultUlhuPlayerPawn* P);
 void BuildView(ACultUlhuPlayerPawn* P);
};
