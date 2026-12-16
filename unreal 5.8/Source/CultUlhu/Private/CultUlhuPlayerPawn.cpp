#include "CultUlhuPlayerPawn.h"
#include "CultTwinAcid.h"
#include "CultReplicatedBody.h"
#include "ProfilingDebugging/CsvProfiler.h"
CSV_DECLARE_CATEGORY_EXTERN(CultRuntime);
// CULT-ULHU player pawn implementation.
#include "CultCanonicalKit.h"
#include "CultAbilityFX.h"
#include "CultMatchDirector.h"
#include "CultMatchUnit.h"
#include "Camera/PlayerCameraManager.h"
#include "CultCombatCredit.h"
#include "CultVesselSurface.h"
#include "CultCharacterModel.h"
#include "CultFirstPersonView.h"
#include "CultModelCollision.h"
#include "CultCharacterMovement.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "core/EventBus.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InputComponent.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "PhysicsEngine/BodySetup.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"

#include "CultBlastFX.h"
#include "CultSkillAttack.h"
#include "CultCorpse.h"
#include "CultDestructible.h"
#include "CultFeralBeast.h"
#include "CultUlhuGameInstance.h"
#include "CultPopulation.h"
#include "CultKitRuntime.h"
#include "GameFramework/GameStateBase.h"
#include "CultPlayHUD.h"
#include "CultLivingLandscape.h"
#include "CultMovementTuning.h"
#include "CultWorldDirector.h"
#include "CultHUDSpace.h"

namespace {
void FrameThirdPerson(USpringArmComponent& Arm,const FString& CharacterId,float Scale,float HalfHeight)
{
 const bool bWideWings=CharacterId==TEXT("mi_go");
 const bool LongBody=CharacterId==TEXT("bokrug");
 Arm.TargetArmLength=(LongBody?360.f:bWideWings?300.f:260.f)*Scale;
 Arm.SocketOffset=FVector(0,LongBody?150.f:bWideWings?122.f:90.f,LongBody?40.f:bWideWings?32.f:15.f)*Scale;
 Arm.SetRelativeLocation(FVector(0,0,HalfHeight*(LongBody?.45f:bWideWings?.90f:.75f)));
}
}

ACultUlhuPlayerPawn::ACultUlhuPlayerPawn(const FObjectInitializer& ObjectInitializer)
 : Super(ObjectInitializer.SetDefaultSubobjectClass<UCultCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
 bReplicates=true; SetReplicateMovement(true); SetNetUpdateFrequency(10.f); SetNetCullDistanceSquared(100000.f*100000.f);
 CreateDefaultSubobject<UCultReplicatedBody>(TEXT("NetworkBody"));
 CreateDefaultSubobject<UCultFirstPersonView>(TEXT("FirstPersonAnatomy"));
	PrimaryActorTick.bCanEverTick = true;
	VesselBody_ = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VesselBody"));
	VesselBody_->SetupAttachment(GetCapsuleComponent());
	VesselBody_->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 VesselBody_->ComponentTags.Add(TEXT("CultCorpseBody"));

	SpringArm_ = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm_->SetupAttachment(GetCapsuleComponent());
	SpringArm_->bUsePawnControlRotation = true;

	Camera_ = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera_->SetupAttachment(SpringArm_, USpringArmComponent::SocketName);
}

void ACultUlhuPlayerPawn::BeginPlay()
{
	Super::BeginPlay();
 // Legacy starts can carry a rolled marker transform. Grounded vessels
 // preserve that marker's heading while standing upright.
 if(HasAuthority()) SetActorRotation(FRotator(0,GetActorRotation().Yaw,0),ETeleportType::TeleportPhysics);

	// Scale to the selected entity's canonical height (baseline: 1.8 m human).
	float HeightM = 30.0f;
 if(CharacterId_.IsEmpty()) if(auto* GI=Cast<UCultUlhuGameInstance>(GetGameInstance())) CharacterId_=GI->SelectedCharacterId;
 if(!CultCanonicalKit::IsReleased(CharacterId_)) { Destroy(); return; }
 Kit_=new FCultKitRuntime(this);
 if(!Kit_->Initialize(CharacterId_)) { delete Kit_; Kit_=nullptr; }
 if(Kit_&&HasAuthority()) Health_=Kit_->Hp();
	if (UCultUlhuGameInstance* GI = Cast<UCultUlhuGameInstance>(GetGameInstance()))
	{
		for (const FCultRosterEntry& E : UCultUlhuGameInstance::Roster())
			if (E.Id == CharacterId_) { HeightM = E.HeightM; break; }
	}
	CharScale_ = HeightM / 1.8f;
	SetActorScale3D(FVector(CharScale_));
	GetCapsuleComponent()->SetCollisionProfileName(TEXT("Pawn"));
 GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
 if(CharacterId_==TEXT("yig")&&!CultModelCollision::UseFullBody(CharacterId_)) {
  GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Ignore);
  TorsoCollision_=NewObject<UCapsuleComponent>(this,TEXT("YigTorso"));
  TorsoCollision_->SetupAttachment(GetCapsuleComponent());
  TorsoCollision_->SetCapsuleSize(24.f,43.f);
  TorsoCollision_->SetRelativeLocation(FVector(0,0,37));
  TorsoCollision_->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
  TorsoCollision_->SetCollisionResponseToAllChannels(ECR_Ignore);
  TorsoCollision_->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
  TorsoCollision_->RegisterComponent();
 }
	// Resolve the final capsule, before the first movement tick (also works in PIE).
	if (HasAuthority() && !PlaceOnWalkableGround())
	{
		GetCharacterMovement()->DisableMovement();
		UE_LOG(LogTemp, Error, TEXT("[CultUlhu] No clear walkable spawn near %s. Repair terrain collision; movement disabled to prevent falling through the map."), *GetActorLocation().ToString());
		if (GEngine) GEngine->AddOnScreenDebugMessage(-1, 30.f, FColor::Red,
			TEXT("No safe ground found. Check terrain collision and PlayerStart. See log."));
	}

	// Kaiju stride: walk speed grows with the square root of scale.
	WalkSpeed_ = (Kit_ ? Kit_->Def.moveSpeed * 100.f : 600.f) * FMath::Sqrt(CharScale_) * (1.25f * CultMovement::WalkIncrease);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed_;
 GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch=true;
 GetCharacterMovement()->SetCrouchedHalfHeight(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()*.58f);
 GetCharacterMovement()->MaxWalkSpeedCrouched=WalkSpeed_*.56f;
	GetCharacterMovement()->MaxAcceleration = WalkSpeed_ * 3.f;
	GetCharacterMovement()->BrakingDecelerationWalking = WalkSpeed_ * 4.f;
	GetCharacterMovement()->MaxStepHeight = 45.f * CharScale_;
	GetCharacterMovement()->GravityScale = 5.3f * FMath::Sqrt(CharScale_);
 GetCharacterMovement()->AirControl=.82f;
	const float JumpHeight=HeightM*100.f*.62f;
	GetCharacterMovement()->JumpZVelocity = FMath::Sqrt(2.f*FMath::Abs(GetCharacterMovement()->GetGravityZ())*JumpHeight);
	HomeLocation_ = LastSafeLocation_ = GetActorLocation();
	bUseControllerRotationYaw = false;
	bUseControllerRotationYaw = !IsBot();
 GetCharacterMovement()->bOrientRotationToMovement = IsBot();

	// Camera rig for the scaled body.
	const float HalfH = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
 FrameThirdPerson(*SpringArm_,CharacterId_,CharScale_,HalfH);
	bThirdPerson_ = true;

	// Vessel treatment: the roster FBX models haven't landed yet, so wear
	// a shadowy vessel â€” dark unlit capsule + glowing eyes â€” instead of a
	// flat gray capsule. Positions use the UNSCALED half-height: the actor
	// scale applies once on top.
	if (UMaterialInterface* Vessel = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/CultUlhu/Materials/M_PawnVessel")))
		GetCapsuleComponent()->SetMaterial(0, Vessel);
	VesselBody_->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere")));
	VesselBody_->SetRelativeScale3D(FVector(.84f, .84f, 1.76f));

 // A readable original surface for the placeholder until authored rigs arrive.
 CultVesselSurface::Apply(this,VesselBody_);

	if (UStaticMesh* Sphere = LoadObject<UStaticMesh>(
			nullptr, TEXT("/Engine/BasicShapes/Sphere")))
	{
		UMaterialInterface* EyeGlow = LoadObject<UMaterialInterface>(
			nullptr, TEXT("/Game/CultUlhu/Materials/M_Glow_Eye"));
		const float UH = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		const float S = FMath::Clamp(UH * 0.09f, 8.0f, 60.0f) / 100.0f;
		for (int32 i = 0; i < 2; ++i)
		{
			UStaticMeshComponent* E = NewObject<UStaticMeshComponent>(this);
			E->SetStaticMesh(Sphere);
			if (EyeGlow)
				E->SetMaterial(0, EyeGlow);
			E->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			E->SetCastShadow(false);
			E->ComponentTags.Add(TEXT("VesselEye"));
			E->RegisterComponent();
			E->AttachToComponent(GetCapsuleComponent(),
				FAttachmentTransformRules::KeepRelativeTransform);
			E->SetRelativeLocation(FVector(UH * 0.30f,
				(i == 0 ? UH * 0.14f : -UH * 0.14f), UH * 0.72f));
			E->SetRelativeScale3D(FVector(S));
		}
	}
 if(!ACultCharacterModel::AttachToPawn(this,CharacterId_)&&!CultPrimary::Find(CharacterId_).Ranged()) CreateVesselArms();
}

void ACultUlhuPlayerPawn::CalcCamera(float DeltaTime,FMinimalViewInfo& OutResult) {
 Super::CalcCamera(DeltaTime,OutResult);
 if(IsLocallyControlled()&&!IsThirdPerson()) OutResult.PerspectiveNearClipPlane=1.f;
}

bool ACultUlhuPlayerPawn::PlaceOnWalkableGround()
{
	// Existing maps may predate the builder's collision settings. Repair only
	// the known static terrain, never water, props, or arbitrary meshes.
	FBox GroundBounds(ForceInit);
 if(auto* Land=ACultLivingLandscape::Find(GetWorld())) GroundBounds=Land->GroundBounds();
 for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It) if(It->ActorHasTag(TEXT("CultMatchFloor"))) GroundBounds+=It->GetStaticMeshComponent()->Bounds.GetBox();
	for (TActorIterator<AStaticMeshActor> It(GetWorld()); It; ++It)
	{
		UStaticMeshComponent* Comp = It->GetStaticMeshComponent();
		UStaticMesh* TerrainMesh = Comp ? Comp->GetStaticMesh() : nullptr;
		if (!TerrainMesh || TerrainMesh->GetName() != TEXT("dark_wilds_ground") || ACultLivingLandscape::Find(GetWorld())) continue;
		if (UBodySetup* Body = TerrainMesh->GetBodySetup())
		{
			const bool NeedsRepair=Body->CollisionTraceFlag!=CTF_UseComplexAsSimple ||
				Comp->GetCollisionProfileName()!=FName(TEXT("BlockAll")) ||
				Comp->GetCollisionEnabled()!=ECollisionEnabled::QueryAndPhysics ||
				Comp->GetCollisionResponseToChannel(ECC_Pawn)!=ECR_Block;
			if(NeedsRepair) {
				Body->CollisionTraceFlag = CTF_UseComplexAsSimple;
				Comp->SetCollisionProfileName(TEXT("BlockAll"));
				Comp->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
				Comp->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
				Comp->RecreatePhysicsState();
			}
			GroundBounds += Comp->Bounds.GetBox();
		}
	}

	const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	TerrainBounds_ = GroundBounds;
	const float Radius = GetCapsuleComponent()->GetScaledCapsuleRadius();
	const FVector Origin = GetActorLocation();
	const float Top = GroundBounds.IsValid ? GroundBounds.Max.Z + 2.f * HalfHeight + 100.f : Origin.Z + 100000.f;
	const float Bottom = GroundBounds.IsValid ? GroundBounds.Min.Z - 2.f * HalfHeight - 100.f : Origin.Z - 100000.f;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CultGroundSpawn), false, this);
	// A full capsule sweep handles slopes and the whole creature footprint.
	// Bounded nearby candidates allow a start under a prop to recover safely.
	for (int32 Candidate = 0; Candidate < 33; ++Candidate)
	{
		FVector Offset = FVector::ZeroVector;
		if (Candidate > 0)
		{
			const float Angle = (Candidate - 1) % 8 * PI / 4.f;
			const float Distance = (1 + (Candidate - 1) / 8) * Radius * 2.5f;
			Offset = FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Distance;
		}
		FVector Start = Origin + Offset;
		Start.Z = Top;
		FVector End = Start;
		End.Z = Bottom;
		FHitResult Hit;
		const bool FoundGround=GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity,ECC_Pawn, Shape, Params);
  if(Candidate==0) UE_LOG(LogTemp,Log,TEXT("[CultUlhu] Spawn sweep found=%d actor=%s component=%s normal=%s penetrating=%d walkable=%d"),FoundGround,*GetNameSafe(Hit.GetActor()),*GetNameSafe(Hit.GetComponent()),*Hit.ImpactNormal.ToString(),Hit.bStartPenetrating,GetCharacterMovement()->IsWalkable(Hit));
		if (!FoundGround || Hit.bStartPenetrating ||
			!GetCharacterMovement()->IsWalkable(Hit)) continue;
		// Avoid starting atop buildings, beasts, or water in the generated world.
		const UStaticMeshComponent* Surface = Cast<UStaticMeshComponent>(Hit.GetComponent());
		if (GroundBounds.IsValid && !Hit.GetActor()->ActorHasTag(TEXT("CultMatchFloor")) && !Cast<ACultLivingLandscape>(Hit.GetActor()) && (!Surface || !Surface->GetStaticMesh() ||
			Surface->GetStaticMesh()->GetName() != TEXT("dark_wilds_ground"))) continue;
		const FVector Location = Hit.Location + FVector(0.f, 0.f, 2.4f);
		if (GetWorld()->OverlapBlockingTestByChannel(Location, FQuat::Identity,
			ECC_Pawn, Shape, Params)) continue;
		SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		UE_LOG(LogTemp, Log, TEXT("[CultUlhu] Grounded spawn: scale=%.3f capsuleHalfHeight=%.1f start=%s placed=%s surface=%s"),
			CharScale_, HalfHeight, *Origin.ToString(), *Location.ToString(), *GetNameSafe(Hit.GetActor()));
		return true;
	}
	return false;
}

void ACultUlhuPlayerPawn::SetupPlayerInputComponent(UInputComponent* IC)
{
	Super::SetupPlayerInputComponent(IC);
	// Zero-asset bindings: no Input Action assets required.
	IC->BindKey(EKeys::G, IE_Pressed, this, &ACultUlhuPlayerPawn::RecallMatch);
 IC->BindKey(EKeys::Enter, IE_Pressed, this, &ACultUlhuPlayerPawn::RematchConfirm).bExecuteWhenPaused=true;
 IC->BindKey(EKeys::V, IE_Pressed, this, &ACultUlhuPlayerPawn::ToggleCamera);
 for(bool Down:{true,false}) {
  FInputKeyBinding Binding(FInputChord(EKeys::LeftControl),Down?IE_Pressed:IE_Released);
  Binding.bExecuteWhenPaused=!Down;
  Binding.KeyDelegate.GetDelegateForManualSet().BindLambda([this,Down]() {if(Down) {if(!IsIncapacitated()) Crouch();} else UnCrouch();});
  IC->KeyBindings.Add(MoveTemp(Binding));
 }
	IC->BindKey(EKeys::Escape, IE_Pressed, this, &ACultUlhuPlayerPawn::ReturnToMenu).bExecuteWhenPaused=true;
 IC->BindKey(EKeys::B, IE_Pressed, this, &ACultUlhuPlayerPawn::ToggleFaith);
 IC->BindKey(EKeys::M, IE_Pressed, this, &ACultUlhuPlayerPawn::ToggleRegionMap);
 IC->BindKey(EKeys::MouseScrollUp, IE_Pressed, this, &ACultUlhuPlayerPawn::FaithScrollUp);
 IC->BindKey(EKeys::MouseScrollDown, IE_Pressed, this, &ACultUlhuPlayerPawn::FaithScrollDown);
 const TPair<FKey,ECultPlayerInput> Actions[]={
  {EKeys::SpaceBar,ECultPlayerInput::Jump},{EKeys::LeftMouseButton,ECultPlayerInput::Primary},
  {EKeys::RightMouseButton,ECultPlayerInput::Heavy},{EKeys::LeftAlt,ECultPlayerInput::Command},
  {EKeys::Q,ECultPlayerInput::Q},{EKeys::F,ECultPlayerInput::F},{EKeys::R,ECultPlayerInput::R},
  {EKeys::E,ECultPlayerInput::Interact},{EKeys::Tab,ECultPlayerInput::Stats},{EKeys::T,ECultPlayerInput::Taunt}};
 for(const auto& Entry:Actions) for(bool Down:{true,false}) {
  FInputKeyBinding Binding(FInputChord(Entry.Key),Down?IE_Pressed:IE_Released);
  Binding.bExecuteWhenPaused=!Down||Entry.Value==ECultPlayerInput::Primary;
  Binding.KeyDelegate.GetDelegateForManualSet().BindLambda([this,Action=Entry.Value,Down]() { RoutePlayerInput(Action,Down); });
  IC->KeyBindings.Add(MoveTemp(Binding));
 }
	IC->BindAxisKey(EKeys::MouseX, this, &ACultUlhuPlayerPawn::LookYaw);
	IC->BindAxisKey(EKeys::MouseY, this, &ACultUlhuPlayerPawn::LookPitch);
}
void ACultUlhuPlayerPawn::RoutePlayerInput(ECultPlayerInput Action,bool Down,bool Canceled) {
 // Cancellation ends only the matching preview. Normal release cleanup still runs.
 if(Canceled&&!Down) {
  if(Action>=ECultPlayerInput::Q&&Action<=ECultPlayerInput::R) {
   if(CastPreviewSlot_==int32(Action)-int32(ECultPlayerInput::Q)) CastPreviewSlot_=INDEX_NONE;
  } else if(Action==ECultPlayerInput::Heavy&&CastPreviewSlot_==3) CastPreviewSlot_=INDEX_NONE;
 }
 if(auto* G=Cast<UCultUlhuGameInstance>(GetGameInstance())) if(G->FreeRoamMenuOpen&&IsLocallyControlled()) return;
 const int32 Index=static_cast<int32>(Action);
 if(Index<0||Index>=static_cast<int32>(ECultPlayerInput::Count)||InputHeld_[Index]==Down) return;
 if(Action==ECultPlayerInput::Primary&&IsLocallyControlled()) if(auto* M=ACultMatchDirector::Find(GetWorld())) if(M->IsOver()||M->IsPaused()) { InputHeld_[Index]=Down; if(Down) M->ClickResult(); return; }
 if(Down&&Action!=ECultPlayerInput::Primary&&IsLocallyControlled()) if(auto* M=ACultMatchDirector::Find(GetWorld())) if(M->IsPaused()) return;
 // Cursor interaction belongs to the local HUD, including a co-op guest.
 if(Action==ECultPlayerInput::Primary) if(auto* PC=Cast<APlayerController>(GetController())) if(PC->IsLocalController()) if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) if(HUD->FaithVisible()||HUD->RegionMapVisible()||PC->IsInputKeyDown(EKeys::LeftAlt)) {
  InputHeld_[Index]=Down; if(Down) HUD->CommandClick(); else HUD->CommandRelease(); return;
 }
 // Keep result and cursor clicks above available while the vessel is dead.
 if(bMatchDead_&&(Action<=ECultPlayerInput::Interact||Action==ECultPlayerInput::Taunt)) return;
 if(Down&&IsIncapacitated()&&(Action<=ECultPlayerInput::R||Action==ECultPlayerInput::Taunt)) return;
 if(Action>=ECultPlayerInput::Q&&Action<=ECultPlayerInput::R) {
  InputHeld_[Index]=Down;
  UseAbility(Index-static_cast<int32>(ECultPlayerInput::Q),Down);
  return;
 }
 const bool WhipHeldRelease=Action==ECultPlayerInput::Heavy&&!Down&&CharacterId_==TEXT("dagon")&&bRmbHeld_;
 if(Action==ECultPlayerInput::Heavy&&CharacterId_==TEXT("dagon")&&Kit_) {
  if(Down&&!Kit_->HasAimedSecondary()) bRmbHeld_=true;
  if(!Down) bRmbHeld_=false;
 }
 if(Action==ECultPlayerInput::Heavy&&Kit_&&Kit_->HasAimedSecondary()) {
  InputHeld_[Index]=Down;
  if(auto* PC=Cast<APlayerController>(GetController()); PC&&PC->bShowMouseCursor) {
   if(CastPreviewSlot_==3) CastPreviewSlot_=INDEX_NONE;
   return;
  }
  if(Down) {
   if(!IsIncapacitated()&&Kit_->SecondaryReady()) CastPreviewSlot_=3;
   return;
  }
  if(CastPreviewSlot_!=3) {
   // Release the temporary weapon's held input even if it expired mid-hold.
   // This consumes no normal fan cast and cannot swallow the next aimed RMB.
   if(WhipHeldRelease) {
    if(!HasAuthority()) {const auto Aim=CameraAim();ServerCombatInput(uint8(Action),false,Aim.TraceStart,(Aim.ImpactPoint-Aim.TraceStart).GetSafeNormal());}
    else ReleaseHeavy();
   }
   return;
  }
  CastPreviewSlot_=INDEX_NONE;
  if(!HasAuthority()) {
   const auto Aim=CameraAim();
   ServerCombatInput(uint8(Action),false,Aim.TraceStart,(Aim.ImpactPoint-Aim.TraceStart).GetSafeNormal());
  } else ReleaseHeavy();
  return;
 }
 if(Down&&(Action==ECultPlayerInput::Primary||Action==ECultPlayerInput::Heavy||Action==ECultPlayerInput::Command)) CastPreviewSlot_=INDEX_NONE;
 if(!HasAuthority()&&(Action==ECultPlayerInput::Taunt||Action==ECultPlayerInput::Jump||(Action>=ECultPlayerInput::Primary&&Action<=ECultPlayerInput::Interact))) {
  const auto Aim=CameraAim(); FVector O=Camera_->GetComponentLocation(),D=(Aim.ImpactPoint-O).GetSafeNormal();
  InputHeld_[Index]=Down; if(Action==ECultPlayerInput::Jump) { if(Down) TryJump(); else StopJumping(); } ServerCombatInput(uint8(Action),Down,O,D); return;
 }
 InputHeld_[Index]=Down;
 if(Action==ECultPlayerInput::Taunt) {
  if(Down&&!IsSwinging()&&!IsDashing()&&!Control_.Stop&&!Control_.Fear&&!Control_.Stun&&GetVelocity().Size2D()<10&&!GetCharacterMovement()->IsFalling()&&GetWorld()->GetTimeSeconds()>=NextTauntAt_) {
   if(auto* M=ACultMatchDirector::Find(GetWorld())) if(!M->CanAct(this)) return;
   NextTauntAt_=GetWorld()->GetTimeSeconds()+3; MulticastMotionCue(2,2.6f);
  }
  return;
 }
 if(!Down) {
  if(Action==ECultPlayerInput::Jump) StopJumping();
  else if(Action==ECultPlayerInput::Primary) CommandReleased();
  else if(Action==ECultPlayerInput::Heavy) ReleaseHeavy();
  else if(Action==ECultPlayerInput::Interact) { if(auto* Match=ACultMatchDirector::Find(GetWorld())) Match->InterruptRelicClaim(this,false); }
  else if(Action==ECultPlayerInput::Command) AltReleased();
  return;
 }
 switch(Action) {
  case ECultPlayerInput::Jump:TryJump();break;
  case ECultPlayerInput::Primary:Smash();break;
  case ECultPlayerInput::Heavy:HeavyAttack();break;
  case ECultPlayerInput::Interact:Interact();break;
  case ECultPlayerInput::Stats:ToggleStats();break;
  case ECultPlayerInput::Command:AltPressed();break;
  default:break;
 }
}

void ACultUlhuPlayerPawn::ToggleCamera()
{	bThirdPerson_ = !bThirdPerson_;
	VesselBody_->SetVisibility(!VesselBody_->ComponentHasTag(TEXT("CultReplacedVessel")));
	TArray<UStaticMeshComponent*> Visuals;
	GetComponents(Visuals);
	for (UStaticMeshComponent* Visual : Visuals)
		if (Visual->ComponentHasTag(TEXT("VesselEye"))) Visual->SetVisibility(bThirdPerson_&&!Visual->ComponentHasTag(TEXT("CultReplacedVessel")));
	const float HalfH = GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	if (bThirdPerson_)
	{
  FrameThirdPerson(*SpringArm_,CharacterId_,CharScale_,HalfH);
	}
	else
	{
		// First person: collapse the boom, park the pivot at head height.
  SpringArm_->SocketOffset=FVector::ZeroVector;
		SpringArm_->TargetArmLength = 0.0f;
		SpringArm_->SetRelativeLocation(FVector(51.f, 0.f, HalfH * .90f));
  if(CharacterId_==TEXT("bokrug")) {
   TArray<AActor*> Attached; GetAttachedActors(Attached);
   for(auto* Actor:Attached) if(auto* Model=Cast<ACultCharacterModel>(Actor)) {
    FVector Eye; if(Model->FirstPersonEye(Eye)) { SpringArm_->SetWorldLocation(Eye); break; }
   }
  }
	}
}

void ACultUlhuPlayerPawn::ReturnToMenu()
{
 if(CastPreviewSlot_!=INDEX_NONE) { CastPreviewSlot_=INDEX_NONE; return; }
 if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) if(HUD->RegionMapVisible()) { HUD->ToggleRegionMap(); return; }
 if(auto* M=ACultMatchDirector::Find(GetWorld())) { if(!M->IsOver()) M->TogglePause(); else if(auto* G=Cast<UCultUlhuGameInstance>(GetGameInstance())) G->LeaveCompetitiveMatch(); return; }
	if (UCultUlhuGameInstance* GI = Cast<UCultUlhuGameInstance>(GetGameInstance()))
		{ if(GI->SelectedMode==ECultPlayMode::FreeRoam) GI->ToggleFreeRoamMenu(); else GI->ReturnToMenu(); }
}

bool ACultUlhuPlayerPawn::MeleePrimary() const
{
 return !Kit_||!Kit_->Primary.Ranged();
}

float ACultUlhuPlayerPawn::PrimaryRecoveryDuration() const
{
 const auto& Primary=Kit_?Kit_->Primary:CultPrimary::FProfile{};
 const float Swing=CultAttackMotion::MeleeWindup+CultAttackMotion::MeleeActive+CultAttackMotion::MeleeFollowThrough;
 return Primary.Ranged()?Primary.Recovery:FMath::Max(Primary.Recovery,Swing);
}

void ACultUlhuPlayerPawn::BeginPrimaryRecovery()
{
 // Buffered input commits here only when the attack actually starts.
 if(auto* Match=ACultMatchDirector::Find(GetWorld())) Match->OnAction(this);
 SmashCooldown_=PrimaryRecoveryDuration();
 if(!IsLocallyControlled()&&!IsBot()&&GetNetMode()!=NM_Standalone) {
  PrimaryReadyAt_=GetWorld()->GetTimeSeconds()+SmashCooldown_;
  ForceNetUpdate();
 }
}

float ACultUlhuPlayerPawn::MeleeRecovery() const
{
 if(HasAuthority()) return SmashCooldown_;
 // Cosmetic only. A late update shows the remaining interval, never a replay.
 const auto* State=GetWorld()->GetGameState();
 return State&&!bMatchDead_?FMath::Clamp(PrimaryReadyAt_-float(State->GetServerWorldTimeSeconds()),0.f,PrimaryRecoveryDuration()):0.f;
}

void ACultUlhuPlayerPawn::Smash()
{
 if(!HasAuthority()) return;
 if(auto* M=ACultMatchDirector::Find(GetWorld())) {
  if(M->IsOver()||(M->IsPaused()&&IsLocallyControlled())) { M->ClickResult(); return; }
  if(!M->CanAct(this)) return;
  if(auto* PC=Cast<APlayerController>(GetController())) if(PC->IsInputKeyDown(EKeys::LeftAlt)) { if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) { if(HUD->FaithVisible()) HUD->CommandClick(); else M->Ping(this); } return; }
 }
 if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) if(HUD->FaithVisible()||HUD->RegionMapVisible()||PC->IsInputKeyDown(EKeys::LeftAlt)) { HUD->CommandClick(); return; }
 if(Control_.Stun||Control_.Fear) return;
 if(Kit_&&Kit_->LeftClick()) {
  if(auto* Match=ACultMatchDirector::Find(GetWorld())) Match->OnAction(this);
  return;
 }
 if(Control_.Stop) return;
 const auto Primary=Kit_?Kit_->Primary:CultPrimary::FProfile{};
 if(Primary.Ranged()) {
  if(IsDashing()) return;
  if(SmashCooldown_<=0&&Kit_->LaunchPrimary()) BeginPrimaryRecovery();
  return;
 }
 if(SmashCooldown_>0||IsSwinging()) {
  if(!IsBot()&&SmashCooldown_<=MeleeBufferWindow) MeleeBuffer_=MeleeBufferWindow;
  return;
 }
 MeleeBuffer_=0;
 BeginPrimaryRecovery();
 const float ComboMult=Kit_?Kit_->BeginMelee():1.f;

 StartMelee(Primary.Damage*9.f*ComboMult);

}

void ACultUlhuPlayerPawn::AddCameraKick(float Strength)
{
	ShakeTime_ = FMath::Max(ShakeTime_,
		ShakeDur_ * FMath::Clamp(Strength, 0.0f, 1.0f));
}

float ACultUlhuPlayerPawn::GetHealth() const { return Kit_&&HasAuthority()?Kit_->Hp():Health_; }

void ACultUlhuPlayerPawn::SetSprinting(bool bSprint)
{
	const float Speed=DashTime_>0?DashSpeed_:WalkSpeed_*(bSprint?CultMovement::SprintRatio:1.f);
	const float Factor=Control_.Stop?0.f:Control_.Speed;
 GetCharacterMovement()->MaxWalkSpeed=Speed*Factor;
 GetCharacterMovement()->MaxWalkSpeedCrouched=WalkSpeed_*.56f*Factor;
}

UCapsuleComponent* ACultUlhuPlayerPawn::CombatCapsule() const
{
 return TorsoCollision_?TorsoCollision_.Get():GetCapsuleComponent();
}

bool ACultUlhuPlayerPawn::CanFly() const
{
 return CharacterId_==TEXT("cthulhu_avatar")||CharacterId_==TEXT("mi_go")||
  CharacterId_==TEXT("yog_sothoth")||CharacterId_==TEXT("sghllor");
}

void ACultUlhuPlayerPawn::UpdateFlight(bool Held,bool Boost,float DeltaSeconds)
{
 auto* Movement=GetCharacterMovement();
 if(!Held) FlightNeedsRelease_=false;
 if(!CanFly()||!Kit_) return;
 const bool Allowed=Held&&!FlightNeedsRelease_&&!Control_.Stop&&!IsIncapacitated()&&!IsDashing();
 if(Allowed&&GetWorld()->GetTimeSeconds()<FlightReadyAt_) return;
 if(Allowed&&Kit_->SpendFlight(Boost?38.f:24.f,DeltaSeconds)) {
  if(!Movement->IsFlying()) Movement->SetMovementMode(MOVE_Flying);
  Movement->MaxFlySpeed=WalkSpeed_*(Boost?1.7f:1.04f)*Control_.Speed;
  const float ClimbSpeed=Movement->MaxFlySpeed*(Boost?.59f:.40f);
  Movement->Velocity.Z=FMath::FInterpTo(Movement->Velocity.Z,ClimbSpeed,DeltaSeconds,9.f);
  return;
 }
 if(Allowed) FlightNeedsRelease_=true;
 if(Movement->IsFlying()) Movement->SetMovementMode(MOVE_Falling);
}

void ACultUlhuPlayerPawn::LookYaw(float Value) { if(auto* PC=Cast<APlayerController>(GetController())) if(PC->bShowMouseCursor) return; AddControllerYawInput(Value); if(Kit_) Kit_->Mouse(Value,0); }
void ACultUlhuPlayerPawn::LookPitch(float Value) { if(auto* PC=Cast<APlayerController>(GetController())) if(PC->bShowMouseCursor) return; AddControllerPitchInput(-Value); if(Kit_) Kit_->Mouse(0,Value); }

void ACultUlhuPlayerPawn::GuardTerrainBoundary()
{
	if (!TerrainBounds_.IsValid) return;
	const FVector Position = GetActorLocation();
	const float Margin = GetCapsuleComponent()->GetScaledCapsuleRadius() + 150.f;
	const bool Outside = Position.X < TerrainBounds_.Min.X + Margin || Position.X > TerrainBounds_.Max.X - Margin ||
		Position.Y < TerrainBounds_.Min.Y + Margin || Position.Y > TerrainBounds_.Max.Y - Margin;
	FHitResult Ground;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CultBoundary), false, this);
	const bool Supported = GetWorld()->LineTraceSingleByChannel(Ground,
		FVector(Position.X, Position.Y, TerrainBounds_.Max.Z + 100.f),
		FVector(Position.X, Position.Y, TerrainBounds_.Min.Z - 100.f), ECC_WorldStatic, Params);
	if (Outside || !Supported || Position.Z < TerrainBounds_.Min.Z - 200.f)
	{
		SetActorLocation(LastSafeLocation_, false, nullptr, ETeleportType::TeleportPhysics);
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
		return;
	}
	if (GetCharacterMovement()->IsMovingOnGround() && !GetCharacterMovement()->CurrentFloor.HitResult.bStartPenetrating)
		LastSafeLocation_ = Position;
}

void ACultUlhuPlayerPawn::AreaAttack(FVector Center, float Radius, float Damage)
{
	for (TActorIterator<ACultDestructible> It(GetWorld()); It; ++It)
		if (FVector::Dist(It->GetActorLocation(), Center) < Radius) It->ApplyDamage(Damage, Center);
	for (TActorIterator<ACultFeralBeast> It(GetWorld()); It; ++It)
		if (FVector::Dist(It->GetActorLocation(), Center) < Radius) It->ApplyDamage(Damage);
	for (TActorIterator<ACultPopulation> It(GetWorld()); It; ++It)
		if (It->GetFaction()!=Faction_ && FVector::Dist(It->GetActorLocation(), Center) < Radius) It->ReceiveAttack(Damage);
	ACultBlastFX::SpawnBlast(GetWorld(), ECultBlastKind::ShockRing, Center, Radius / 100.f);
	AddCameraKick(0.7f);
}

void ACultUlhuPlayerPawn::HeavyAttack() { if(auto* M=ACultMatchDirector::Find(GetWorld())) { if(!M->CanAct(this)) return; M->OnAction(this); } if(Control_.Stun || Control_.Fear) return; if(auto* PC=Cast<APlayerController>(GetController())) if(PC->bShowMouseCursor) { if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) HUD->CloseCommands(); return; } bRmbHeld_=true; if(Kit_) Kit_->Heavy(true); }
void ACultUlhuPlayerPawn::ReleaseHeavy() { bRmbHeld_=false; if(Kit_) Kit_->Heavy(false); }
void ACultUlhuPlayerPawn::AbilityQ() { CommitAbility(0); }
void ACultUlhuPlayerPawn::AbilityF() { CommitAbility(1); }
void ACultUlhuPlayerPawn::AbilityR() { CommitAbility(2); }

FCultCastArea ACultUlhuPlayerPawn::CastAreaPreview() const
{
 if(!Kit_||IsIncapacitated()||CastPreviewSlot_==INDEX_NONE) return {};
 auto Area=Kit_->CastArea(CastPreviewSlot_);
 // Projectiles and targeted healing use the crosshair without a radius ring.
 if(Area.Slot==INDEX_NONE) { Area.Slot=CastPreviewSlot_; Area.Valid=true; }
 return Area;
}

void ACultUlhuPlayerPawn::UseAbility(int Slot,bool Held)
{
 if(!Held&&CastPreviewSlot_!=Slot) return;
 if(!Held) CastPreviewSlot_=INDEX_NONE;
 if(!Kit_||IsIncapacitated()) return;
 if(auto* PC=Cast<APlayerController>(GetController())) if(PC->bShowMouseCursor) return;
 if(!IsBot()&&IsLocallyControlled()) {
  if(auto* M=ACultMatchDirector::Find(GetWorld())) {
   if(!M->CanAct(this)||M->IsPaused()) return;
   const auto* F=M->Fighter(this);
   if(M->Mode()==ECultPlayMode::Dotgoo&&F&&
      ((Slot==2&&F->Level<6)||(Slot<2&&F->Level<3&&F->FirstPick>=0&&F->FirstPick!=Slot))) {
    Notify(Slot==2?TEXT("R unlocks at level 6."):TEXT("Your second ability unlocks at level 3."));
    return;
   }
  }
  if(Kit_->Cooldown(Slot)>0) return;
  if(Held) { CastPreviewSlot_=Slot; return; }
  const auto Area=Kit_->CastArea(Slot);
  // A moving pawn can clear the preview before the server processes release.
  if(Area.Slot!=INDEX_NONE&&!Area.Valid&&(!Area.ShellBlocked||HasAuthority())) {
   Notify(Area.ShellBlocked?TEXT("Shell needs clear ground ahead."):Area.OutOfRange?TEXT("Target out of range"):TEXT("Aim at a surface"));
   return;
  }
  if(!HasAuthority()) {
   const auto Aim=CameraAim();
   ServerCombatInput(uint8(ECultPlayerInput::Q)+Slot,false,Aim.TraceStart,(Aim.ImpactPoint-Aim.TraceStart).GetSafeNormal());
   return;
  }
 }
 CommitAbility(Slot);
}

void ACultUlhuPlayerPawn::CommitAbility(int Slot)
{
 if(!HasAuthority()||!Kit_||IsIncapacitated()||IsSwinging()) return;
 if(auto* M=ACultMatchDirector::Find(GetWorld())) if(!M->AbilityAvailable(this,Slot,true)) return;
 if(Kit_->Cast(Slot)&&!IsBot()&&!IsLocallyControlled()) ClientAbilityCommitted(Slot,Kit_->Cooldown(Slot));
}

void ACultUlhuPlayerPawn::ClientAbilityCommitted_Implementation(uint8 Slot,float Cooldown)
{
 if(Slot==3) { if(Kit_) Kit_->SetHeavyCooldown(Cooldown); return; }
 if(Kit_) Kit_->SetCooldown(Slot,Cooldown);
 if(CastPreviewSlot_==Slot) CastPreviewSlot_=INDEX_NONE;
}
void ACultUlhuPlayerPawn::ReceiveDamage(float Amount,AActor* Source)
{
 if(!HasAuthority()) return;
 if(Amount<=0) return;
 if(auto* M=ACultMatchDirector::Find(GetWorld())) if(!M->DamageAllowed(this,Source)) return;
 const auto* Ward=Cast<ACultMatchUnit>(Source);
 if(Ward&&Ward->IsStructure()?IsDashing():IsEvading()) { ConfirmEvade(); return; }
 if(auto* Match=ACultMatchDirector::Find(GetWorld())) Match->InterruptRelicClaim(this);
 MarkCombat();
 const float Before=GetHealth();
 const float WardBefore=Kit_?Kit_->Ward():0.f;
 Health_=Kit_?Kit_->Damage(Amount):Health_-Amount;
 if(Kit_&&Kit_->Ward()<WardBefore) {
  const FVector Facing=Source?(Source->GetActorLocation()-GetActorLocation()).GetSafeNormal2D():GetActorForwardVector();
  EmitAbilityBurst(uint8(CultAbilityFX::ELook::Chitin),uint8(CultAbilityFX::EEvent::Contact),GetActorLocation(),Facing,GetSimpleCollisionRadius());
 }
 const float Actual=FMath::Clamp(Before-Health_,0.f,Before);
 if(auto* M=ACultMatchDirector::Find(GetWorld())) M->NoteDamage(this,Source,Actual);
 if(Actual>0) {
  if(auto* Attacker=CultCombatCredit::Hero(Source)) Attacker->MarkCombat();
  const bool PlayHurtCue=HurtFeedbackTime_<=.23f;
  const bool Directional=IsValid(Source);
  const FVector Origin=Directional?Source->GetActorLocation():FVector::ZeroVector;
  if(!IsBot()&&(IsLocallyControlled()||GetNetMode()==NM_Standalone)) {
   ClientCombatHurt_Implementation(Origin,Directional);
  } else {
   // Keep physical source direction and Bokrug's reaction gate on authority.
   HurtFeedbackTime_=.32f;
   bIncomingDirection_=Directional;
   IncomingOrigin_=Origin;
   if(!IsBot()&&GetController()) ClientCombatHurt(Origin,Directional);
  }
  if(auto* Attacker=CultCombatCredit::Hero(Source)) Attacker->RecordCombatHit(this,GetActorLocation(),Actual,Health_<=0);
  if(PlayHurtCue&&Health_>0&&CharacterId_==TEXT("bokrug")) MulticastMotionCue(3,.27f);
 }
 if(Health_<=0) {
  CastPreviewSlot_=INDEX_NONE;
  GetCharacterMovement()->RemoveRootMotionSource(TEXT("CultDash")); GetCharacterMovement()->RemoveRootMotionSource(TEXT("CultMeleeStep")); DashTime_=0; MeleeBuffer_=0; SwingTime_=0;
  for(TActorIterator<ACultSkillAttack> It(GetWorld());It;++It) if(It->GetOwner()==this) It->Destroy();
  ACultCorpse::Leave(this);
  if(auto* M=ACultMatchDirector::Find(GetWorld())) { M->HeroDied(this,Source); return; }
  PlayAttackMotion(CultAttackMotion::EMove::None,0,.15f);
  if(auto* D=ACultWorldDirector::Find(GetWorld())) { cultulhu::GameEvent E(cultulhu::EventType::Defeated); D->Bus(Faction_).publish(E); }
  if(IsBot()) { Destroy(); return; }
  SetActorLocation(HomeLocation_,false,nullptr,ETeleportType::TeleportPhysics); PlaceOnWalkableGround(); LastSafeLocation_=GetActorLocation();
  delete Kit_; Kit_=new FCultKitRuntime(this); Kit_->Initialize(CharacterId_); Health_=Kit_->Hp(); Tags.Remove(TEXT("CorpseRecorded")); Notify(TEXT("Your vessel reforms at the sanctum"));
 }
}
void ACultUlhuPlayerPawn::Interact()
{
 if(auto* M=ACultMatchDirector::Find(GetWorld())) { M->Interact(this); return; }
 const FHitResult Hit=CameraAim();
 if(auto* P=Cast<ACultPopulation>(Hit.GetActor())) if(FVector::Dist2D(FeetLocation(),P->GetActorLocation())<=300.f && P->IsCaptive()) { P->RecruitTo(Faction_); return; }
 if(Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("CultTemple")) && FVector::Dist2D(FeetLocation(),Hit.ImpactPoint)<=300.f+GetCapsuleComponent()->GetScaledCapsuleRadius()) { Notify(TEXT("Altar: hold ALT and click to choose a ritual")); return; }
 Notify(TEXT("E interacts with an altar or captive within 3 metres"));
}
FString ACultUlhuPlayerPawn::GetStatusText() const { return Kit_?Kit_->Status():TEXT("Original character kit unavailable"); }
float ACultUlhuPlayerPawn::GetMaxHealth() const { return Kit_?Kit_->MaxHp():500.f; }
FVector ACultUlhuPlayerPawn::GetLastEffectLocation() const { return Kit_?Kit_->LastEffectLocation:FVector::ZeroVector; }
void ACultUlhuPlayerPawn::EndPlay(const EEndPlayReason::Type Reason) { delete Kit_; Kit_=nullptr; Super::EndPlay(Reason); }
FVector ACultUlhuPlayerPawn::FeetLocation() const { return GetActorLocation()-FVector(0,0,GetCapsuleComponent()->GetScaledCapsuleHalfHeight()); }
FRotator ACultUlhuPlayerPawn::AimRotation() const { if(HasAuthority()&&!IsLocallyControlled()&&!IsBot()&&GetWorld()->GetTimeSeconds()-NetworkAimAt_<1.f) return NetworkAimDirection_.Rotation(); return IsBot()&&BotAim_.IsValid()?(BotAim_->GetActorLocation()-GetActorLocation()).Rotation():Camera_->GetComponentRotation(); }
FHitResult ACultUlhuPlayerPawn::CameraAim(float RangeCm,bool Cursor) const
{
 FVector Start=Camera_->GetComponentLocation(), Direction=Camera_->GetForwardVector();
 if(IsBot()) { Start=FeetLocation()+FVector(0,0,150); Direction=BotAim_.IsValid()?(BotAim_->GetActorLocation()-Start).GetSafeNormal():GetActorForwardVector(); }
 else if(HasAuthority()&&GetNetMode()!=NM_Standalone&&!IsLocallyControlled()&&GetWorld()->GetTimeSeconds()-NetworkAimAt_<1.f) { Start=NetworkAimOrigin_; Direction=NetworkAimDirection_; }
 else if(auto* PC=Cast<APlayerController>(GetController())) {
  if(Cursor) PC->DeprojectMousePositionToWorld(Start,Direction);
  else {
   if(PC->PlayerCameraManager) PC->PlayerCameraManager->UpdateCamera(0.f);
   FIntRect View;
   if(CultHUDSpace::View(PC,View))
    PC->DeprojectScreenPositionToWorld(View.Min.X+View.Width()*.5f,View.Min.Y+View.Height()*.5f,Start,Direction);
  }
 }
 Direction=Direction.GetSafeNormal();
 if(!Cursor&&!IsBot()) {
  // Keep the centre ray; discard camera-side cover behind the launch plane.
  const auto* Body=GetCapsuleComponent();
  const FVector Plane=FeetLocation()+FVector(0,0,Body->GetScaledCapsuleHalfHeight()*1.43f)
   +Direction.GetSafeNormal2D()*Body->GetScaledCapsuleRadius()*.80f;
  const float Advance=FVector::DotProduct(Plane-Start,Direction);
  if(Advance>0) Start+=Direction*(Advance+2.f);
 }
 FCollisionQueryParams Q(SCENE_QUERY_STAT(CultCameraAim),true,this); FHitResult Hit;
 Q.AddIgnoredActor(ActiveRock_);
 const FVector Far=Start+Direction*250000.f; GetWorld()->LineTraceSingleByChannel(Hit,Start,Far,ECC_Visibility,Q);
 FVector Point=Hit.bBlockingHit?Hit.ImpactPoint:Far;
 const float Reach=RangeCm+GetCapsuleComponent()->GetScaledCapsuleRadius();
 if(RangeCm<25000.f && FVector::Dist2D(FeetLocation(),Point)>Reach) { Point=FeetLocation()+(Point-FeetLocation()).GetSafeNormal()*Reach; Hit=FHitResult(); }
 Hit.TraceStart=Start; Hit.TraceEnd=Point; if(!Hit.bBlockingHit) Hit.ImpactPoint=Point; return Hit;
}
void ACultUlhuPlayerPawn::ConfigureBot(const FString& Id,int32 Faction) { CharacterId_=Id; Faction_=Faction; bBotControlled_=true; }
bool ACultUlhuPlayerPawn::IsRmbHeld() const { return bRmbHeld_; }
void ACultUlhuPlayerPawn::Notify(const FString& Text) { Notice_=Text; NoticeTime_=Text.Len()>80?6.f:3.f; if(!IsBot()) UE_LOG(LogTemp,Log,TEXT("[CultUlhu] %s"),*Text); }
void ACultUlhuPlayerPawn::AltPressed() { MeleeBuffer_=0; if(auto* PC=Cast<APlayerController>(GetController())) { PC->bShowMouseCursor=true; FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); PC->SetInputMode(M); } }
void ACultUlhuPlayerPawn::CommandReleased() { if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) HUD->CommandRelease(); }
void ACultUlhuPlayerPawn::AltReleased() { if(auto* PC=Cast<APlayerController>(GetController())) { if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) { HUD->CloseCommands(); if(HUD->FaithVisible()||HUD->RegionMapVisible()) return; } PC->bShowMouseCursor=false; FInputModeGameOnly M; M.SetConsumeCaptureMouseDown(false); PC->SetInputMode(M); } }
void ACultUlhuPlayerPawn::TryJump() {
 FlightReadyAt_=GetWorld()->GetTimeSeconds()+.18f;
 if(Control_.Stop||IsIncapacitated()||!CanJump()) return;
 if(auto* PC=Cast<APlayerController>(GetController()); PC&&PC->bShowMouseCursor) return;
 const FVector Direction=ReadMovementIntent();
 if(!Direction.IsNearlyZero()) AddMovementInput(Direction);
 Jump();
 EvadeTime_=FMath::Max(EvadeTime_,.14f);
}
void ACultUlhuPlayerPawn::ToggleStats() { bStats_=!bStats_; }

void ACultUlhuPlayerPawn::OnRep_OwnerControl()
{
 OwnerControl_.Apply(Control_);
 if(Control_.Stop||Control_.Fear||Control_.Stun) MeleeBuffer_=0;
 if(Control_.Fear||Control_.Stun) CastPreviewSlot_=INDEX_NONE;
}

void ACultUlhuPlayerPawn::Tick(float DeltaSeconds)
{
 CSV_SCOPED_TIMING_STAT(CultRuntime, HeroTick);
	Super::Tick(DeltaSeconds);
 UpdateTeamAura();
 bool SourceHeadCamera=false;
 if(!bThirdPerson_&&CharacterId_==TEXT("bokrug")) {
  TArray<AActor*> Attached;GetAttachedActors(Attached);
  for(auto* Child:Attached) if(auto* Model=Cast<ACultCharacterModel>(Child)) {FVector Eye;SourceHeadCamera=Model->FirstPersonEye(Eye);if(SourceHeadCamera) break;}
 }
 if(!bThirdPerson_&&!SourceHeadCamera) {
  const FVector Target(51,0,GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight()*.90f);
  SpringArm_->SetRelativeLocation(FMath::VInterpTo(SpringArm_->GetRelativeLocation(),Target,DeltaSeconds,12));
 }
 if(TorsoCollision_) {
  TorsoCollision_->SetCapsuleSize(24,bIsCrouched?25.f:43.f);
  TorsoCollision_->SetRelativeLocation(FVector(0,0,bIsCrouched?21.f:37.f));
 }
 if(GetNetMode()!=NM_DedicatedServer||!VesselArms_.IsEmpty()) UpdateVesselMotion(DeltaSeconds);
 // Feedback expires even while dead or locked out. Buffered input never runs here.
 TickCombatFeedback(DeltaSeconds);
 if(bMatchDead_) { if(Kit_) Kit_->AdvanceCooldowns(DeltaSeconds); return; }
 if(HasAuthority()) {
  Control_.Tick(DeltaSeconds);
  if(!IsBot()&&!IsLocallyControlled()&&OwnerControl_.Capture(Control_)) ForceNetUpdate();
 }
 NoticeTime_=FMath::Max(0.f,NoticeTime_-DeltaSeconds);
 DashCooldown_=FMath::Max(0.f,DashCooldown_-DeltaSeconds); EvadeTime_=FMath::Max(0.f,EvadeTime_-DeltaSeconds); SwingTime_=FMath::Max(0.f,SwingTime_-DeltaSeconds);
 if(IsBot()) GetCharacterMovement()->bRunPhysicsWithNoController=true;
 if(DashTime_>0) { DashTime_=FMath::Max(0.f,DashTime_-DeltaSeconds); if(Control_.Stop) { GetCharacterMovement()->RemoveRootMotionSource(TEXT("CultDash")); DashTime_=0; } }
 if(Control_.Stop) GetCharacterMovement()->StopMovementImmediately();
 if(Control_.Stop||Control_.Stun||Control_.Fear) GetCharacterMovement()->RemoveRootMotionSource(TEXT("CultMeleeStep"));
 if(HasAuthority()&&(Control_.Stun||Control_.Fear)) for(TActorIterator<ACultSkillAttack> It(GetWorld());It;++It) if(It->GetOwner()==this&&It->Shape==ACultSkillAttack::EShape::Sweep) It->Destroy();

 if(Kit_) {
  if(HasAuthority()) { Kit_->Tick(DeltaSeconds); Health_=Kit_->Hp(); }
  else Kit_->AdvanceCooldowns(DeltaSeconds);
 }
 UpdateRecovery(DeltaSeconds);
 if(auto* M=ACultMatchDirector::Find(GetWorld());M&&!M->CanAct(this)) {
  MeleeBuffer_=0;
  ProcessShift(false,FVector::ZeroVector,0.f,false);
  if(NetworkSprinting_&&!HasAuthority()&&IsLocallyControlled()) ServerSprint(false);
  NetworkSprinting_=false;
  SetSprinting(false);
  UpdateFlight(false,false,DeltaSeconds);
  GetCharacterMovement()->StopMovementImmediately();
  return;
 }
 if(HasAuthority()&&!IsBot()&&!IsLocallyControlled()&&GetNetMode()!=NM_Standalone) {
  const bool Space=InputHeld_[static_cast<int32>(ECultPlayerInput::Jump)];
  // Control can arrive on the host before the owner's sprint release.
  const bool Boost=NetworkSprinting_&&!Control_.Stop&&!IsIncapacitated();
  UpdateFlight(Space,Boost,DeltaSeconds);
  if(!GetCharacterMovement()->IsFlying()) SetSprinting(Kit_?Kit_->Sprint(Boost&&!DashTime_,DeltaSeconds):false);
  GroundCheckTime_-=DeltaSeconds; if(GroundCheckTime_<=0) { GroundCheckTime_=.05f; GuardTerrainBoundary(); }
 }
 SmashCooldown_=FMath::Max(0.f,SmashCooldown_-DeltaSeconds);
 TickCombatFeel(DeltaSeconds);
 if(IsBot()) { if(Kit_) Kit_->Sprint(false,DeltaSeconds); SetSprinting(false); return; }
 APlayerController* PC = Cast<APlayerController>(GetController());
 if(ACultTwinAcid::Enabled(this)&&IsLocallyControlled()&&PC) {
  if(InputHeld_[static_cast<int32>(ECultPlayerInput::Heavy)]&&(!PC->IsInputKeyDown(EKeys::RightMouseButton)||!InputEnabled()||PC->bShowMouseCursor)) RoutePlayerInput(ECultPlayerInput::Heavy,false);
  if(InputHeld_[static_cast<int32>(ECultPlayerInput::Primary)]&&!PC->IsInputKeyDown(EKeys::LeftMouseButton)) RoutePlayerInput(ECultPlayerInput::Primary,false);
 }
 if(!HasAuthority()&&IsLocallyControlled()&&Kit_&&!Kit_->HasAimedSecondary()&&InputHeld_[static_cast<int32>(ECultPlayerInput::Heavy)]&&GetWorld()->GetTimeSeconds()-NetworkAimAt_>.1f) {
  NetworkAimAt_=GetWorld()->GetTimeSeconds(); const auto Aim=CameraAim(); const FVector Origin=Camera_->GetComponentLocation(); ServerCombatInput(HeldAimUpdate,true,Origin,(Aim.ImpactPoint-Origin).GetSafeNormal());
 }
	if (!PC || !PC->IsLocalController()) return;


	HeavyCooldown_ = FMath::Max(0.f, HeavyCooldown_ - DeltaSeconds);
	QCooldown_ = FMath::Max(0.f, QCooldown_ - DeltaSeconds);
	FCooldown_ = FMath::Max(0.f, FCooldown_ - DeltaSeconds);
	RCooldown_ = FMath::Max(0.f, RCooldown_ - DeltaSeconds);
	GroundCheckTime_ -= DeltaSeconds;
	if (GroundCheckTime_ <= 0.f) { GroundCheckTime_ = 0.05f; GuardTerrainBoundary(); }

	// Manual camera kick: decays over ShakeDur_. Version-proof (no
	// UCameraShakeBase subclass needed).
	if (ShakeTime_ > 0.0f)
	{
		ShakeTime_ -= DeltaSeconds;
		const float K = FMath::Clamp(ShakeTime_ / ShakeDur_, 0.0f, 1.0f);
		PC->AddPitchInput(FMath::FRandRange(-1.0f, 1.0f) * 0.012f * K);
		PC->AddYawInput(FMath::FRandRange(-1.0f, 1.0f) * 0.012f * K);
	}

	// Mouse-look via raw delta (no axis mappings needed). DX/DY are the
	// pixels moved since last frame, so a flat per-pixel factor is
	// frame-rate independent.
	PollMoveKeys(DeltaSeconds);
}

void ACultUlhuPlayerPawn::PollMoveKeys(float DeltaSeconds)
{
 if(auto* G=Cast<UCultUlhuGameInstance>(GetGameInstance());G&&G->FreeRoamMenuOpen) {
  UpdateFlight(false,false,DeltaSeconds);
  return;
 }
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController()) return;
	const bool Shift=EnhancedSprint_||PC->IsInputKeyDown(EKeys::LeftShift)||PC->IsInputKeyDown(EKeys::RightShift);

	if(Control_.Stop||IsIncapacitated()||PC->bShowMouseCursor) {
  UpdateFlight(false,false,DeltaSeconds);
  if(!HasAuthority()&&NetworkSprinting_) { NetworkSprinting_=false; ServerSprint(false); }
  ProcessShift(Shift,FVector::ZeroVector,DeltaSeconds,false);
  if(Kit_) Kit_->Sprint(false,DeltaSeconds);
  SetSprinting(false);
  if(Control_.Fear&&!Control_.Stop&&!PC->bShowMouseCursor) AddMovementInput((GetActorLocation()-Control_.Origin).GetSafeNormal2D(),1);
  return;
 }
 const FVector Move=ReadMovementIntent();
 const bool Space=InputHeld_[static_cast<int32>(ECultPlayerInput::Jump)];
 const bool FlightInput=Space&&CanFly();
 const bool Sprint=ProcessShift(Shift,Move,DeltaSeconds,!FlightInput&&!bIsCrouched)&&!Move.IsNearlyZero()&&!bIsCrouched;
 const bool SpeedInput=FlightInput?Shift:Sprint;
 if(!HasAuthority()&&NetworkSprinting_!=SpeedInput) { NetworkSprinting_=SpeedInput; ServerSprint(SpeedInput); }
 UpdateFlight(Space,Shift,DeltaSeconds);
 if(!GetCharacterMovement()->IsFlying()) SetSprinting(Kit_?Kit_->Sprint(!FlightInput&&Sprint&&DashTime_<=0,DeltaSeconds):false);
 if (Move.SizeSquared() > 0.0f)
  AddMovementInput(Move.GetSafeNormal(), 1.0f);
}

FVector ACultUlhuPlayerPawn::ReadMovementIntent() const {
 const auto* PC=Cast<APlayerController>(GetController());
 if(!PC||!PC->IsLocalController()) return FVector::ZeroVector;
 const FRotator Yaw(0,PC->GetControlRotation().Yaw,0);
 const FVector Forward=Yaw.Vector(),Right=FRotationMatrix(Yaw).GetScaledAxis(EAxis::Y);
 FVector Direction=FVector::ZeroVector;
 if(PC->IsInputKeyDown(EKeys::W)||PC->IsInputKeyDown(EKeys::Up)) Direction+=Forward;
 if(PC->IsInputKeyDown(EKeys::S)||PC->IsInputKeyDown(EKeys::Down)) Direction-=Forward;
 if(PC->IsInputKeyDown(EKeys::D)||PC->IsInputKeyDown(EKeys::Right)) Direction+=Right;
 if(PC->IsInputKeyDown(EKeys::A)||PC->IsInputKeyDown(EKeys::Left)) Direction-=Right;
 if(Direction.IsNearlyZero()) Direction=Forward*EnhancedMove_.Y+Right*EnhancedMove_.X;
 return Direction.GetSafeNormal2D();
}



void ACultUlhuPlayerPawn::ToggleFaith() { if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) HUD->ToggleFaith(); }

void ACultUlhuPlayerPawn::FaithScrollUp() { if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) HUD->ScrollFaith(-3); }
void ACultUlhuPlayerPawn::FaithScrollDown() { if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) HUD->ScrollFaith(3); }

bool ACultUlhuPlayerPawn::ProcessShift(bool Down,FVector Direction,float Dt,bool Allowed) {
 constexpr float TapLimit=.18f;
 if(!Allowed) { PreviousShift_=Down; ShiftHeldSeconds_=TapLimit; ShiftDirection_=FVector::ZeroVector; return false; }
 if(Down) {
  if(!PreviousShift_) { ShiftHeldSeconds_=0; ShiftDirection_=FVector::ZeroVector; }
  ShiftHeldSeconds_+=Dt;
  if(!Direction.IsNearlyZero()) ShiftDirection_=Direction.GetSafeNormal2D();
 } else if(PreviousShift_&&ShiftHeldSeconds_<TapLimit) {
  FVector Dash=Direction.IsNearlyZero()?ShiftDirection_:Direction.GetSafeNormal2D();
  if(Dash.IsNearlyZero()) Dash=AimRotation().Vector().GetSafeNormal2D();
  TryDash(Dash);
 }
 PreviousShift_=Down;
 return Down&&ShiftHeldSeconds_>=TapLimit;
}

void ACultUlhuPlayerPawn::ToggleRegionMap() { if(auto* PC=Cast<APlayerController>(GetController())) if(auto* HUD=Cast<ACultPlayHUD>(PC->GetHUD())) HUD->ToggleRegionMap(); }
