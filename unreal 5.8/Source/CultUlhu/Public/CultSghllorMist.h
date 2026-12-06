#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CultSghllorMist.generated.h"
class ACultUlhuPlayerPawn;
class ACultCharacterModel;
class ACultMatchDirector;
class UStaticMeshComponent;
USTRUCT()
struct FCultColourResidue {
 GENERATED_BODY()
 UPROPERTY() TWeakObjectPtr<ACultUlhuPlayerPawn> Target;
 UPROPERTY() float End=0;
 UPROPERTY() int32 Life=0;
};
// Visual-only geometry; residue eligibility is authoritative, per source/life.
UCLASS()
class CULTULHU_API ACultSghllorMist:public AActor {
 GENERATED_BODY()
public:
 ACultSghllorMist();
 static bool Enabled(const ACultUlhuPlayerPawn* P);
 static ACultSghllorMist* Get(ACultUlhuPlayerPawn* P,bool Create=false);
 static void Mark(ACultUlhuPlayerPawn* P,AActor* Target);
 static bool Primed(ACultUlhuPlayerPawn* P,AActor* Target);
 static void Confirm(ACultUlhuPlayerPawn* P,AActor* Target,FVector Point);
 virtual void Tick(float Dt) override;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
private:
 UPROPERTY(Replicated) TArray<FCultColourResidue> Residues;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> ViewMist;
 UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> MarkMist;
 TWeakObjectPtr<ACultCharacterModel> Model;
 TWeakObjectPtr<ACultMatchDirector> Match;
 UStaticMeshComponent* CopyMist(bool Local);
};
