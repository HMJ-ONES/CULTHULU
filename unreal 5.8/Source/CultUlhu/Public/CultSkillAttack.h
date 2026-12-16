#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CultSkillAttack.generated.h"

// Transient, visible geometry shared by player, bot and creature attacks.
UCLASS()
class CULTULHU_API ACultSkillAttack : public AActor {
 GENERATED_BODY()
public:
 ACultSkillAttack();
 enum class EShape { Bolt, Sweep, Sphere, GroundDisk, Cone, Beam };
 EShape Shape=EShape::Bolt;
 // Seed the first rendered frame before the periodic body snapshot arrives.
 UPROPERTY(Replicated) float Windup=.18f;
 UPROPERTY(Replicated) float Duration=.22f;
 UPROPERTY(Replicated) float Radius=35;
 UPROPERTY(Replicated) float Reach=2000;
 UPROPERTY(Replicated) float Speed=2400;
 UPROPERTY(Replicated) float HalfAngle=45;
 FVector PrimaryAim=FVector::ZeroVector;
 // Optional read-only lane metadata, populated only after the normal accepted
 // sweep/cover/once-only gates. Never a second target query or damage path.
 UPROPERTY(Replicated) bool bReportContactLane=false;
 // Dagon F only: immutable oriented crest; all other attacks retain the sphere.
 UPROPERTY(Replicated) bool bTideCrest=false;
 // Mi-Go Domination Q only; original projectile and budgets survive one bank.
 UPROPERTY(Replicated) bool bNeedleBank=false;
 UPROPERTY(Replicated) FVector NeedleBankDirection=FVector::ZeroVector;
 float ContactAxisDistance=0;
 bool ContactPenetrating=false;
 float Gravity=0.f;
 void ConfigureProjectileFlight(float BaseReach,bool LongFlight);
 float ProjectileDamageScale(FVector Contact) const;
 UPROPERTY(ReplicatedUsing=OnRep_Style) uint8 SignalStyle=0;
 UPROPERTY(Replicated) uint8 AbilityLook=0;
 UPROPERTY(Replicated) bool bTrackMuzzle=false;
 UPROPERTY(Replicated) bool bLimbStrike=false;
 UPROPERTY(ReplicatedUsing=OnRep_RockGuard) bool bRockGuard=false;
 UPROPERTY(Replicated) FVector RockExtents=FVector::ZeroVector;
 void ReleaseGuard(FVector Aim);
 bool IsGuarding() const { return bRockGuard; }
 void DamageGuard(float Amount,AActor* Source=nullptr);
 float GuardIntegrity=48.f;
 float ImpactPower=9.f;
 UPROPERTY(Replicated) FVector Direction=FVector::ForwardVector;
 // Only ward shots use a target lock; character and minion bolts remain physical skill shots.
 UPROPERTY(Replicated) TWeakObjectPtr<AActor> WardTarget;
 UPROPERTY(Replicated) bool WardLocked=false;
 // Native countdown avoids the slower generic snapshot and initial GameState
 // clock skew when a guest is still completing travel into a match.
 UPROPERTY(ReplicatedUsing=OnRep_WardCountdown) float WardChargeRemaining=0;
 float WardReleaseRemaining() const;
 TFunction<bool(AActor*)> TargetFilter;
 FVector ProjectilePosition() const { return Previous; }
 TFunction<void(AActor*,FVector)> Hit;
 TFunction<void(const FHitResult&)> Impact;
 TFunction<void(FVector)> Finished;
 virtual void BeginPlay() override;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
 virtual void Tick(float Dt) override;
 bool IsWindingUp() const { return Age<Windup; }
 float WindupProgress() const { return Windup>0?FMath::Clamp(Age/Windup,0.f,1.f):1.f; }
 float TimeUntilActive() const { return FMath::Max(0.f,Windup-Age); }
 static float HealthOf(AActor* Actor);
 static bool Alive(AActor* Actor);
 static bool Enemy(AActor* Source,AActor* Other);
 bool GazeReaches(const AActor* Defender) const;
 static bool Clear(UWorld* W,FVector From,FVector To,AActor* Source,AActor* Target);
 static bool AreaContact(EShape Kind,FVector Origin,FVector Direction,float Reach,float Radius,float HalfAngle,AActor* Target,FVector& Point);
 // Return net health lost across the contact, capped at the original health.
 static float Hurt(AActor* Target,float Damage,AActor* Source,FVector Point);
private:
 friend struct FCultSaveAccess;
 friend struct FCultAttackPresentationTestAccess;
 UFUNCTION() void OnRep_WardCountdown();
 UFUNCTION() void OnRep_Style();
 UFUNCTION() void OnRep_RockGuard();
 void PositionGuard();
 void UpdateLimbStrike();
 void ApplySignalStyle();
 FVector LaunchVelocity=FVector::ZeroVector;
 UPROPERTY() TObjectPtr<class UBoxComponent> GuardCollision;
 float WardCountdownReceivedAt=0;
 UPROPERTY(Replicated) uint8 InitialShape=0;
 UPROPERTY(Replicated) float Age=0;
 UPROPERTY(Replicated) float WarningServerStart=-1.f;
 float Travel=0;
 float FalloffStart=0;
 UPROPERTY(Replicated) float FadeAt=0;
 UPROPERTY(Replicated) float FadeSeconds=0;
 float FlightVisibility() const;
 float BornAt=0;
 bool FirstTick=true;
 bool InstantDeliveryResolved=false;
 bool LimbBlockedByGuard=false;
 bool SweepContactShown=false;
 // One committed sweep result. Zero also covers a stop at the muzzle.
 UPROPERTY(Replicated) FVector_NetQuantize BeamOffset=FVector::ZeroVector;
 FVector Origin,Previous,SweepOffset;
 TSet<TWeakObjectPtr<AActor>> Struck;
 UPROPERTY() class UStaticMeshComponent* Visual=nullptr;
 TWeakObjectPtr<class ACultCharacterModel> StrikeModel;
 struct FLimbSample { FVector Elbow,Hand; bool Valid=false; };
 FLimbSample LastLimbs[4];
 TArray<FVector> HandTrails[4];
 UPROPERTY() TObjectPtr<class UProceduralMeshComponent> FirstPersonSwing;
 void UpdateFirstPersonSwing();
 float LastLimbAge=-1.f;
 UPROPERTY() class UProceduralMeshComponent* Telegraph=nullptr;
 UPROPERTY() class UMaterialInstanceDynamic* SignalMaterial=nullptr;
 void BuildPresentation();
 void UpdatePresentation();
 void BuildWarningGeometry(bool Trail=false);
 UPROPERTY() TObjectPtr<class UProceduralMeshComponent> AbilityFilaments;
 TArray<FVector> FilamentPath;
 float LastFilamentUpdate=-1;
 void UpdateAbilityFilaments();
 void EmitAbilityFX(uint8 Event,FVector Point,FVector Axis,float Size);
 void Sweep(FVector A,FVector B,float R);
 bool TryNeedleBank(const FHitResult& Impact);
 bool BankedThisSweep=false;
 float BankFraction=0;
 FVector BankStart=FVector::ZeroVector;
 void Area();
 void ShowSegment(FVector A,FVector B,float Width);
};
