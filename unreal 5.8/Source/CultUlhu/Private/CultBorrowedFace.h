#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CultBorrowedFace.generated.h"
class ACultUlhuPlayerPawn;
class ACultSkillAttack;
UCLASS(Transient)
class ACultBorrowedFace : public AActor {
 GENERATED_BODY()
public:
 ACultBorrowedFace();
 static void Spawn(ACultUlhuPlayerPawn* Pawn,ACultSkillAttack* Parent,FVector Point,float Windup,float Life);
 void Tick(float DeltaSeconds) override;
 void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
 UPROPERTY(Replicated) TObjectPtr<ACultUlhuPlayerPawn> Source;
 UPROPERTY(Replicated) TObjectPtr<ACultSkillAttack> Attack;
 UPROPERTY(Replicated) float BeganAt=0;
 UPROPERTY(Replicated) float ContactAt=0;
 UPROPERTY(Replicated) float EndsAt=0;
 UPROPERTY() TObjectPtr<class UPoseableMeshComponent> Likeness;
 UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> Rim;
 FVector OriginalScale=FVector::OneVector;
 double LastShown=0;
 bool Attempted=false;
 void CopyLikeness();
};
