// CULT-ULHU player pawn: walkable kaiju with FP/TP camera switching.
//
// ACharacter with a spring-arm camera rig. No input assets required:
// WASD/arrows are polled in Tick, Space jumps, V toggles first/third
// person, Esc returns to the menu. Mouse-look reads raw mouse delta from
// the controller (no axis mappings needed).
//
// The pawn scales to the selected roster entity's canonical height
// (1 unit = 1 m modeling rule); the mesh itself arrives with the owner's
// FBX drops (Docs/CharacterPipeline.md) â€” until then the capsule carries it.
#pragma once

#include "CoreMinimal.h"
#include "CultControlProjection.h"
#include "CultAttackMotion.h"
#include "CultAllyHeal.h"
namespace cultulhu { struct SpellDef; }
#include "GameFramework/Character.h"

#include "CultUlhuPlayerPawn.generated.h"

class USpringArmComponent;
class UCameraComponent;

USTRUCT()
struct FCultTeamRally {
 GENERATED_BODY()
 UPROPERTY() FVector Point=FVector::ZeroVector;
 UPROPERTY() float ExpiresAt=0.f;
 bool Active(float MatchTime) const { return MatchTime<ExpiresAt; }
};

// The server merges caster effects. The owner mirrors that result until
// the next change, without running a second set of duration timers.
USTRUCT()
struct FCultOwnerControl {
 GENERATED_BODY()
 UPROPERTY() bool Stop=false;
 UPROPERTY() bool Fear=false;
 UPROPERTY() bool Stun=false;
 UPROPERTY() float Speed=1.f;
 UPROPERTY() FVector_NetQuantize Origin=FVector::ZeroVector;
 UPROPERTY() float HardControlReadyAt=0.f;

 bool Capture(const FCultControlProjection& State) {
  const bool Changed=Stop!=State.Stop||Fear!=State.Fear||Stun!=State.Stun||Speed!=State.Speed;
  Stop=State.Stop;
  Fear=State.Fear;
  Stun=State.Stun;
  Speed=State.Speed;
  Origin=Fear?State.Origin:FVector::ZeroVector;
  return Changed;
 }
 void Apply(FCultControlProjection& State) const {
  State.Stop=Stop;
  State.Fear=Fear;
  State.Stun=Stun;
  State.Speed=Speed;
  State.Origin=Origin;
 }
};

struct FCultImpactText { FVector Point; float Amount=0,Age=0; bool Killed=false; uint32 TargetId=0; };
struct FCultCastArea {
 int Slot=INDEX_NONE;
 FVector Center=FVector::ZeroVector;
 float Radius=0;
 FVector ShieldNormal=FVector::ZeroVector;
 float ShieldHeight=0;
 bool Valid=false, OutOfRange=false, ShellBlocked=false;
 FVector ShieldBase() const { return Center+FVector(0,0,4); }
 FTransform ShieldTransform() const {
  return FTransform(ShieldNormal.Rotation(),ShieldBase()+FVector(0,0,ShieldHeight*.5f));
 }
};
enum class ECultPlayerInput : uint8 { Jump, Primary, Heavy, Q, F, R, Interact, Stats, Command, Taunt, Count };
struct FCultCombatHUDData {
 FString Name,AbilityNames[3],RmbHint; float Health=0,MaxHealth=1,Stamina=0,MaxStamina=100,Cooldowns[3]={},DashCooldown=0; bool Swinging=false;
};
UCLASS(Blueprintable)
class CULTULHU_API ACultUlhuPlayerPawn : public ACharacter
{
	GENERATED_BODY()

public:
 virtual void CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult) override;
 virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;
 void ConfigurePlayer(const FString& Id,int32 Team=0) { CharacterId_=Id; Faction_=Team; bBotControlled_=false; }
 UFUNCTION(Server,Reliable) void ServerCombatInput(uint8 Action,bool Down,FVector_NetQuantize Origin,FVector_NetQuantizeNormal Direction);
 UFUNCTION(Client,Reliable) void ClientAbilityCommitted(uint8 Slot,float Cooldown);
 bool HoldingRock() const;
 bool CanFly() const;
 FLinearColor TeamColorFor(int ViewerFaction) const;
 void UpdateTeamAura();
 class UCapsuleComponent* CombatCapsule() const;
 bool RecentlyInCombat() const;
 bool PrimaryInReach(AActor* Target) const;
 void ApplyPrimaryCorrosion(AActor* Target);
 UFUNCTION(Server,Reliable) void ServerDash(FVector_NetQuantizeNormal Direction);
 UFUNCTION(Server,Reliable) void ServerSprint(bool Sprint);
 UFUNCTION(NetMulticast,Unreliable) void MulticastMotionCue(uint8 Kind,float Seconds);
 UFUNCTION(NetMulticast,Reliable) void MulticastAttackMotion(uint8 Move,uint8 Variant,float Contact,float Seconds,float ServerStart);
 UFUNCTION(NetMulticast,Unreliable) void MulticastAbilityBurst(uint8 Look,uint8 Event,FVector_NetQuantize Location,
                                                          FVector_NetQuantizeNormal Heading,float Size,float ServerStart);
 void EmitAbilityBurst(uint8 Look,uint8 Event,FVector Location,FVector Heading,float Size);
 void PlayAttackMotion(CultAttackMotion::EMove Move,float Contact,float Seconds,uint8 Variant=0);
 const CultAttackMotion::FPlayback& AttackPlayback() const { return AttackPlayback_; }
 bool HasAttackHold(CultAttackMotion::EMove Move) const { return HeldAttack_.Move==Move; }
 CultAttackMotion::FFrame AttackFrame() const;
 ACultUlhuPlayerPawn(const FObjectInitializer& ObjectInitializer=FObjectInitializer::Get());
 // Optional Enhanced Input and zero-asset keys share one physical press/release.
 void RoutePlayerInput(ECultPlayerInput Action,bool Down,bool Canceled=false);
 void CancelPendingInput();
 bool IsHoldingInteract() const { return InputHeld_[static_cast<int32>(ECultPlayerInput::Interact)]; }
 void SetEnhancedMove(FVector2D Value) { EnhancedMove_=Value; }
 void SetEnhancedSprint(bool Down) { EnhancedSprint_=Down; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	FVector FeetLocation() const;
	FRotator AimRotation() const;
	FHitResult CameraAim(float RangeCm = 25000.f, bool bCursor = false) const;
 FCultCastArea CastAreaPreview() const;
	int32 GetFaction() const { return Faction_; }
 const FString& GetCharacterId() const { return CharacterId_; }
	void ConfigureBot(const FString& Id, int32 Faction);
 void SetControlState(bool Stop,bool Fear,float Speed,FVector Origin,bool Stun=false,int32 Source=0) {
  // A short interrupt can end before the next control projection tick.
  if(Stop||Fear||Stun) MeleeBuffer_=0;
  if(Fear||Stun) CastPreviewSlot_=INDEX_NONE;
  Control_.Set(Source,Stop,Fear,Speed,Origin,Stun);
 }
	void SetBotAim(AActor* Target) { BotAim_ = Target; }
 AActor* GetBotAim() const { return BotAim_.Get(); }
	bool IsBot() const { return bBotControlled_; }
	bool IsRmbHeld() const;
 const FCultControlProjection& ControlState() const { return Control_; }
 float ControlEscapeFraction() const;
 bool IsAimingSecondary() const { return CastPreviewSlot_==3; }
	void Notify(const FString& Text);
	FString GetNotice() const { return NoticeTime_>0?Notice_:FString(); }
	float GetMaxHealth() const;
	FVector GetLastEffectLocation() const;
	void ReleaseHeavy();
	void AltPressed();
 void CommandReleased();
	void AltReleased();
	void ToggleStats();
 void TryJump();
 bool TryDash(FVector Direction);
 bool CanDash() const;
 float DashTravelDistance() const;
 void ResolveSkillHit(const cultulhu::SpellDef& Spell,AActor* Target,FVector Point,int Slot);
 bool IsEvading() const { return EvadeTime_>0; }
 bool IsDashing() const { return DashTime_>0; }
 float BotRangedReach() const;
 bool IsSwinging() const { return SwingTime_>0; }
 bool FallbackStrikeLimb(int Index,FVector& Elbow,FVector& Hand) const;
 FCultCombatHUDData CombatHUD() const;

 void StartMelee(float Damage,float Range=0,float Windup=CultAttackMotion::MeleeWindup,float Duration=CultAttackMotion::MeleeActive);
 void RecordCombatHit(AActor* Target,FVector Point,float Damage,bool Killed);
 void ConfirmEvade();
 const FCultAllyHeal& AllyHeal() const { return AllyHeal_; }
 void RecordBarrierContact(bool Defending,bool Broken);
 float BarrierCueTime() const { return BarrierCueTime_; }
 bool BarrierBroken() const { return bBarrierBroken_; }
 bool DefendingBarrier() const { return bDefendingBarrier_; }
 const TArray<FCultImpactText>& ImpactTexts() const { return ImpactTexts_; }
 float KillConfirmTime() const { return KillConfirmTime_; }
 float HurtFeedbackTime() const { return HurtFeedbackTime_; }
 float EvadeConfirmTime() const { return EvadeConfirmTime_; }
 FVector IncomingOrigin() const { return IncomingOrigin_; }
 bool HasIncomingDirection() const { return bIncomingDirection_; }
 AActor* CombatFocus() const { return CombatFocusTime_>0?CombatFocus_.Get():nullptr; }
 bool HasBufferedMelee() const { return MeleeBuffer_>0; }
 static constexpr float MeleeBufferWindow=.18f;
 float MeleeRecovery() const;
 float PrimaryRecoveryDuration() const;
 bool MeleePrimary() const;
 void TickCombatFeel(float Dt);
 void SetMatchDead();
 void RespawnMatch(FVector Feet);
 void RelocateMatch(FVector Feet);
 void MoveMatchToward(FVector Point,float Dt);
 void HealMatch(float Amount);
 bool IsIncapacitated() const { return Control_.Stun||Control_.Fear||bMatchDead_; }
 void MarkCombat();
 void SummonLandedDamage(float Actual);
 void UpdateRecovery(float Dt);
 int HealingAbilitySlot() const;
 float HealingRange() const;
 bool CanHealActor(AActor* Target) const;
 AActor* HealingPatient(AActor* Aimed,float Reach,bool& OutBlocked);
 void RecallMatch();
 void RematchConfirm();
 bool MatchDead() const { return bMatchDead_; }

 float HitConfirmTime() const { return HitConfirmTime_; }
	bool StatsVisible() const { return bStats_; }
 void ToggleFaith();
 void ToggleRegionMap();
 void FaithScrollUp();
 void FaithScrollDown();

	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Camera")
	void ToggleCamera();

	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Camera")
	bool IsThirdPerson() const { return bThirdPerson_; }

	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Menu")
	void ReturnToMenu();

	// Kaiju ground smash (left mouse): damages destructible buildings in a
	// radius, kicks the camera, plays the shockwave. The test tool for the
	// destruction pass until kit abilities are bridged into UE.
	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Destruction")
	void Smash();
	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Combat")
	void HeavyAttack();
	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Combat")
	void AbilityQ();
	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Combat")
	void AbilityF();
	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Combat")
	void AbilityR();
	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Interaction")
	void Interact();
	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Movement")
	void SetSprinting(bool bSprint);
	void LookYaw(float Value);
	void LookPitch(float Value);
	void ReceiveDamage(float Amount,AActor* Source=nullptr);
	float GetHealth() const;
	FString GetStatusText() const;

	// Small camera nudge (0..1 strength) â€” used by beast swipes.
	UFUNCTION(BlueprintCallable, Category = "CultUlhu|Destruction")
	void AddCameraKick(float Strength);

protected:
 bool InputHeld_[static_cast<int32>(ECultPlayerInput::Count)]={};
 FVector2D EnhancedMove_=FVector2D::ZeroVector;
 FVector ReadMovementIntent() const;
 float FlightReadyAt_=0;
 bool EnhancedSprint_=false;
	virtual void SetupPlayerInputComponent(UInputComponent* InputComponent) override;

private:
 void ResetCombatInput();
 UFUNCTION(Server,Reliable) void ServerCancelPendingInput();
 friend class ACultMatchDirector;
 UPROPERTY(Replicated) FCultTeamRally TeamRally_;
 friend class FCultKitRuntime;
 friend struct FCultSaveAccess;
 friend struct FCultCombatFeelTestAccess;
 friend struct FCultMatchTestAccess;
 friend struct FCultPlayabilityAccess;
 friend struct FCultTacticsTestAccess;
 friend struct FCultMobaMechanicsTestAccess;
	bool PlaceOnWalkableGround();
	void GuardTerrainBoundary();
	void AreaAttack(FVector Center, float Radius, float Damage);
	void PollMoveKeys(float DeltaSeconds);
 void UseAbility(int Slot,bool Held);
 void CommitAbility(int Slot);
 int CastPreviewSlot_=INDEX_NONE;

	UPROPERTY(VisibleAnywhere, Category = "CultUlhu|Camera")
	USpringArmComponent* SpringArm_ = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "CultUlhu|Camera")
	UCameraComponent* Camera_ = nullptr;
	UPROPERTY() class UStaticMeshComponent* VesselBody_ = nullptr;
 UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> VesselArms_;
 void CreateVesselArms();
 TArray<TPair<TWeakObjectPtr<UStaticMeshComponent>,FTransform>> VesselRest_;
 CultAttackMotion::FPlayback AttackPlayback_;
 CultAttackMotion::FPlayback HeldAttack_;
 void UpdateVesselMotion(float DeltaSeconds);

	float DashSpeed_=0;
 // Cosmetic receipts only. Damage and kill credit stay on authority.
 UFUNCTION(Client,Unreliable) void ClientCombatHit(AActor* Target,uint32 TargetId,FVector_NetQuantize Point,float Damage,bool Killed);
 UFUNCTION(Client,Unreliable) void ClientCombatHurt(FVector_NetQuantize Origin,bool Directional);
 UFUNCTION(Client,Unreliable) void ClientCombatEvade();
 UFUNCTION(Client,Unreliable) void ClientControlContact(int32 Slot,FVector_NetQuantize Point);
 UFUNCTION(Client,Unreliable) void ClientAllyHeal(float Gained,float ServerAt);
 FCultAllyHeal AllyHeal_;
 UFUNCTION(Client,Unreliable) void ClientBarrierContact(bool Defending,bool Broken);
 float BarrierCueTime_=0,NextBarrierCue_=0;
 bool bBarrierBroken_=false,bDefendingBarrier_=false;
 void TickCombatFeedback(float Dt);
 TArray<FCultImpactText> ImpactTexts_;
 TWeakObjectPtr<AActor> CombatFocus_;
 FVector IncomingOrigin_=FVector::ZeroVector;
 bool bIncomingDirection_=false;
 float MeleeBuffer_=0,KillConfirmTime_=0,HurtFeedbackTime_=0,EvadeConfirmTime_=0,CombatFocusTime_=0,NextImpactSound_=0,NextKillSound_=0;
 bool bNextMeleeLeft_=false;
 float DashCooldown_=0,DashTime_=0,EvadeTime_=0,SwingTime_=0,HitConfirmTime_=0;
 FVector DashDirection_=FVector::ZeroVector;
 bool PreviousShift_=false; float ShiftHeldSeconds_=0; FVector ShiftDirection_=FVector::ZeroVector;
 bool ProcessShift(bool Down,FVector Direction,float Dt,bool Allowed=true);
 bool bThirdPerson_ = true;
	float CharScale_ = 1.0f; // actor scale for the selected entity's height
	FBox TerrainBounds_ = FBox(ForceInit);
	FVector LastSafeLocation_ = FVector::ZeroVector;
	FVector HomeLocation_ = FVector::ZeroVector;
	float WalkSpeed_ = 600.f;
 float LastCombatAt_=-100.f;
 float NextTauntAt_=0;
	UPROPERTY(Replicated) float Health_ = 1000.f;
	class FCultKitRuntime* Kit_ = nullptr;
	UPROPERTY(Replicated) int32 Faction_ = 0;
 UPROPERTY(Replicated) bool bBotControlled_=false;
 UPROPERTY(ReplicatedUsing=OnRep_MatchDead) bool bMatchDead_=false;
 UFUNCTION() void OnRep_MatchDead();
	UPROPERTY(Replicated) FString CharacterId_;
 UPROPERTY(Replicated) TObjectPtr<class ACultSkillAttack> ActiveRock_;
 FVector NetworkAimOrigin_=FVector::ZeroVector,NetworkAimDirection_=FVector::ForwardVector;
 // Wire-only update, never a press or an index into InputHeld_.
 static constexpr uint8 HeldAimUpdate=0xff;
 float NetworkAimAt_=-100;
 bool NetworkSprinting_=false;
 void UpdateFlight(bool Held,bool Boost,float DeltaSeconds);
 bool FlightNeedsRelease_=false;
 UPROPERTY() TObjectPtr<class UCapsuleComponent> TorsoCollision_;
 int AuraRelation_=-2;
	TWeakObjectPtr<AActor> BotAim_;
	FString Notice_; float NoticeTime_=0;
	bool bStats_ = false;
 FCultControlProjection Control_;
 UPROPERTY(ReplicatedUsing=OnRep_OwnerControl) FCultOwnerControl OwnerControl_;
 UFUNCTION() void OnRep_OwnerControl();
	bool bRmbHeld_ = false;
	float HeavyCooldown_ = 0.f;
	float QCooldown_ = 0.f;
	float FCooldown_ = 0.f;
	float RCooldown_ = 0.f;
	float GroundCheckTime_ = 0.f;

	// Destruction pass: smash cooldown + manual camera kick.
	float SmashCooldown_ = 0.0f;
 void BeginPrimaryRecovery();
 UPROPERTY(Replicated) float PrimaryReadyAt_=0.f;
	float ShakeTime_ = 0.0f;
	const float ShakeDur_ = 0.35f;
};
