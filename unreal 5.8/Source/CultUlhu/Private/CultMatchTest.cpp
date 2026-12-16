#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "CultAutomationPIE.h"
#include "CultMatchState.h"
#include "CultMatchNetwork.h"
#include "Serialization/BufferArchive.h"
#include "CultMobaJungle.h"
#include "CultDominationRoute.h"
#include "CultSkillAttack.h"
#include "CultWorldDirector.h"
#include "CultLivingLandscape.h"
#include "CultFeralBeast.h"
#include "CultUlhuGameInstance.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "UnrealClient.h"
#include "Misc/Paths.h"
#include "GameFramework/PlayerController.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "beliefs/BeliefSystem.h"
#include "beliefs/Belief.h"
#include "CultKitRuntime.h"
#include "CultCthulhuSlam.h"
#include "CultChaosShield.h"
#include "CultPlayHUD.h"
#include "CultPopulation.h"
#include "CultFeralBeast.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "UI/CultBeliefSelectWidget.h"
#include "GameFramework/CharacterMovementComponent.h"

struct FCultMatchTestAccess {
 static void VerifyRallies(FAutomationTestBase* T,ACultMatchDirector* M,ACultUlhuPlayerPawn* P) {
  auto& State=*M->State_;
  auto* Opponent=State.Fighters[5].Pawn.Get();
  if(!T->TestNotNull(TEXT("Opponent available to rally"),Opponent)) return;
  FBufferArchive Before,After;
  CultMatchNetwork::Body(Before,M);
  const FVector Home=P->FeetLocation()+FVector(2000,0,0);
  const FVector Away=Opponent->FeetLocation()-FVector(2000,0,0);
  M->PingAt(P,Home);
  M->PingAt(Opponent,Away);
  T->TestTrue(TEXT("Opposing calls coexist and the owner retains the friendly order"),
   State.Rallies[0].Point.Equals(Home)&&State.Rallies[1].Point.Equals(Away)&&P->TeamRally_.Point.Equals(Home));
  T->TestTrue(TEXT("Rally expires on match time even without another snapshot"),
   P->TeamRally_.Active(State.Time+11.9f)&&!P->TeamRally_.Active(State.Time+12.f));
  CultMatchNetwork::Body(After,M);
  T->TestTrue(TEXT("Public snapshot and objective notice contain no rally changes"),
   Before.Num()>0&&Before.Num()==After.Num()&&FMemory::Memcmp(Before.GetData(),After.GetData(),Before.Num())==0);
  State.Rallies[0]={};
  State.Rallies[1]={};
  P->TeamRally_={};
 }
 static void VerifyOwnerControl(FAutomationTestBase* T,ACultUlhuPlayerPawn* P) {
  FCultControlProjection Sources;
  Sources.Set(10,true,false,0,FVector::ZeroVector,true);
  Sources.Set(20,false,true,1,FVector(1200,0,0),false);
  Sources.Tick(0);
  P->CastPreviewSlot_=1;
  P->MeleeBuffer_=.18f;
  P->OwnerControl_.Capture(Sources);
  P->OnRep_OwnerControl();
  T->TestTrue(TEXT("Stacked control suppresses action and cancels previews and buffered melee"),
   P->Control_.Stop&&P->Control_.Fear&&P->Control_.Stun&&P->CastPreviewSlot_==INDEX_NONE&&!P->HasBufferedMelee());
  P->ServerSprint_Implementation(true);
  T->TestFalse(TEXT("A late sprint packet cannot start a sprint under stun"),P->NetworkSprinting_);
  Sources.Set(10,false,false,1,FVector::ZeroVector,false);
  Sources.Tick(0);
  P->OwnerControl_.Capture(Sources);
  P->OnRep_OwnerControl();
  T->TestTrue(TEXT("Releasing stun keeps the independent fear source"),
   !P->Control_.Stop&&P->Control_.Fear&&P->Control_.Origin.Equals(FVector(1200,0,0)));
  P->ServerSprint_Implementation(true);
  T->TestTrue(TEXT("Fear cannot gain sprint speed from a late packet"),
   !P->NetworkSprinting_&&P->GetCharacterMovement()->MaxWalkSpeed==P->WalkSpeed_);
  Sources.Set(20,false,false,.5f,FVector::ZeroVector,false);
  Sources.Tick(0);
  P->OwnerControl_.Capture(Sources);
  P->OnRep_OwnerControl();
  P->SetSprinting(false);
  T->TestTrue(TEXT("Slow alone restores actions and also affects crouched speed"),
   !P->IsIncapacitated()&&FMath::IsNearlyEqual(P->GetCharacterMovement()->MaxWalkSpeedCrouched,P->WalkSpeed_*.28f,.01f));
  const float Now=P->GetWorld()->GetTimeSeconds();
  P->OwnerControl_.HardControlReadyAt=Now+.175f;
  T->TestTrue(TEXT("Half the recovery window remains after 175 ms"),FMath::IsNearlyEqual(P->ControlEscapeFraction(),.5f,.01f));
  P->OwnerControl_.HardControlReadyAt=Now-.1f;
  T->TestEqual(TEXT("A late update cannot replay the escape cue"),P->ControlEscapeFraction(),0.f);
  P->OwnerControl_={};
  P->OnRep_OwnerControl();
  P->SetSprinting(false);
 }
 static void VerifyCombatPackets(FAutomationTestBase* T,ACultUlhuPlayerPawn* P) {
  const FVector Origin=P->GetActorLocation();
  const float Stamina=P->Kit_->StaminaValue(),Cooldown=P->DashCooldown_,Evade=P->EvadeTime_;
  P->ServerDash_Implementation(FVector::UpVector);
  T->TestTrue(TEXT("Vertical dash cannot spend stamina, grant evasion or start cooldown"),
   Stamina==P->Kit_->StaminaValue()&&Cooldown==P->DashCooldown_&&Evade==P->EvadeTime_);
  const float SavedTime=P->NetworkAimAt_;
  const FVector SavedOrigin=P->NetworkAimOrigin_,SavedDirection=P->NetworkAimDirection_;
  P->NetworkAimAt_=-100.f;
  P->ServerCombatInput_Implementation(P->HeldAimUpdate,true,Origin,FVector::RightVector);
  T->TestTrue(TEXT("A late aim sample cannot start a heavy or install stale aim"),
   !P->IsRmbHeld()&&P->NetworkAimAt_==-100.f);
  P->bRmbHeld_=P->InputHeld_[int32(ECultPlayerInput::Heavy)]=true;
  P->ServerCombatInput_Implementation(P->HeldAimUpdate,true,Origin,FVector::RightVector);
  T->TestTrue(TEXT("A held aim sample updates direction without committing an attack"),
   P->IsRmbHeld()&&P->NetworkAimDirection_.Equals(FVector::RightVector)&&P->NetworkAimAt_>=0);
  P->bRmbHeld_=P->InputHeld_[int32(ECultPlayerInput::Heavy)]=false;
  P->InputHeld_[int32(ECultPlayerInput::Primary)]=true;
  P->ServerCombatInput_Implementation(uint8(ECultPlayerInput::Primary),false,Origin,FVector::ZeroVector);
  T->TestFalse(TEXT("A release with no aim still clears primary"),P->InputHeld_[int32(ECultPlayerInput::Primary)]);
  P->NetworkAimAt_=SavedTime;
  P->NetworkAimOrigin_=SavedOrigin;
  P->NetworkAimDirection_=SavedDirection;
 }
 static void HoldCombatInputs(ACultUlhuPlayerPawn* P) {
  for(int32 I=0;I<=int32(ECultPlayerInput::Interact);++I) P->InputHeld_[I]=true;
  P->CastPreviewSlot_=2;
  P->MeleeBuffer_=.18f;
  P->EnhancedSprint_=true;
  P->EnhancedMove_=FVector2D(0,1);
  P->PreviousShift_=true;
  P->ShiftHeldSeconds_=.04f;
 }
 static bool CombatInputsClear(ACultUlhuPlayerPawn* P) {
  for(int32 I=0;I<=int32(ECultPlayerInput::Interact);++I) if(P->InputHeld_[I]) return false;
  return P->CastPreviewSlot_==INDEX_NONE&&!P->HasBufferedMelee()&&!P->EnhancedSprint_&&
   P->EnhancedMove_.IsNearlyZero()&&!P->PreviousShift_;
 }
 static void FinishForMenuTest(ACultMatchDirector* M) { M->Finish(0); }
 static void VerifyBotHeavyOpportunity(FAutomationTestBase* T,ACultMatchDirector* M) {
  auto* W=M->GetWorld(); M->SetActorTickEnabled(false); M->State_->Warmup=0; M->State_->Over=false;
  auto& Fighter=M->State_->Fighters[5];
  if(Fighter.Pawn.IsValid()) Fighter.Pawn->Destroy();
  Fighter.Pawn=nullptr; Fighter.Kit=TEXT("dagon"); M->SpawnFighter(5);
  HoldBots(M,true); Park(M); Unshield(M);
  auto* Bot=Fighter.Pawn.Get();
  auto* Enemy=M->Fighters()[0].Pawn.Get();
  Bot->bBotControlled_=true;
  auto Shots=[&]() {
   TArray<ACultSkillAttack*> Out;
   for(TActorIterator<ACultSkillAttack> It(W);It;++It)
    if(It->GetOwner()==Bot&&It->Shape==ACultSkillAttack::EShape::Bolt) Out.Add(*It);
   return Out;
  };
  Bot->RelocateMatch(FVector(0,0,60000)); Enemy->RelocateMatch(FVector(10000,0,60000));
  Bot->SetBotAim(Enemy); Bot->HeavyAttack(); Bot->ReleaseHeavy();
  T->TestEqual(TEXT("An unreachable enemy does not consume the ranged secondary"),Shots().Num(),0);
  T->TestTrue(TEXT("The missed opportunity leaves right-click ready"),Bot->Kit_->SecondaryReady());
  Enemy->RelocateMatch(FVector(2000,0,60000));
  const float Before=Enemy->GetHealth();
  Bot->HeavyAttack();
  T->TestEqual(TEXT("Holding Dagon's right-click does not fire"),Shots().Num(),0);
  Bot->ReleaseHeavy();
  auto Volley=Shots();
  T->TestEqual(TEXT("Releasing right-click fires Dagon's three physical projectiles"),Volley.Num(),3);
  for(auto* Shot:Volley) { Shot->Tick(0); Shot->Tick(.65f); }
  T->TestTrue(TEXT("The released fan causes physical damage"),Enemy->GetHealth()<Before);
  for(auto* Shot:Shots()) Shot->Destroy();
  Bot->HeavyAttack(); Bot->ReleaseHeavy();
  T->TestEqual(TEXT("The new secondary enforces its cooldown"),Shots().Num(),0);
  if(!M->State_->Moba) {
   // Dagon aims the shell along +X. Obstruct one wing outside the central ground ray.
   auto Cube=[&](FVector Position,FVector Scale) {
    auto* Actor=W->SpawnActor<AStaticMeshActor>(Position,FRotator::ZeroRotator);
    auto* Mesh=Actor->GetStaticMeshComponent();
    Mesh->SetMobility(EComponentMobility::Movable);
    Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube")));
    Mesh->SetWorldScale3D(Scale);
    Mesh->SetCollisionProfileName(TEXT("BlockAll"));
    Mesh->SetCollisionObjectType(ECC_WorldStatic);
    return Actor;
   };
   Enemy->RelocateMatch(FVector(3200,0,60000));
   auto* Floor=Cube(FVector(0,0,59950),FVector(100,100,1));
   auto* Blocker=Cube(FVector(1664,1400,60500),FVector(2,2,10));
   const auto Blocked=Bot->Kit_->CastArea(0);
   T->TestTrue(TEXT("An obstructed shell wing gives a blocked preview"),Blocked.ShellBlocked&&!Blocked.Valid);
   T->TestFalse(TEXT("The same obstruction rejects release"),Bot->Kit_->Cast(0));
   T->TestEqual(TEXT("Blocked shell spends no cooldown"),Bot->Kit_->Cooldown(0),0.f);
   Blocker->Destroy();
   const auto Clear=Bot->Kit_->CastArea(0);
   T->TestTrue(TEXT("Removing the obstruction opens placement"),Clear.Valid&&!Clear.ShellBlocked);
   T->TestTrue(TEXT("The preview matches Dagon's authored shell height"),
    FMath::IsNearlyEqual(Clear.ShieldHeight,Bot->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*1.56f));
   T->TestTrue(TEXT("A clear shell can deploy"),Bot->Kit_->Cast(0));
   bool Matched=false;
   for(TActorIterator<ACultChaosShield> It(W);It;++It)
    if(It->GetOwner()==Bot) Matched=It->GetActorTransform().Equals(Clear.ShieldTransform(),.01f);
   T->TestTrue(TEXT("The shell occupies the preview transform"),Matched);
   Floor->Destroy();
  }
 }
 static void VerifyBotAbilityOpportunity(FAutomationTestBase* T,ACultMatchDirector* M) {
  auto* W=M->GetWorld(); M->SetActorTickEnabled(false); M->State_->Warmup=0; M->State_->Over=false;
  auto& Fighter=M->State_->Fighters[6];
  if(Fighter.Pawn.IsValid()) Fighter.Pawn->Destroy();
  Fighter.Pawn=nullptr; Fighter.Kit=TEXT("cthulhu_avatar"); M->SpawnFighter(6);
  HoldBots(M,true); Park(M); Unshield(M);
  auto* Bot=Fighter.Pawn.Get();
  auto* Enemy=M->Fighters()[0].Pawn.Get();
  Bot->bBotControlled_=true;
  M->GrantXP(6,300);
  Bot->RelocateMatch(FVector(0,0,60000)); Enemy->RelocateMatch(FVector(23000,0,60000));
  Bot->SetBotAim(Enemy);
  Fighter.Shield=3.f; Fighter.Recall=2.f;
  T->TestFalse(TEXT("An out-of-range area cast preserves the cooldown"),Bot->Kit_->Cast(1));
  T->TestTrue(TEXT("Bad aim preserves protection and recall"),Fighter.Shield==3.f&&Fighter.Recall==2.f);
  T->TestEqual(TEXT("No cooldown is spent on an invalid aim point"),Bot->Kit_->Cooldown(1),0.f);
  Enemy->RelocateMatch(FVector(3600,0,60000));
  const auto Aim=Bot->CameraAim();
  M->State_->Fighters[0].Shield=3.f;
  const FVector ProtectedAt=Enemy->GetActorLocation();
  Bot->ResolveSkillHit(Bot->Kit_->Def.fAbility,Enemy,ProtectedAt,1);
  auto Pull=Bot->Kit_->Def.fAbility; Pull.effectKind="pull"; Pull.effectPower=10.f;
  Bot->ResolveSkillHit(Pull,Enemy,Bot->GetActorLocation(),2);
  Enemy->Control_.Tick(0);
  T->TestFalse(TEXT("Spawn protection prevents fear"),Enemy->Control_.Fear);
  T->TestTrue(TEXT("Spawn protection prevents displacement"),Enemy->GetActorLocation().Equals(ProtectedAt,.1f));
  M->State_->Fighters[0].Shield=0;
  if(!M->State_->Moba) {
   auto* Support=M->Fighters()[1].Pawn.Get();
   const FVector Home=Support->GetActorLocation();
   T->TestEqual(TEXT("Isolation caps Nightmare Veil at 2.5 seconds"),CultCthulhu::NightmareDuration(Bot,Enemy,4.f),2.5f);
   Support->SetActorLocation(Enemy->GetActorLocation()+FVector(0,1500,0));
   T->TestEqual(TEXT("A visible ally shares the nightmare"),CultCthulhu::NightmareDuration(Bot,Enemy,4.f),1.25f);
   Support->SetActorLocation(Home);
  }
  T->TestTrue(TEXT("The same bot casts Nightmare Veil at a valid distant target"),Bot->Kit_->Cast(1));
  T->TestTrue(TEXT("A committed cast ends protection and recall"),Fighter.Shield==0&&Fighter.Recall==0);
  bool Disk=false;
  for(TActorIterator<ACultSkillAttack> It(W);It;++It)
   if(It->GetOwner()==Bot&&It->Shape==ACultSkillAttack::EShape::GroundDisk) {
    Disk=It->GetActorLocation().Equals(Aim.ImpactPoint,1);
    It->Tick(0); It->Tick(.7f);
   }
  Enemy->Control_.Tick(0);
  T->TestTrue(TEXT("The bot's fear zone commits at the crosshair surface"),Disk);
  T->TestTrue(TEXT("The distant occupant receives fear from the aimed zone"),Enemy->Control_.Fear);
  if(!M->State_->Moba) {
   auto* Ally=M->Fighters()[5].Pawn.Get();
   auto Stun=Bot->Kit_->Def.fAbility; Stun.effectKind="stun"; Stun.effectPower=1.f;
   Ally->ResolveSkillHit(Stun,Enemy,Enemy->GetActorLocation(),0);
   Enemy->Control_.Tick(0);
   T->TestTrue(TEXT("A second caster cannot chain stun onto fear"),Enemy->Control_.Fear&&!Enemy->Control_.Stun);
   auto Slow=Stun; Slow.effectKind="debuff";
   Ally->ResolveSkillHit(Slow,Enemy,Enemy->GetActorLocation(),0);
   Enemy->Control_.Tick(0);
   T->TestTrue(TEXT("Soft control can still land during fear"),Enemy->Control_.Speed<1.f);
  }
 }
 static void VerifyBotMeleeReach(FAutomationTestBase* T,ACultMatchDirector* M) {
  auto* W=M->GetWorld(); M->SetActorTickEnabled(false); M->State_->Warmup=0; M->State_->Over=false;
  auto& Fighter=M->State_->Fighters[5];
  if(Fighter.Pawn.IsValid()) Fighter.Pawn->Destroy();
  Fighter.Pawn=nullptr; Fighter.Kit=TEXT("rhan_tegoth"); M->SpawnFighter(5);
  HoldBots(M,true); Park(M); Unshield(M);
  auto* Bot=M->Fighters()[5].Pawn.Get(); auto* Enemy=M->Fighters()[0].Pawn.Get(); Bot->bBotControlled_=true;
  Bot->Kit_->SetHeavyCooldown(999.f);
  auto Reset=[&](FVector EnemyFeet) {
   for(TActorIterator<ACultSkillAttack> It(W);It;++It) It->Destroy();
   Bot->RelocateMatch(FVector(0,0,60000)); Enemy->RelocateMatch(EnemyFeet);
   Bot->DashTime_=Bot->DashCooldown_=Bot->SmashCooldown_=Bot->SwingTime_=0;
   for(int Slot=0;Slot<3;++Slot) Bot->Kit_->SetCooldown(Slot,999);
   auto& F=M->State_->Fighters[5]; F.Lane=1; F.RouteStep=2; F.Think=0; F.DomPath.Reset(); F.Retreating=false; F.NextTacticalMove=999; M->State_->BotThreats[5]=FCultBotThreatMemory();
  };
  auto Swings=[&]() { TArray<ACultSkillAttack*> Out; for(TActorIterator<ACultSkillAttack> It(W);It;++It) if(It->GetOwner()==Bot&&It->Shape==ACultSkillAttack::EShape::Sweep) Out.Add(*It); return Out; };
  Reset(FVector(2900,0,60000)); M->BotThink(5,.016f);
  T->TestEqual(TEXT("A twenty-metre bot preserves its swing when the target is beyond actual melee reach"),Swings().Num(),0);
  Reset(FVector(1000,0,60000));
  Fighter.Shield=3.f; Bot->SmashCooldown_=.4f; Bot->Smash();
  T->TestEqual(TEXT("Rejected swing preserves protection"),Fighter.Shield,3.f);
  Bot->SmashCooldown_=0;
  const float Before=Enemy->GetHealth(); M->BotThink(5,.016f); auto Close=Swings();
  T->TestEqual(TEXT("Accepted swing ends protection"),Fighter.Shield,0.f);
  T->TestEqual(TEXT("The same bot commits a swing against a physically reachable target"),Close.Num(),1);
  for(auto* A:Close) {
   A->Tick(0);
   for(int Frame=1;Frame<=30&&IsValid(A);++Frame) {
    Bot->AttackPlayback_.Began=W->GetTimeSeconds()-Frame*.016f;
    Bot->UpdateVesselMotion(.016f);
    A->Tick(.016f);
   }
  }
  T->TestTrue(TEXT("Reachable control swing causes real physical contact damage"),Enemy->GetHealth()<Before);
  if(!M->State_->Moba) {
   Reset(FVector(1000,0,60000)); Bot->Smash();
   auto FollowUp=Swings();
   T->TestEqual(TEXT("The follow-up carries the slow"),Bot->Kit_->MeleeStage(),2);
   T->TestEqual(TEXT("One follow-up swing"),FollowUp.Num(),1);
   for(auto* Attack:FollowUp) {
    // Replay the same contact callback independently of sweep deduplication.
    auto Contact=[&]() { Attack->Hit(Enemy,Enemy->GetActorLocation()); Enemy->Control_.Tick(0); };
    const float HP=Enemy->GetHealth();
    M->State_->Fighters[0].Shield=3.f; Contact();
    T->TestTrue(TEXT("Shield rejects damage and combo slow"),Enemy->GetHealth()==HP&&Enemy->Control_.Speed==1.f);
    M->State_->Fighters[0].Shield=0; Enemy->EvadeTime_=.1f; Contact();
    T->TestTrue(TEXT("Evade rejects damage and combo slow"),Enemy->GetHealth()==HP&&Enemy->Control_.Speed==1.f);
    Enemy->EvadeTime_=0; Contact();
    T->TestTrue(TEXT("An exposed target takes damage and combo slow"),Enemy->GetHealth()<HP&&Enemy->Control_.Speed<1.f);
   }
  }
  if(M->State_->Moba) {
   Reset(M->Base(0));
   auto* Floor=W->SpawnActor<AStaticMeshActor>(FVector(0,0,59950),FRotator::ZeroRotator); auto* C=Floor->GetStaticMeshComponent(); C->SetMobility(EComponentMobility::Movable); C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"))); C->SetWorldScale3D(FVector(200,200,1)); C->SetCollisionProfileName(TEXT("BlockAll"));
   auto* Minion=M->AddUnit(0,0,0,-1,FVector(1800,0,60000),100,0,0,0); Minion->SetActorTickEnabled(false);
   const FVector Start=Bot->FeetLocation();
   for(int Step=0;Step<30;++Step) { M->BotThink(5,.016f); Bot->GetCharacterMovement()->TickComponent(.016f,LEVELTICK_All,nullptr); }
   T->TestTrue(TEXT("A short-reach bot physically closes the old stopping gap against a small minion"),Bot->FeetLocation().X>Start.X+150);
   T->AddInfo(FString::Printf(TEXT("Small-minion approach: %.1fcm actual advance; remaining separation %.1fcm"),Bot->FeetLocation().X-Start.X,FVector::Dist2D(Bot->FeetLocation(),Minion->GetActorLocation())));
  }
 }
 static TArray<TWeakObjectPtr<ACultMatchUnit>> AlliedObjectiveRouteProbes(ACultMatchDirector* M) {
  M->State_->Warmup=0; M->State_->NextWave=1000; HoldBots(M,true); Park(M);
  for(auto& F:M->State_->Fighters) if(auto* P=F.Pawn.Get()) P->GetCharacterMovement()->DisableMovement();
  for(auto& U:M->State_->Units) if(U.IsValid()) { U->Range=0; U->Dps=0; if(!U->IsStructure()) U->Destroy(); }
  TArray<TWeakObjectPtr<ACultMatchUnit>> Probes;
  for(int Team=0;Team<2;++Team) for(int Kind=0;Kind<3;++Kind) {
   auto* U=M->AddUnit(Team,1,Kind,-1,FVector(Team?27700:-27700,0,0),120,0,0,600); U->Waypoint=2; Probes.Add(U);
  }
  return Probes;
 }
 static ACultUlhuPlayerPawn* PreparePhysicalDodge(ACultMatchDirector* M,bool Defend,TSharedRef<bool> Contact) {
  M->SetActorTickEnabled(false); M->State_->Warmup=0; M->State_->Over=false;
  for(TActorIterator<ACultSkillAttack> It(M->GetWorld());It;++It) It->Destroy();
  M->SpawnFighter(1); HoldBots(M,true); Unshield(M);
  auto* Bot=M->Fighters()[1].Pawn.Get(); auto* Caster=M->Fighters()[5].Pawn.Get();
  Bot->RelocateMatch(FVector(0,0,60050)); Caster->RelocateMatch(FVector(-5000,0,60050));
  Bot->bBotControlled_=Defend; Bot->DashCooldown_=Bot->EvadeTime_=0;
  if(Defend) Bot->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
  const FTransform Transform(Bot->GetActorLocation()+FVector(-5000,0,0));
  auto* A=M->GetWorld()->SpawnActorDeferred<ACultSkillAttack>(ACultSkillAttack::StaticClass(),Transform,Caster,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
  A->Shape=ACultSkillAttack::EShape::Bolt; A->Direction=FVector::ForwardVector; A->Reach=10000; A->Radius=40; A->Speed=4000; A->Windup=.4f; A->Duration=4;
  A->Hit=[Bot,Caster,Contact](AActor* Target,FVector Point) { if(Target==Bot) { *Contact=true; ACultSkillAttack::Hurt(Target,20,Caster,Point); } };
  A->FinishSpawning(Transform); return Bot;
 }
 static bool ObservePhysicalDodge(ACultMatchDirector* M,float Now) { return CultBotThreat::Respond(M->Fighters()[1].Pawn.Get(),M->State_->BotThreats[1],Now,1); }
 static void VerifyDashSafety(FAutomationTestBase* T,ACultUlhuPlayerPawn* Bot) {
  T->TestTrue(TEXT("Open supported ground permits a defensive dash"),CultBotThreat::SafeDash(Bot,FVector::YAxisVector));
  auto* Wall=Bot->GetWorld()->SpawnActor<AStaticMeshActor>(Bot->GetActorLocation()+FVector(0,Bot->DashTravelDistance()*.65f,0),FRotator::ZeroRotator);
  Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable); Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"))); Wall->SetActorScale3D(FVector(100,1,100));
  T->TestFalse(TEXT("A solid wall rejects the dash path"),CultBotThreat::SafeDash(Bot,FVector::YAxisVector)); Wall->Destroy();
  Bot->RelocateMatch(FVector(19000,0,60050));
  T->TestFalse(TEXT("An unsupported landing beyond the platform rejects a dash"),CultBotThreat::SafeDash(Bot,FVector::ForwardVector));
  Bot->RelocateMatch(FVector(0,0,60050));
 }
 static void Unshield(ACultMatchDirector* M) { for(auto& F:M->State_->Fighters) { F.Shield=0; if(F.Pawn.IsValid()) F.Pawn->EvadeTime_=0; } }
 static void VerifyBotThreatDecisions(FAutomationTestBase* T,ACultMatchDirector* M) {
  M->State_->Warmup=0; M->State_->NextWave=1000; M->State_->Time=10; HoldBots(M,true); Unshield(M);
  auto* Bot=M->Fighters()[1].Pawn.Get(); auto* Caster=M->Fighters()[5].Pawn.Get(); Bot->bBotControlled_=true;
  auto Reset=[&]() {
   for(TActorIterator<ACultSkillAttack> It(M->GetWorld());It;++It) It->Destroy();
   M->SpawnFighter(1); Unshield(M); Bot->RelocateMatch(FVector::ZeroVector); Caster->RelocateMatch(FVector(-2500,0,0));
   Bot->GetCharacterMovement()->SetMovementMode(MOVE_Walking); Bot->DashTime_=Bot->DashCooldown_=Bot->EvadeTime_=0;
   Bot->GetCharacterMovement()->RemoveRootMotionSource(TEXT("CultDash")); Bot->SmashCooldown_=10;
   for(int I=0;I<3;++I) Bot->Kit_->SetCooldown(I,999);
   M->State_->Fighters[1].Think=0; M->State_->Fighters[1].RouteStep=2; M->State_->Fighters[1].NextTacticalMove=999; M->State_->Time+=1;
  };
  auto Attack=[&](ACultSkillAttack::EShape Shape,FVector Origin,FVector Direction,float Windup) {
   FTransform Transform(Origin); auto* A=M->GetWorld()->SpawnActorDeferred<ACultSkillAttack>(ACultSkillAttack::StaticClass(),Transform,Caster,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
   A->Shape=Shape; A->Direction=Direction; A->Reach=4000; A->Radius=40; A->Speed=5000; A->Windup=Windup; A->Duration=2;
   A->Hit=[](AActor*,FVector){}; A->FinishSpawning(Transform); return A;
  };
  auto ObserveTwice=[&]() { M->BotThink(1,.001f); M->State_->Time+=.25f; M->BotThink(1,.001f); };
  Reset(); Attack(ACultSkillAttack::EShape::Beam,Bot->GetActorLocation()+FVector(-2500,0,0),FVector::YAxisVector,.45f); ObserveTwice();
  T->TestEqual(TEXT("An aimed-away beam does not waste a defensive dash"),Bot->DashTime_,0.f);
  Reset(); auto* Wall=M->GetWorld()->SpawnActor<AStaticMeshActor>(Bot->GetActorLocation()+FVector(-1250,0,0),FRotator::ZeroRotator);
  Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable); Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"))); Wall->SetActorScale3D(FVector(5,100,100));
  Attack(ACultSkillAttack::EShape::Beam,Bot->GetActorLocation()+FVector(-2500,0,0),FVector::ForwardVector,.45f); ObserveTwice();
  T->TestEqual(TEXT("A windup blocked by solid cover does not waste a dash"),Bot->DashTime_,0.f); Wall->Destroy();
  Reset(); auto* Above=Attack(ACultSkillAttack::EShape::Sphere,Bot->GetActorLocation()+FVector(0,0,7000),FVector::ForwardVector,.45f); Above->Reach=2000; ObserveTwice();
  T->TestEqual(TEXT("An aura outside the actual vertical volume does not waste a dash"),Bot->DashTime_,0.f);
  Reset(); Attack(ACultSkillAttack::EShape::Bolt,Bot->GetActorLocation()+FVector(-2500,0,0),FVector::ForwardVector,0); M->BotThink(1,.001f);
  T->TestEqual(TEXT("A newly observed flying projectile cannot cause an instant reaction"),Bot->DashTime_,0.f);
  M->State_->Time+=.25f; M->State_->Fighters[1].Think=0; M->BotThink(1,.001f);
  T->TestTrue(TEXT("An actual incoming flying projectile can trigger a delayed defensive dash"),Bot->DashTime_>0);
  T->AddInfo(FString::Printf(TEXT("Bot threat decisions mode=%d final dash=%.3f"),int(M->Mode()),Bot->DashTime_));
 }
 static void VerifySporeCannon(FAutomationTestBase* T,ACultMatchDirector* M,ACultUlhuPlayerPawn* P) {
  auto* World=M->GetWorld();
  M->State_->Warmup=0;
  Park(M); Unshield(M);
  P->bBotControlled_=true;
  P->RelocateMatch(FVector(0,0,20000));
  auto* Direct=M->Fighters()[5].Pawn.Get();
  auto* Nearby=M->Fighters()[6].Pawn.Get();
  auto* Distant=M->Fighters()[7].Pawn.Get();
  auto* Ally=M->Fighters()[1].Pawn.Get();
  Direct->RelocateMatch(FVector(4500,0,20000));
  Nearby->RelocateMatch(FVector(3650,1430,20000));
  Distant->RelocateMatch(FVector(4500,4200,20000));
  Ally->RelocateMatch(FVector(4500,-1750,20000));
  const float NearHp=Nearby->GetHealth(), FarHp=Distant->GetHealth(), AllyHp=Ally->GetHealth(), DirectHp=Direct->GetHealth();
  P->SetBotAim(Direct);
  for(TActorIterator<ACultSkillAttack> It(World);It;++It) It->Destroy();
  P->Smash();
  ACultSkillAttack* Shot=nullptr;
  for(TActorIterator<ACultSkillAttack> It(World);It;++It) if(It->GetOwner()==P) { Shot=*It; break; }
  if(!T->TestNotNull(TEXT("Shub's normal LMB creates a physical projectile"),Shot)) return;
  T->TestEqual(TEXT("Cannon flies at 270 m/s"),Shot->Speed,27000.f);
  T->TestEqual(TEXT("Cannon can fire every 0.62 seconds"),P->SmashCooldown_,.62f);
  T->TestEqual(TEXT("Cannon remains on its aimed line"),Shot->Gravity,0.f);
  Shot->Tick(0); Shot->Tick(.38f);
  const float DirectDamage=9.f*M->DamageMultiplier(P);
  T->TestTrue(TEXT("A real collision damages the direct target once"),FMath::IsNearlyEqual(DirectHp-Direct->GetHealth(),DirectDamage,.05f));
  T->TestTrue(TEXT("The nearby enemy takes reduced splash damage"),Nearby->GetHealth()<NearHp&&NearHp-Nearby->GetHealth()<DirectDamage);
  T->TestEqual(TEXT("A distant enemy is beyond splash range"),Distant->GetHealth(),FarHp);
  T->TestEqual(TEXT("The explosion never damages an ally"),Ally->GetHealth(),AllyHp);

  auto* Wall=World->SpawnActor<AStaticMeshActor>(FVector(4500,0,21400),FRotator::ZeroRotator);
  auto* Mesh=Wall->GetStaticMeshComponent();
  Mesh->SetMobility(EComponentMobility::Movable);
  Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube")));
  Mesh->SetWorldScale3D(FVector(1,45,40));
  Mesh->SetCollisionProfileName(TEXT("BlockAll"));
  Direct->RelocateMatch(FVector(5600,0,20000));
  Nearby->RelocateMatch(FVector(3480,1200,20000));
  const float ShieldedHp=Direct->GetHealth(), ExposedHp=Nearby->GetHealth();
  P->SmashCooldown_=0;
  P->Smash();
  for(TActorIterator<ACultSkillAttack> It(World);It;++It) if(It->GetOwner()==P) {
   It->Tick(0); It->Tick(.38f);
   break;
  }
  T->TestEqual(TEXT("Solid walls stop cannon splash from reaching the other side"),Direct->GetHealth(),ShieldedHp);
  T->TestTrue(TEXT("A cannon shot hitting scenery still damages an exposed enemy"),Nearby->GetHealth()<ExposedHp);
  Wall->Destroy();
  P->ConfigureBot(TEXT("yog_sothoth"),0);
  P->RespawnMatch(FVector(0,0,20000));
  Direct->RelocateMatch(FVector(4900,0,20000));
  const float YogTargetHP=Direct->GetHealth();
  P->SetBotAim(Direct);
  for(TActorIterator<ACultSkillAttack> It(World);It;++It) It->Destroy();
  P->Smash();
  ACultSkillAttack* GateShot=nullptr;
  for(TActorIterator<ACultSkillAttack> It(World);It;++It) if(It->GetOwner()==P) { GateShot=*It; break; }
  if(!T->TestNotNull(TEXT("Yog's real primary creates a projectile"),GateShot)) return;
  T->TestTrue(TEXT("Yog's gate round travels at 324 m/s"),FMath::IsNearlyEqual(GateShot->Speed,32400.f,.01f));
  T->TestEqual(TEXT("Yog's primary recovers in .95 seconds"),P->SmashCooldown_,.95f);
  T->TestEqual(TEXT("Yog's gate round retains a short windup"),GateShot->Windup,.21f);
  GateShot->Tick(0); GateShot->Tick(.40f);
  T->TestTrue(TEXT("Yog's gate round delivers its stronger direct hit"),
   FMath::IsNearlyEqual(YogTargetHP-Direct->GetHealth(),17.f*M->DamageMultiplier(P),.05f));
 }
 static void VerifySummonCredit(FAutomationTestBase* T,ACultMatchDirector* M,ACultUlhuPlayerPawn* P) {
  M->State_->Warmup=0; Unshield(M);
  auto* Enemy=M->Fighters()[5].Pawn.Get(); auto* Support=M->Fighters()[3].Pawn.Get();
  FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Summon=M->GetWorld()->SpawnActor<ACultPopulation>(P->FeetLocation()+FVector(0,1500,100),FRotator::ZeroRotator,Params);
  Summon->SetOwner(P); Summon->SummonTo(0); Summon->SetActorTickEnabled(false);
  P->Kit_->Damage(30); const float Hp=P->GetHealth(),Done=M->Fighters()[0].DamageDone; const int Texts=P->ImpactTexts().Num();
  ACultSkillAttack::Hurt(Enemy,10,Summon,Enemy->GetActorLocation());
  T->TestEqual(TEXT("Summoned hero damage is recorded for its actual summoner"),M->Fighters()[0].DamageDone-Done,10.f);
  T->TestTrue(TEXT("Summoned damage registers the summoner as a recent attacker"),M->State_->Fighters[5].RecentAttackers.Contains(0));
  T->TestEqual(TEXT("Original Thousand Young returns ten percent of actual damage"),P->GetHealth()-Hp,1.f);
  T->TestEqual(TEXT("Summoned contact gives the local summoner one impact entry"),P->ImpactTexts().Num(),Texts+1);
  T->TestTrue(TEXT("Incoming direction remains the physical creature, not its distant summoner"),Enemy->IncomingOrigin().Equals(Summon->GetActorLocation(),1));
  const float FriendlyHp=Support->GetHealth(); ACultSkillAttack::Hurt(Support,10,Summon,Support->GetActorLocation());
  T->TestEqual(TEXT("Friendly summoned attacks cannot damage allied heroes"),Support->GetHealth(),FriendlyHp);
  ACultSkillAttack::Hurt(Enemy,5,Support,Enemy->GetActorLocation());
  const int XP=M->Fighters()[0].XP,AssistXP=M->Fighters()[3].XP,Assists=M->Fighters()[3].Assists; const float Score=M->Score(0);
  const float BeforeKillHp=P->GetHealth(); ACultSkillAttack::Hurt(Enemy,1000,Summon,Enemy->GetActorLocation());
  T->TestEqual(TEXT("The summoner receives the hero elimination"),M->Fighters()[0].Kills,1);
  T->TestEqual(TEXT("A distinct contributing hero retains its assist"),M->Fighters()[3].Assists,Assists+1);
  T->TestEqual(TEXT("Only actual remaining health contributes to summoned damage statistics"),M->Fighters()[0].DamageDone-Done,95.f);
  T->TestTrue(TEXT("Overkill does not inflate the original summon healing passive"),FMath::IsNearlyEqual(P->GetHealth()-BeforeKillHp,8.5f,.01f));
  T->TestTrue(TEXT("Elimination feedback identifies the owner and local involvement"),!M->Eliminations().IsEmpty()&&M->Eliminations().Last().Attacker==M->Fighters()[0].Name&&M->Eliminations().Last().Local);
  if(M->Mode()==ECultPlayMode::Dotgoo) { T->TestEqual(TEXT("Summoned hero last-hit grants the existing hero kill XP"),M->Fighters()[0].XP-XP,75); T->TestEqual(TEXT("Assist retains its existing XP"),M->Fighters()[3].XP-AssistXP,35); }
  else T->TestEqual(TEXT("A summoned hero kill retains Domination's five points"),M->Score(0)-Score,5.f);
  const float AfterKill=P->GetHealth(); ACultSkillAttack::Hurt(Enemy,1000,Summon,Enemy->GetActorLocation());
  T->TestEqual(TEXT("Dead targets pay no repeated kills"),M->Fighters()[0].Kills,1); T->TestEqual(TEXT("Prevented repeated damage supplies no passive healing"),P->GetHealth(),AfterKill);
  M->SpawnFighter(5); Unshield(M);
  if(M->Mode()==ECultPlayMode::Dotgoo) {
   auto* Minion=M->AddUnit(1,1,0,-1,P->FeetLocation()+FVector(3000,0,0),80,0,0,0); const int Before=M->Fighters()[0].XP;
   ACultSkillAttack::Hurt(Minion,1000,Summon,Minion->GetActorLocation());
   T->TestEqual(TEXT("Summoned lane last-hit grants 60 XP rather than only nearby shared XP"),M->Fighters()[0].XP-Before,60);
   for(auto& Weak:M->State_->Units) if(auto* Tower=Weak.Get()) if(Tower->Team==1&&Tower->Kind==3&&!M->UnitProtected(Tower)) {
    const int TowerXP=M->Fighters()[0].XP; ACultSkillAttack::Hurt(Tower,10000,Summon,Tower->GetActorLocation());
    T->TestEqual(TEXT("Summoned tower last-hit grants its owner's 800 XP reward"),M->Fighters()[0].XP-TowerXP,800); break;
   }
  }
  Summon->SetOwner(Support); const int BotKills=M->Fighters()[3].Kills,PlayerKills=M->Fighters()[0].Kills;
  ACultSkillAttack::Hurt(Enemy,1000,Summon,Enemy->GetActorLocation());
  T->TestEqual(TEXT("A bot summoner receives its own summoned kill"),M->Fighters()[3].Kills,BotKills+1);
  T->TestEqual(TEXT("A bot's summon cannot award the human its kill"),M->Fighters()[0].Kills,PlayerKills);
  M->SpawnFighter(5); Unshield(M); Summon->SetOwner(P); Summon->SummonTo(1); P->Kit_->Damage(10);
  const float InvalidHp=P->GetHealth(),InvalidDone=M->Fighters()[0].DamageDone;
  ACultSkillAttack::Hurt(Support,10,Summon,Support->GetActorLocation());
  T->TestEqual(TEXT("A stale owner from a different faction receives no damage credit"),M->Fighters()[0].DamageDone,InvalidDone);
  T->TestEqual(TEXT("A converted or mismatched summon cannot heal its previous owner"),P->GetHealth(),InvalidHp);
  auto* Civilian=M->GetWorld()->SpawnActor<ACultPopulation>(P->FeetLocation()+FVector(0,2200,100),FRotator::ZeroRotator,Params); Civilian->SetOwner(P);
  const float OrdinaryDone=M->Fighters()[0].DamageDone; ACultSkillAttack::Hurt(Enemy,10,Civilian,Enemy->GetActorLocation());
  T->TestEqual(TEXT("Merely owning an ordinary civilian does not grant its damage credit"),M->Fighters()[0].DamageDone,OrdinaryDone); Civilian->Destroy();
  M->SpawnFighter(5); Unshield(M); Summon->SetOwner(P); Summon->SummonTo(0);
  ACultSkillAttack::Hurt(P,1000,Enemy,P->GetActorLocation()); const int Posthumous=M->Fighters()[0].Kills;
  ACultSkillAttack::Hurt(Enemy,1000,Summon,Enemy->GetActorLocation());
  T->TestEqual(TEXT("A surviving summon still credits its defeated summoner"),M->Fighters()[0].Kills,Posthumous+1);
  T->TestTrue(TEXT("Summon healing cannot resurrect a defeated vessel"),P->MatchDead()&&P->GetHealth()<=0);
  T->AddInfo(FString::Printf(TEXT("Summon credit mode=%d local kills=%d bot kills=%d damage=%.1f XP=%d"),int(M->Mode()),M->Fighters()[0].Kills,M->Fighters()[3].Kills,M->Fighters()[0].DamageDone,M->Fighters()[0].XP));
  Summon->Destroy();
 }
 static void Park(ACultMatchDirector* M) { int I=0; for(auto& F:M->State_->Fighters) if(F.Pawn.IsValid()) F.Pawn->RelocateMatch(M->Base(F.Team)+FVector(F.Team?-2600:2600,(I++%5-2)*1500,0)); }
 static TArray<ACultMatchUnit*> Units(ACultMatchDirector* M,int Team,int Kind,int Lane=-1) { TArray<ACultMatchUnit*> Out; for(auto& W:M->State_->Units) if(W.IsValid()&&W->Team==Team&&W->Kind==Kind&&(Lane<0||W->Lane==Lane)) Out.Add(W.Get()); return Out; }
 static void HoldBots(ACultMatchDirector* M,bool Hold) {
  for(int I=1;I<M->State_->Fighters.Num();++I) if(auto* P=M->State_->Fighters[I].Pawn.Get()) {
   P->bBotControlled_=!Hold; P->DashTime_=0; P->GetCharacterMovement()->RemoveRootMotionSource(TEXT("CultDash")); P->GetCharacterMovement()->StopMovementImmediately();
   if(Hold) P->GetCharacterMovement()->DisableMovement(); else P->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
  }
 }
 static void VerifyHealing(FAutomationTestBase* T,ACultMatchDirector* M,ACultUlhuPlayerPawn* Patient) {
  auto* H=M->State_->Fighters[3].Pawn.Get(); auto* Enemy=M->State_->Fighters[5].Pawn.Get();
  T->TestEqual(TEXT("Mirrored support bot retains Mother Hydra's canonical healing slot"),H->HealingAbilitySlot(),1);
  const FVector OldH=H->FeetLocation(),OldP=Patient->FeetLocation();
  H->RelocateMatch(FVector(-14000,17000,0)); Patient->RelocateMatch(FVector(-12000,17000,0));
  M->GrantXP(3,100); H->Kit_->SetCooldown(1,0); Patient->Kit_->Damage(60); H->SetBotAim(Patient);
  const float Before=Patient->GetHealth();
  bool Blocked=false;
  T->TestTrue(TEXT("Heal preview selects the same aimed ally as the cast"),
   H->HealingPatient(H->CameraAim().GetActor(),H->HealingRange(),Blocked)==Patient&&!Blocked);
  T->TestTrue(TEXT("Previewing empty space retains self targeting"),
   H->HealingPatient(nullptr,H->HealingRange(),Blocked)==H&&!Blocked);
  T->TestTrue(TEXT("A living opponent never redirects healing to self"),
   !H->HealingPatient(Enemy,H->HealingRange(),Blocked)&&!Blocked);
  T->TestEqual(TEXT("Preview does not heal"),Patient->GetHealth(),Before);
  T->TestEqual(TEXT("Preview does not start cooldown"),H->Kit_->Cooldown(1),0.f);
  const float HealLimit=Patient->GetMaxHealth()*.105f+.01f;
  T->TestTrue(TEXT("Original Brine Blessing casts onto an aimed allied hero"),H->Kit_->Cast(1));
  T->TestTrue(TEXT("Healing restores a limited share of a wounded hero's health"),Patient->GetHealth()>Before&&Patient->GetHealth()<=Before+HealLimit);
  T->TestTrue(TEXT("Successful healing consumes its original cooldown"),H->Kit_->Cooldown(1)>0);
  H->Kit_->SetCooldown(1,0); Patient->Kit_->Damage(45); const float BotBefore=Patient->GetHealth(); H->SetBotAim(nullptr); M->State_->Fighters[3].Think=0; M->BotThink(3,.35f);
  T->TestTrue(TEXT("Support bot proactively heals an injured allied hero"),Patient->GetHealth()>BotBefore&&Patient->GetHealth()<=BotBefore+HealLimit);
  T->TestFalse(TEXT("Healing rejects opposing heroes"),H->CanHealActor(Enemy));
  for(auto& U:M->State_->Units) if(U.IsValid()) T->TestFalse(TEXT("MOBA minions, towers, and gods cannot receive hero healing"),H->CanHealActor(U.Get()));
  FActorSpawnParameters Params; Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  auto* Cultist=M->GetWorld()->SpawnActor<ACultPopulation>(FVector(-12800,17000,100),FRotator::ZeroRotator,Params); Cultist->SummonTo(0); Cultist->ApplyFaithState(50,80,false);
  T->TestFalse(TEXT("Match summons cannot receive healing either"),H->CanHealActor(Cultist));
  T->TestEqual(TEXT("Summon damage also bypasses all belief/exertion modifiers in matches"),ACultWorldDirector::Find(M->GetWorld())->CultDamage(Cultist,10.f),10.f);
  H->Kit_->Sprint(false,10.f); H->Kit_->SetCooldown(1,0); H->SetBotAim(Cultist);
  auto& Support=M->State_->Fighters[3];
  Support.Shield=3.f; Support.Recall=2.f;
  const float CultHp=Cultist->GetHealth(); T->TestFalse(TEXT("A real cast aimed at a match summon is refused"),H->Kit_->Cast(1)); T->TestEqual(TEXT("Refused target receives no healing"),Cultist->GetHealth(),CultHp); T->TestEqual(TEXT("Refused heal does not spend cooldown"),H->Kit_->Cooldown(1),0.f);
  T->TestTrue(TEXT("Rejected heal preserves protection and recall"),Support.Shield==3.f&&Support.Recall==2.f);
  Support.Shield=Support.Recall=0;
  auto* GI=Cast<UCultUlhuGameInstance>(H->GetGameInstance()); const auto Mode=GI->SelectedMode; GI->SelectedMode=ECultPlayMode::FreeRoam;
  T->TestTrue(TEXT("Friendly cult creatures are healable in Free Roam"),H->CanHealActor(Cultist));
  T->TestTrue(TEXT("A Free Roam heal actually reaches its friendly cult creature"),H->Kit_->Cast(1)); T->TestTrue(TEXT("Cult creature gains real native health"),Cultist->GetHealth()>CultHp);
  Cultist->SummonTo(1); T->TestFalse(TEXT("Other cults cannot receive the healer's blessing"),H->CanHealActor(Cultist));
  auto* Beast=M->GetWorld()->SpawnActor<ACultFeralBeast>(FVector(-10000,18000,100),FRotator::ZeroRotator,Params); T->TestFalse(TEXT("Wild creatures are not cult members"),H->CanHealActor(Beast)); Beast->Destroy();
  GI->SelectedMode=Mode; Cultist->SetOwner(H); Cultist->SummonTo(0);
  const FString Identity=H->CharacterId_; H->CharacterId_=TEXT("shub_niggurath"); H->Kit_->Damage(40); const float ShubBefore=H->GetHealth();
  Unshield(M); const float EnemyBefore=Enemy->GetHealth(); ACultSkillAttack::Hurt(Enemy,10,Cultist,Enemy->GetActorLocation());
  T->TestTrue(TEXT("Thousand Young returns 10 percent of actual summon damage to its owner"),FMath::IsNearlyEqual(H->GetHealth()-ShubBefore,(EnemyBefore-Enemy->GetHealth())*.1f,.01f)&&H->GetHealth()>ShubBefore);
  H->CharacterId_=Identity; H->Kit_->Heal(1000); Enemy->Kit_->Heal(1000); Cultist->Destroy();
  Patient->Kit_->Heal(1000); Patient->Kit_->Damage(40); Patient->LastCombatAt_=M->GetWorld()->GetTimeSeconds()-4.9f;
  float Hp=Patient->GetHealth(); Patient->UpdateRecovery(.1f); T->TestEqual(TEXT("No passive healing during the five-second combat lock"),Patient->GetHealth(),Hp);
  Patient->LastCombatAt_=M->GetWorld()->GetTimeSeconds()-5.5f; Patient->UpdateRecovery(1.f);
  T->TestTrue(TEXT("Only the post-delay half second regenerates at 1.5 percent max health per second"),
   FMath::IsNearlyEqual(Patient->GetHealth()-Hp,Patient->GetMaxHealth()*.015f*.5f,.01f));
  Patient->MarkCombat(); Hp=Patient->GetHealth(); Patient->UpdateRecovery(1.f); T->TestEqual(TEXT("A new combat action immediately stops passive regeneration"),Patient->GetHealth(),Hp);
  Patient->Kit_->Heal(1000); H->Kit_->SetCooldown(1,0); H->SetBotAim(nullptr); H->RelocateMatch(OldH); Patient->RelocateMatch(OldP);
 }
 static FString Describe(ACultUlhuPlayerPawn* P) { return FString::Printf(TEXT("%s hp%.1f at%s stop%d stun%d fear%d speed%.1f dash%.2f"),*P->CharacterId_,P->GetHealth(),*P->FeetLocation().ToCompactString(),P->Control_.Stop,P->Control_.Stun,P->Control_.Fear,P->Control_.Speed,P->DashTime_); }
 static void ReadySurge(ACultUlhuPlayerPawn* P) { if(P->Kit_) P->Kit_->SetCooldown(2,0); }
 static void VerifyDominationLayout(FAutomationTestBase* T,ACultMatchDirector* M) {
  T->TestTrue(TEXT("Rectangle captures the expanded corner outside the old circle"),M->InsideCapture(FVector(5100,3600,0)));
  T->TestFalse(TEXT("Rectangle excludes beyond its short edge"),M->InsideCapture(FVector(0,3800,0)));
  T->TestFalse(TEXT("Battlement height cannot capture the ground objective"),M->InsideCapture(FVector(0,0,6000)));
  int Decks=0,Ramps=0,Bridges=0,TunnelRamps=0,CryptRamps=0;
  for(TActorIterator<AActor> It(M->GetWorld());It;++It) {
   CryptRamps+=It->ActorHasTag(TEXT("CultDominationCryptRamp")); TunnelRamps+=It->ActorHasTag(TEXT("CultDominationTunnelRamp")); Decks+=It->ActorHasTag(TEXT("CultDominationDeck")); Ramps+=It->ActorHasTag(TEXT("CultDominationRamp")); Bridges+=It->ActorHasTag(TEXT("CultDominationOverpass"));
  }
  T->TestEqual(TEXT("Four physical upper fighting decks"),Decks,4); T->TestEqual(TEXT("Each keep has a walkable access ramp"),Ramps,4); T->TestEqual(TEXT("Both side routes connect by overpasses"),Bridges,2);
  T->TestEqual(TEXT("Two real walkable underground entrances"),TunnelRamps,2);
  T->TestEqual(TEXT("Each keep has a direct catacomb ramp"),CryptRamps,4);
  T->TestFalse(TEXT("Underground heroes cannot capture through the surface"),M->InsideCapture(FVector(0,0,-5000)));
  FCollisionQueryParams Q(SCENE_QUERY_STAT(DominationLayout),false);
  FHitResult H;
  T->TestTrue(TEXT("Broken nave walls actually stop a world collision trace"),M->GetWorld()->LineTraceSingleByObjectType(H,FVector(-15000,2400,2200),FVector(-7000,2400,2200),FCollisionObjectQueryParams(ECC_WorldStatic),Q));
  const auto* P=M->Fighters()[0].Pawn.Get(); const auto* Cap=P->GetCapsuleComponent();
  T->TestFalse(TEXT("The surface slab blocks attacks between the catacomb and seal"),ACultSkillAttack::Clear(M->GetWorld(),FVector(0,0,-3500),FVector(0,0,1500),nullptr,nullptr));
  T->TestFalse(TEXT("Underground buttress cover blocks a physical line of attack"),ACultSkillAttack::Clear(M->GetWorld(),FVector(2850,3000,-3000),FVector(2850,8000,-3000),nullptr,nullptr));
  const float Half=Cap->GetScaledCapsuleHalfHeight(),Radius=Cap->GetScaledCapsuleRadius();
  T->TestFalse(TEXT("A full-size hero capsule fits through the keep's covered lower passage"),M->GetWorld()->SweepSingleByObjectType(H,FVector(4000,12500,Half+3),FVector(17000,12500,Half+3),FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeCapsule(Radius,Half),Q));
 }
 static ACultUlhuPlayerPawn* StartRampWalk(ACultMatchDirector* M) {
  HoldBots(M,true); auto* P=M->State_->Fighters[1].Pawn.Get();
  P->RelocateMatch(FVector(10500,26200,0)); return P;
 }
 static void VerifyMobaTerrain(FAutomationTestBase* T,ACultMatchDirector* M) {
  FCollisionQueryParams Q(SCENE_QUERY_STAT(MobaTerrain),false); FHitResult Hit;
  int Plateaus=0,Ramps=0;
  for(TActorIterator<AActor> It(M->GetWorld());It;++It) { Plateaus+=It->ActorHasTag(TEXT("CultMobaJungleMesa")); Ramps+=It->ActorHasTag(TEXT("CultMobaJungleRamp")); }
  T->TestEqual(TEXT("Four actual jungle plateaus"),Plateaus,4); T->TestEqual(TEXT("Each plateau connects to mid and an outer lane"),Ramps,8);
  for(int Camp=0;Camp<4;++Camp) {
   const auto Ground=FCultMobaJungle::Ground(Camp);
   const bool Found=M->GetWorld()->LineTraceSingleByObjectType(Hit,Ground+FVector(0,0,5000),Ground-FVector(0,0,5000),FCollisionObjectQueryParams(ECC_WorldStatic),Q);
   T->TestTrue(TEXT("Jungle ground collision matches the intended elevation"),Found&&FMath::Abs(Hit.ImpactPoint.Z-Ground.Z)<5);
  }
  auto* Cap=M->Fighters()[0].Pawn->GetCapsuleComponent(); int ObjectivePassages=0;
  for(int Lane=0;Lane<3;++Lane) for(int I=0;I<=FCultMobaRoute::Segments*4;++I) {
   const FVector Center=FCultMobaRoute::Point(0,Lane,I/float(FCultMobaRoute::Segments*4))+FVector(0,0,Cap->GetScaledCapsuleHalfHeight());
   const auto Shape=FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(),Cap->GetScaledCapsuleHalfHeight());
   const bool Supported=M->GetWorld()->SweepSingleByObjectType(Hit,Center+FVector(0,0,1000),Center-FVector(0,0,1000),FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),Shape,Q);
   bool Clear=Supported&&!Hit.bStartPenetrating&&Hit.ImpactNormal.Z>.7f&&Hit.ImpactPoint.Z<750;
   // Solid objectives intentionally occupy some lane centres. Keep every
   // terrain sample, and require a supported full-size side passage there.
   if(!Clear) if(auto* Blocker=Cast<ACultMatchUnit>(Hit.GetActor())) if(Blocker->IsStructure()) {
    const auto* Obstacle=Blocker->FindComponentByClass<UCapsuleComponent>();
    const auto Tangent=FCultMobaRoute::Project(0,Lane,Center).Tangent; const FVector Side(-Tangent.Y,Tangent.X,0);
    const float Offset=Cap->GetScaledCapsuleRadius()+Obstacle->GetScaledCapsuleRadius()+150;
    for(int Sign:{-1,1}) {
     const FVector Around=Center+Side*Offset*Sign; FHitResult Passage;
     if(M->GetWorld()->SweepSingleByObjectType(Passage,Around+FVector(0,0,1000),Around-FVector(0,0,1000),FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),Shape,Q)&&!Passage.bStartPenetrating&&Passage.ImpactNormal.Z>.7f&&Passage.ImpactPoint.Z<750) { Clear=true; break; }
    }
    if(Clear) ++ObjectivePassages;
   }
   T->TestTrue(TEXT("Every lane sample supports the full-size capsule or a real side passage at its solid objective"),Clear);
   if(!Clear) T->AddInfo(FString::Printf(TEXT("Lane %d sample %d found %d penetrating %d actor %s normal %s impact %s location %s"),Lane,I,Supported,Hit.bStartPenetrating,*GetNameSafe(Hit.GetActor()),*Hit.ImpactNormal.ToCompactString(),*Hit.ImpactPoint.ToCompactString(),*Hit.Location.ToCompactString()));
  }
  T->AddInfo(FString::Printf(TEXT("Lane terrain: %d full-size samples; %d solid-objective samples have supported side passages"),3*(FCultMobaRoute::Segments*4+1),ObjectivePassages));
 }
 static void VerifyRelicHeight(FAutomationTestBase* T,ACultMatchDirector* M,ACultUlhuPlayerPawn* P) {
  auto& F=M->State_->Fighters[0]; const int OriginalLevel=F.Level; F.Level=20;
  auto& Relic=M->State_->Relics[2]; Relic.Channel=0; Relic.ChannelSlot=-1;
  P->RoutePlayerInput(ECultPlayerInput::Interact,true);
  P->RelocateMatch(FVector(Relic.Point.X,Relic.Point.Y,0)); M->UpdateRelics(.2f);
  T->TestEqual(TEXT("A hero below the plateau cannot collect its relic through solid ground"),Relic.Channel,0.f);
  P->RoutePlayerInput(ECultPlayerInput::Interact,false);
  P->RelocateMatch(Relic.Point); M->UpdateRelics(.2f);
  T->TestEqual(TEXT("Standing on the relic without E gives no progress"),Relic.Channel,0.f);
  const float IdleScale=Relic.Visual->GetActorScale3D().X;
  P->RoutePlayerInput(ECultPlayerInput::Interact,true);
  M->UpdateRelics(2.f);
  T->TestTrue(TEXT("Holding E charges the glow without collecting early"),Relic.Channel>1.9f&&Relic.Claim<0&&Relic.Visual->GetActorScale3D().X>IdleScale);
  P->RoutePlayerInput(ECultPlayerInput::Interact,false);
  T->TestEqual(TEXT("Releasing E immediately resets the claim"),Relic.Channel,0.f);
  P->RoutePlayerInput(ECultPlayerInput::Interact,true);
  M->UpdateRelics(1.f);
  const float OldShield=F.Shield,Now=M->State_->Time;
  F.Shield=0;
  P->ReceiveDamage(1.f);
  T->TestTrue(TEXT("An actual hit resets the claim and locks it out for three seconds"),
   Relic.Channel==0&&FMath::IsNearlyEqual(F.RelicBlockedUntil-Now,3.f,.01f));
  M->UpdateRelics(1.f);
  T->TestEqual(TEXT("Holding E through an interruption does not progress"),Relic.Channel,0.f);
  P->RoutePlayerInput(ECultPlayerInput::Interact,false);
  P->RoutePlayerInput(ECultPlayerInput::Interact,true);
  M->State_->Time=Now+2.9f;
  M->UpdateRelics(.1f);
  T->TestEqual(TEXT("Pressing again before the full lockout still gives no progress"),Relic.Channel,0.f);
  M->State_->Time=Now+3.1f;
  const float Power=F.RelicMult;
  auto* Contestant=M->State_->Fighters[5].Pawn.Get();
  const FVector Previous=Contestant->FeetLocation();
  Contestant->RelocateMatch(Relic.Point+FVector(300,0,0));
  M->UpdateRelics(1.f);
  T->TestTrue(TEXT("An enemy beside the relic contests the hold"),Relic.Contested&&Relic.Channel==0);
  Contestant->RelocateMatch(Previous);
  M->UpdateRelics(Relic.Need-.2f);
  T->TestTrue(TEXT("The full hold is needed to collect"),Relic.Claim<0);
  M->UpdateRelics(.25f);
  T->TestTrue(TEXT("Completing the hold grants the relic exactly once"),Relic.Claim==0&&F.RelicMult>Power&&!Relic.Visual.IsValid());
  P->RoutePlayerInput(ECultPlayerInput::Interact,false);
  F.RelicBlockedUntil=0; F.Shield=OldShield; F.RelicMult=Power; F.Level=OriginalLevel;
  Relic.Claim=-1;
  M->State_->Time=Now;
  auto& Veilheart=M->State_->Relics.Last();
  const float Spawn=Veilheart.Spawn;
  Veilheart.Spawn=Now;
  M->UpdateRelics(.1f);
  T->TestTrue(TEXT("The special relic spawns at one of the two mid-jungle sites and announces its side"),
   Veilheart.IsRoving()&&Veilheart.Visual.IsValid()&&FMath::IsNearlyEqual(FMath::Abs(Veilheart.Point.Y),8500.0)&&
   M->Announcement().Contains(Veilheart.Point.Y<0?TEXT("NORTH JUNGLE"):TEXT("SOUTH JUNGLE")));
  Veilheart.Spawn=Spawn; Veilheart.Point=FVector::ZeroVector; M->State_->RelicNoticeUntil=0;
  M->RefreshRelicVisuals();
 }
 static ACultMatchUnit* TerrainReturn(ACultMatchDirector* M,ACultUlhuPlayerPawn* Player,int Camp=2,int Lane=2) {
  auto* U=M->AddUnit(1,Lane,0,-1,FCultMobaJungle::Ground(Camp),80,8,800,600);
  U->TryLift(Player); U->LandMiss(U->GetActorLocation()+FVector(200,0,100)); return U;
 }
 static void IsolateJungleReturns(ACultMatchDirector* M) {
  HoldBots(M,true); Park(M); M->State_->NextWave=1000;
  for(auto& Weak:M->State_->Units) if(auto* U=Weak.Get()) { if(U->IsStructure()) { U->Range=0; U->Dps=0; } else U->Destroy(); }
 }
 static void HoldWaveObservers(ACultMatchDirector* M) { HoldBots(M,true); Park(M); for(auto& F:M->State_->Fighters) if(auto* P=F.Pawn.Get()) { P->GetCharacterMovement()->DisableMovement(); P->SetActorTickEnabled(false); } }
 static int WaveNumber(ACultMatchDirector* M) { return M->State_->Wave; }
 static void ToMatchPoint(ACultMatchDirector* M) { while(M->Score(0)<400) M->State_->Capture->notePlayerKill(0); }
 static float Time(ACultMatchDirector* M) { return M->State_->Time; }
 static void WindClock(ACultMatchDirector* M,float Amount) { M->State_->Capture->update(Amount); }
};
class FCultChaosShieldObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test;
 bool Entered=false;
 double Started=FPlatformTime::Seconds();
public:
 explicit FCultChaosShieldObservation(FAutomationTestBase* In):Test(In) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Started>90) { Test->AddError(TEXT("Chaos shield test timed out")); return true; }
  auto* World=GEditor->PlayWorld.Get();
  if(!World||World->bIsTearingDown) return false;
  if(World->GetName().Contains(TEXT("L_MainMenu"))) {
   if(!Entered) {
    Entered=true;
    auto* Game=Cast<UCultUlhuGameInstance>(World->GetGameInstance());
    Game->SelectedCharacterId=TEXT("bokrug");
    Game->OpenCharacterSelect(ECultPlayMode::Domination);
    Game->StartPlay();
   }
   return false;
  }
  auto* Match=ACultMatchDirector::Find(World);
  if(!Match||Match->Warmup()>0||Match->Fighters().Num()!=10) return false;
  Match->SetActorTickEnabled(false);
  auto* Tank=Match->Fighters()[0].Pawn.Get();
  auto* Foe=Match->Fighters()[5].Pawn.Get();
  const TPair<FString,int> ShieldKits[]={{TEXT("bokrug"),1},{TEXT("ghatanothoa"),1},{TEXT("rhan_tegoth"),0}};
  for(const auto& Kit:ShieldKits) {
   cultulhu::CharacterDef Def;
   Test->TestTrue(Kit.Key+TEXT(" has its shield in the intended slot"),CultCanonicalKit::Load(Kit.Key,Def)&&
    (Kit.Value==0?Def.qAbility:Def.fAbility).effectKind=="chaos_shield");
  }
  FCultMatchTestAccess::Park(Match);
  for(TActorIterator<ACultSkillAttack> It(World);It;++It) It->Destroy();
  Tank->RelocateMatch(FVector(-3000,-1600,0));
  Foe->RelocateMatch(FVector(2800,-1600,0));
  Tank->AltReleased();
  if(auto* Arm=Tank->FindComponentByClass<USpringArmComponent>()) Arm->SetComponentTickEnabled(false);
  auto* Camera=Tank->FindComponentByClass<UCameraComponent>();
  Camera->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
  Camera->SetWorldLocation(FVector(-1750,-1600,2600));
  Camera->SetWorldRotation((FVector(0,-1600,0)-Camera->GetComponentLocation()).Rotation());
  const auto Aim=Tank->CameraAim();
  Tank->RoutePlayerInput(ECultPlayerInput::F,true);
  const auto Area=Tank->CastAreaPreview();
  Test->AddInfo(FString::Printf(TEXT("Tank %s, F %s, aim %s, normal %s, preview slot %d"),*Tank->GetCharacterId(),
   *Tank->CombatHUD().AbilityNames[1],*Aim.ImpactPoint.ToCompactString(),*Aim.ImpactNormal.ToCompactString(),Area.Slot));
  Test->TestTrue(TEXT("Holding F shows an aimed barrier preview"),Area.Valid&&!Area.ShieldNormal.IsNearlyZero());
  Test->TestFalse(TEXT("Preview does not spawn a shield"),bool(TActorIterator<ACultChaosShield>(World)));
  Tank->RoutePlayerInput(ECultPlayerInput::F,false);
  TActorIterator<ACultChaosShield> ShieldIt(World);
  auto* Shield=ShieldIt?*ShieldIt:nullptr;
  if(!Test->TestNotNull(TEXT("Releasing Bokrug F places his shield"),Shield)) return true;
  Test->TestEqual(TEXT("Shield starts at its authored integrity"),Shield->Durability(),75.f);
  Test->TestTrue(TEXT("The shield expires after a short deployment"),Shield->GetLifeSpan()>9.9f&&Shield->GetLifeSpan()<=10.f);
  auto* Veil=Shield->FindComponentByClass<UProceduralMeshComponent>();
  Test->TestTrue(TEXT("An actual veil mesh uses the translucent effect material"),Veil&&Veil->GetNumSections()>0&&
   Veil->GetMaterial(0)&&Veil->GetMaterial(0)->GetBlendMode()==BLEND_Additive);
  const FVector Center=Shield->GetActorLocation(),Across=Shield->GetActorRightVector();
  Test->TestTrue(TEXT("The shield is centered above the aimed ground point"),
   Center.Equals(Area.Center+FVector(0,0,ACultChaosShield::Height*.5f),5.f));
  auto Fire=[&](ACultUlhuPlayerPawn* Shooter,bool Ally,ACultSkillAttack::EShape Kind,float Power) {
   const FVector Origin=Center+Across*850+Shield->GetActorForwardVector()*(Ally?-1800:1800);
   const FTransform Transform(Origin);
   auto* Shot=World->SpawnActorDeferred<ACultSkillAttack>(ACultSkillAttack::StaticClass(),Transform,Shooter,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
   Shot->Direction=Shield->GetActorForwardVector()*(Ally?1:-1);
   Shot->Shape=Kind; Shot->Radius=40; Shot->Reach=3700; Shot->Speed=11000;
   Shot->Duration=1.f; Shot->Windup=0; Shot->ImpactPower=Power;
   Shot->FinishSpawning(Transform);
   Shot->Tick(0); Shot->Tick(.23f);
   const bool Survived=IsValid(Shot);
   if(Survived) Shot->Destroy();
   return Survived;
  };
  const float HitBefore=Tank->HitConfirmTime();
  const float CueBefore=Tank->BarrierCueTime();
  Test->TestTrue(TEXT("A friendly projectile crosses the veil"),Fire(Tank,true,ACultSkillAttack::EShape::Bolt,25));
  Test->TestEqual(TEXT("Allied fire does not spend integrity"),Shield->Durability(),75.f);
  Test->TestEqual(TEXT("Pass-through produces no barrier cue"),Tank->BarrierCueTime(),CueBefore);
  Test->TestFalse(TEXT("A hostile projectile stops at the veil"),Fire(Foe,false,ACultSkillAttack::EShape::Bolt,25));
  Test->TestEqual(TEXT("Hostile projectiles wear down the veil"),Shield->Durability(),50.f);
  Test->TestTrue(TEXT("A real interception gives the owner an intact guard cue"),
   Tank->BarrierCueTime()>0&&Tank->DefendingBarrier()&&!Tank->BarrierBroken());
  Fire(Foe,false,ACultSkillAttack::EShape::Beam,25);
  Test->TestEqual(TEXT("A hostile beam also stops and damages the veil"),Shield->Durability(),25.f);
  Fire(Foe,false,ACultSkillAttack::EShape::Bolt,25);
  Test->TestFalse(TEXT("The barrier breaks at zero durability"),IsValid(Shield));
  Test->TestTrue(TEXT("A break takes priority over rapid blocks"),Tank->BarrierBroken()&&Tank->BarrierCueTime()>0);
  Test->TestEqual(TEXT("Absorbing shots gives no damage marker"),Tank->HitConfirmTime(),HitBefore);
  Test->TestTrue(TEXT("The next enemy shot passes the destroyed veil"),Fire(Foe,false,ACultSkillAttack::EShape::Bolt,25));
  return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultChaosShieldTest,"CultUlhu.Menu.ChaosShield",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultChaosShieldTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultChaosShieldObservation(this)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultMatchObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test; bool Moba; int Phase=0; double Began=FPlatformTime::Seconds(),At=0; TWeakObjectPtr<ACultMatchDirector> Previous; float InitialCore=0; int InitialWaves=0; bool IntroShot=false,LiveShot=false,CombatSignalShot=false; TWeakObjectPtr<ACameraActor> Overview; TWeakObjectPtr<ACultUlhuPlayerPawn> SurgeVictim; float LiveDamageStart=0,LivePointStart[10]={}; float SurgeBefore=0; float RouteProgress[2][3]={}; int BranchCase=0,BranchLeg=0; bool TunnelScoreChecked=false; bool TerrainDone=false; TWeakObjectPtr<ACultMatchUnit> TerrainUnit;
public:
 FCultMatchObservation(FAutomationTestBase* T,bool B):Test(T),Moba(B) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Began>360) { Test->AddError(TEXT("Match verification timed out")); return true; }
  UWorld* W=nullptr; for(auto& C:GEngine->GetWorldContexts()) if(C.World()&&C.World()->IsGameWorld()) W=C.World();
  if(!W) return false;
  auto* GI=Cast<UCultUlhuGameInstance>(W->GetGameInstance());
  if(W->GetName().Contains(TEXT("L_MainMenu"))) {
   if(Phase==0) { GI->SelectedCharacterId=TEXT("cthulhu_avatar"); GI->OpenCharacterSelect(Moba?ECultPlayMode::Dotgoo:ECultPlayMode::Domination); Test->TestFalse(TEXT("Competitive menu refuses initial belief choices"),GI->SetInitialBeliefs({5,6,11})); GI->OpenBeliefSelect(); Phase=1; }
   return false;
  }
  auto* M=ACultMatchDirector::Find(W); if(!M||M->Fighters().Num()!=10) return false;
  auto* P=Cast<ACultUlhuPlayerPawn>(UGameplayStatics::GetPlayerPawn(W,0)); if(!P) return false;
  if(Phase==1) {
   Test->TestTrue(TEXT("Selected mode reaches its actual match director"),M->Mode()==(Moba?ECultPlayMode::Dotgoo:ECultPlayMode::Domination));
   Test->TestEqual(TEXT("Two complete teams are physically present"),M->Fighters().Num(),10);
   int Teams[2]={},Bots=0; for(const auto& F:M->Fighters()) { if(F.Pawn.IsValid()) { ++Teams[F.Team]; Bots+=F.Pawn->IsBot(); Test->TestEqual(TEXT("Each hero starts at its mode's health budget"),F.Pawn->GetMaxHealth(),CultMatchBalance::HeroHealth(M->Mode(),0.f)); } }
   Test->TestEqual(TEXT("Five allied heroes"),Teams[0],5); Test->TestEqual(TEXT("Five opposing heroes"),Teams[1],5); Test->TestEqual(TEXT("Nine bots including same-faction allies"),Bots,9);
   Test->TestTrue(TEXT("Canonical character height survives mode entry"),FMath::IsNearlyEqual(P->GetActorScale3D().Z,30.f/1.8f));
   Test->TestTrue(TEXT("Player is grounded, never dropped from a huge height"),FMath::Abs(P->FeetLocation().Z)<10);
   Test->TestNull(TEXT("Free-roam procedural landscape does not overwrite the arena"),ACultLivingLandscape::Find(W));
   for(TActorIterator<AActor> It(W);It;++It) if(It->ActorHasTag(TEXT("CultLegacyGeometry"))) Test->TestFalse(TEXT("Hidden authored terrain cannot collide with the replacement arena"),It->GetActorEnableCollision());
   Test->TestNotNull(TEXT("Canonical ability services remain available"),ACultWorldDirector::Find(W));
   Test->TestEqual(TEXT("Competitive entry carries no initial beliefs"),GI->InitialBeliefs().Num(),0);
   TArray<UUserWidget*> Pickers; UWidgetBlueprintLibrary::GetAllWidgetsOfClass(W,Pickers,UCultBeliefSelectWidget::StaticClass(),true); Test->TestEqual(TEXT("Competitive character selection skips the belief picker"),Pickers.Num(),0);
   float Before=P->GetHealth(); P->ReceiveDamage(50); Test->TestEqual(TEXT("Preparation period is protected"),P->GetHealth(),Before);
   Phase=2; return false;
  }
  if(Phase==2) {
   if(M->Warmup()>0||M->Elapsed()<1) return false;
   if(!IntroShot) { FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots")/(Moba?TEXT("MobaHUD.png"):TEXT("DominationHUD.png"))),true,false); IntroShot=true; return false; }
   if(Moba&&!TerrainDone) {
    FCultMatchTestAccess::VerifyMobaTerrain(Test,M);
    P->RelocateMatch(FCultMobaJungle::Entry(2,false)); At=W->GetTimeSeconds(); Phase=10; return false;
   }
   if(!Moba) FCultMatchTestAccess::VerifyRallies(Test,M,P);
   FCultMatchTestAccess::VerifyOwnerControl(Test,P);
   FCultMatchTestAccess::VerifyCombatPackets(Test,P);
   FCultMatchTestAccess::HoldCombatInputs(P);
   float PausedTime=M->Elapsed(); M->TogglePause();
   Test->TestTrue(TEXT("Menu clears combat edges and the pending cast"),FCultMatchTestAccess::CombatInputsClear(P));
   Test->TestFalse(TEXT("Competitive Escape menu never pauses the world"),UGameplayStatics::IsGamePaused(W)); M->Tick(1); Test->TestTrue(TEXT("Match advances behind the local menu"),M->Elapsed()>PausedTime); M->TogglePause(); Test->TestFalse(TEXT("Resume unpauses the game"),UGameplayStatics::IsGamePaused(W));
   Test->TestTrue(TEXT("Spawn view faces the battlefield rather than the back of its temple"),FMath::Abs(FMath::FindDeltaAngleDegrees(W->GetFirstPlayerController()->GetControlRotation().Yaw,0.f))<2);
   auto* Doctrines=ACultWorldDirector::Find(W);
   Test->TestFalse(TEXT("Competitive belief changes are refused by the game service"),Doctrines->RequestBelief(0,5));
   Doctrines->Tick(120.1f); for(int F=0;F<2;++F) { Test->TestEqual(TEXT("Both teams have no active beliefs"),int(Doctrines->Beliefs(F).active().size()),0); Test->TestEqual(TEXT("No exertion combat multiplier leaks into a match"),Doctrines->CombatMultiplier(F),1.f); }
   if(auto* HUD=Cast<ACultPlayHUD>(W->GetFirstPlayerController()->GetHUD())) { P->ToggleFaith(); Test->TestFalse(TEXT("B cannot open beliefs in either competitive mode"),HUD->FaithVisible()); }
   FCultMatchTestAccess::Unshield(M); FCultMatchTestAccess::Park(M);
   FCultMatchTestAccess::VerifyHealing(Test,M,P);
   if(!Moba) {
    FCultMatchTestAccess::VerifyDominationLayout(Test,M);
    const float InitialSealTime=M->Fighter(P)->PointSeconds;
    P->RelocateMatch(FVector(5100,3600,0)); float CornerScore=M->Score(0); M->Tick(1);
    Test->TestTrue(TEXT("Standing in the expanded rectangle corner awards actual score"),FMath::IsNearlyEqual(M->Score(0)-CornerScore,1.f,.02f));
    P->RelocateMatch(FVector(0,3800,0)); CornerScore=M->Score(0); M->Tick(1);
    Test->TestEqual(TEXT("Standing outside the painted edge does not bank score"),M->Score(0),CornerScore);
    P->RelocateMatch(FVector::ZeroVector); float Before=M->Score(0); M->Tick(1);
    Test->TestTrue(TEXT("Actual player presence earns one hold point per second"),FMath::IsNearlyEqual(M->Score(0)-Before,1.f,.02f));
    Test->TestTrue(TEXT("An uncontested holder receives the control announcement"),M->Announcement().Contains(TEXT("controls the seal")));
    P->RelocateMatch(M->CapturePlatformTop()); Before=M->Score(0); M->Tick(1);
    Test->TestTrue(TEXT("Standing on the upper altar awards the same hold score"),FMath::IsNearlyEqual(M->Score(0)-Before,1.f,.02f));
    auto* Enemy=M->Fighters()[5].Pawn.Get(); Enemy->RelocateMatch(FVector(1000,0,0)); M->Tick(.05f);
    Test->TestTrue(TEXT("An enemy on the ground contests a hero on the altar"),M->Contested());
    Test->TestTrue(TEXT("Human time counts corner, floor, altar and contest but excludes the outside tick"),
     FMath::IsNearlyEqual(M->Fighter(P)->PointSeconds-InitialSealTime,3.05f,.01f));
    Test->TestFalse(TEXT("Contesting the seal immediately clears a stale scoring announcement"),M->Announcement().Contains(TEXT("controls the seal")));
    Before=M->Score(0); M->Tick(.05f); Test->TestEqual(TEXT("Contested points stop scoring"),M->Score(0),Before);
    FCultMatchTestAccess::Unshield(M); int Deaths=M->Fighters()[5].Deaths;
    FCultMatchTestAccess::HoldCombatInputs(Enemy);
    const FString ObjectiveNotice=M->Announcement();
    ACultSkillAttack::Hurt(Enemy,1000,P,Enemy->GetActorLocation());
    Test->TestEqual(TEXT("A physical hero elimination preserves the current objective announcement"),M->Announcement(),ObjectiveNotice);
    Test->TestTrue(TEXT("A physical hero elimination instead enters the separate event feed"),!M->Eliminations().IsEmpty()&&M->Eliminations().Last().Victim==M->Fighters()[5].Name&&M->Eliminations().Last().Local);
    Test->TestTrue(TEXT("A real hero kill scores exactly five points"),FMath::IsNearlyEqual(M->Score(0)-Before,5.f));
    Test->TestEqual(TEXT("Death is recorded once"),M->Fighters()[5].Deaths,Deaths+1);
    Test->TestTrue(TEXT("Defeated hero enters a timed respawn rather than reforming immediately"),M->RespawnFor(Enemy)>0&&Enemy->MatchDead());
    Test->TestTrue(TEXT("Death clears held combat inputs and previews"),FCultMatchTestAccess::CombatInputsClear(Enemy));
    Enemy->RoutePlayerInput(ECultPlayerInput::Primary,true);
    Enemy->RoutePlayerInput(ECultPlayerInput::R,true);
    Test->TestTrue(TEXT("Respawn presses cannot latch the next life"),FCultMatchTestAccess::CombatInputsClear(Enemy));
    ACultSkillAttack::Hurt(Enemy,1000,P,Enemy->GetActorLocation()); Test->TestEqual(TEXT("Dead targets cannot award repeated kills"),M->Fighters()[5].Deaths,Deaths+1);
    M->Tick(5.1f); Test->TestTrue(TEXT("The same hero returns alive at its team temple"),Enemy->GetHealth()>0&&!Enemy->MatchDead()&&FVector::Dist2D(Enemy->FeetLocation(),M->Base(1))<6500);
    FCultMatchTestAccess::HoldBots(M,true); FCultMatchTestAccess::Park(M); P->RelocateMatch(FVector::ZeroVector); for(TActorIterator<ACultSkillAttack> It(W);It;++It) It->Destroy();
    SurgeVictim=M->Fighters()[6].Pawn; SurgeVictim->RelocateMatch(P->FeetLocation()+FVector(1200,0,0)); FCultMatchTestAccess::Unshield(M); SurgeBefore=SurgeVictim->GetHealth();
    auto* PC=W->GetFirstPlayerController();
    auto* Camera=P->FindComponentByClass<UCameraComponent>();
    const FVector Ground(2200,-2600,0);
    SurgeVictim->RelocateMatch(Ground);
    const auto Look=(Ground-Camera->GetComponentLocation()).Rotation();
    PC->SetControlRotation(Look); Camera->SetWorldRotation(Look);
    const FVector Aimed=P->CameraAim().ImpactPoint;
    FCultMatchTestAccess::ReadySurge(P); P->AbilityR(); Test->TestEqual(TEXT("The Domination summon surge does not hit instantly"),SurgeVictim->GetHealth(),SurgeBefore);
    bool Disk=false; for(TActorIterator<ACultSkillAttack> It(W);It;++It)
     if(It->GetOwner()==P&&It->Shape==ACultSkillAttack::EShape::GroundDisk&&It->IsWindingUp())
      Disk|=It->GetActorLocation().Equals(Aimed,5);
    Test->TestTrue(TEXT("A canonical summon kit becomes an aimed delayed attack in Domination"),Disk);
    Phase=7; At=W->GetTimeSeconds(); return false;
   } else {
    Test->TestEqual(TEXT("Six towers per team"),M->TowersAlive(0),6); Test->TestEqual(TEXT("Six enemy towers"),M->TowersAlive(1),6); Test->TestEqual(TEXT("Original Great Old One HP"),M->CoreHealth(1),1500.f);
    Test->TestFalse(TEXT("Level one cannot use its ultimate"),M->AbilityAvailable(P,2));
    Test->TestTrue(TEXT("First Q choice is available"),M->AbilityAvailable(P,0,true)); Test->TestFalse(TEXT("Second ability waits for level three"),M->AbilityAvailable(P,1));
    M->GrantXP(0,100); Test->TestTrue(TEXT("Source level three unlocks the second ability"),M->AbilityAvailable(P,1)); M->GrantXP(0,150); Test->TestTrue(TEXT("Source level six unlocks R"),M->AbilityAvailable(P,2));
    auto Cores=FCultMatchTestAccess::Units(M,1,4); Test->TestEqual(TEXT("One actual enemy god actor"),Cores.Num(),1); if(Cores.Num()) { float HP=Cores[0]->Health; Cores[0]->Hurt(400,P); Test->TestEqual(TEXT("Backdoor damage is rejected before a lane opens"),Cores[0]->Health,HP); }
    auto Lane=FCultMatchTestAccess::Units(M,1,3,1); if(Lane.Num()==2) {
     auto* Inner=M->UnitProtected(Lane[0])?Lane[0]:Lane[1]; auto* Outer=Inner==Lane[0]?Lane[1]:Lane[0];
     float Hp=Inner->Health; Inner->Hurt(100,P); Test->TestEqual(TEXT("Inner ward is protected by its actual outer tower"),Inner->Health,Hp);
     const int BeforeXP=M->Fighter(P)->XP, AllyXP=M->Fighters()[1].XP;
     Outer->Hurt(10000,P);
     Test->TestFalse(TEXT("Outer tower destruction exposes that lane's inner ward"),M->UnitProtected(Inner));
     Test->TestEqual(TEXT("Destroying a ward awards the tuned last-hit XP"),M->Fighter(P)->XP-BeforeXP,CultMatchBalance::WardLastHitXP);
     Test->TestEqual(TEXT("A ward also rewards allies"),M->Fighters()[1].XP-AllyXP,CultMatchBalance::WardTeamXP);
    }
    auto Wave=FCultMatchTestAccess::Units(M,0,0); Test->TestTrue(TEXT("The first physical wave has marching melee units"),Wave.Num()>=3);
    if(Wave.Num()) { Test->TestNotNull(TEXT("Wave melee uses the retained authored cultist rig"),Wave[0]->FindComponentByClass<UPoseableMeshComponent>()); float Hp=Wave[0]->Health; Wave[0]->Hurt(60,P); Test->TestEqual(TEXT("Allied waves cannot be killed by friendly attacks"),Wave[0]->Health,Hp); }
    M->StartRecall(P); Test->TestTrue(TEXT("Recall starts from its real player command"),M->Fighter(P)->Recall>0); M->OnAction(P); Test->TestEqual(TEXT("An attack cancels recall"),M->Fighter(P)->Recall,0.f);
    M->StartRecall(P); P->RelocateMatch(P->FeetLocation()+FVector(500,0,0)); M->Tick(.02f); Test->TestEqual(TEXT("Movement cancels recall"),M->Fighter(P)->Recall,0.f);
    P->RelocateMatch(M->Base(0)+FVector(2600,0,0)); M->GrantXP(0,200); M->Interact(P); Test->TestTrue(TEXT("Eligible temple interaction starts artifact invocation"),M->Fighter(P)->Invoke>0);
    const auto DuelPoint=FCultMobaRoute::Point(0,2,.5f); M->Fighters()[2].Pawn->RelocateMatch(DuelPoint+FVector(-900,0,0)); M->Fighters()[7].Pawn->RelocateMatch(DuelPoint+FVector(900,0,0));
    InitialWaves=0; for(TActorIterator<ACultMatchUnit> It(W);It;++It) if(!It->IsStructure()) ++InitialWaves;
    Test->TestTrue(TEXT("Initial waves populate both teams and all lanes"),InitialWaves>=24);
    At=FPlatformTime::Seconds(); Phase=3; return false;
   }
   At=FPlatformTime::Seconds(); Phase=4; return false;
  }
  if(Phase==7) {
   if(W->GetTimeSeconds()-At<1.f) return false;
   Test->AddInfo(FString::Printf(TEXT("Committed surge after %.2f game seconds: %.1f -> %.1f HP"),W->GetTimeSeconds()-At,SurgeBefore,SurgeVictim.IsValid()?SurgeVictim->GetHealth():-1.f));
   const float ExpectedSurgeDamage=CultMatchBalance::CompetitiveBaseHealth*.16f*M->DamageMultiplier(P);
   Test->TestTrue(TEXT("A tall hero entering the committed surge takes the delayed hit at the competitive hero cap"),
    SurgeVictim.IsValid()&&FMath::IsNearlyEqual(SurgeBefore-SurgeVictim->GetHealth(),ExpectedSurgeDamage,.25f));
   FCultMatchTestAccess::StartRampWalk(M); At=W->GetTimeSeconds(); Phase=9; return false;
  }
  if(Phase==9) {
   auto* Walker=M->Fighters()[1].Pawn.Get(); Walker->MoveMatchToward(FVector(10500,12500,6000),.016f);
   if(Walker->FeetLocation().Z>5800&&FVector::Dist2D(Walker->FeetLocation(),FVector(10500,12500,6000))<1400) {
    Test->TestTrue(TEXT("A real hero walks the full ramp onto the battlement without fixed-height teleports"),true);
    Test->AddInfo(FString::Printf(TEXT("Ramp arrival feet: %s"),*Walker->FeetLocation().ToCompactString()));
   } else if(W->GetTimeSeconds()-At<15) return false;
   else { Test->AddError(FString::Printf(TEXT("Ramp walk failed at %s"),*Walker->FeetLocation().ToCompactString())); }
   // Use the full-height player, exercising the player's terrain safety check.
   P->RelocateMatch(FVector(0,-24700,0)); W->GetFirstPlayerController()->SetControlRotation(FRotator(-8,90,0)); At=W->GetTimeSeconds(); Phase=12; return false;
  }
  if(Phase>=12&&Phase<=14) {
   const FVector Goal=Phase==12?FVector(0,-13000,-5000):Phase==13?FVector(0,13000,-5000):FVector(0,24700,0);
   P->MoveMatchToward(Goal,.016f);
   if(Phase==13&&!TunnelScoreChecked&&FMath::Abs(P->FeetLocation().Y)<500) {
    const float Score=M->Score(0); M->Tick(.5f);
    Test->TestEqual(TEXT("Standing directly beneath the seal cannot bank capture score"),M->Score(0),Score);
    Test->TestTrue(TEXT("Player remains below the seal through boundary recovery"),P->FeetLocation().Z<-4500);
    FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/DominationCatacomb.png")),true,false);
    TunnelScoreChecked=true;
   }
   if(FVector::Dist2D(P->FeetLocation(),Goal)<450&&FMath::Abs(P->FeetLocation().Z-Goal.Z)<100) {
    Test->AddInfo(FString::Printf(TEXT("Full-height tunnel traversal phase %d feet %s"),Phase,*P->FeetLocation().ToCompactString()));
    if(Phase==12) {
     const float Score=M->Score(0); M->Tick(.5f); Test->TestEqual(TEXT("Below-ground movement survives the match safety check"),P->FeetLocation().Z<-4500,true);
     Test->TestEqual(TEXT("Underground traversal earns no capture points"),M->Score(0),Score);
    }
    if(Phase<14) { ++Phase; At=W->GetTimeSeconds(); return false; }
    Test->TestTrue(TEXT("Full-size player walks into, through and out of the catacomb"),true);
    Test->TestTrue(TEXT("Actual traversal crossed directly beneath the objective"),TunnelScoreChecked);
   } else if(W->GetTimeSeconds()-At<30) return false;
   else Test->AddError(FString::Printf(TEXT("Tunnel traversal phase %d failed at %s"),Phase,*P->FeetLocation().ToCompactString()));
   P->RelocateMatch(FVector(0,-12500,-5000)); At=W->GetTimeSeconds(); Phase=15; return false;
  }
  if(Phase==15) {
   const int Side=BranchCase<2?-1:1,End=BranchCase%2?-1:1;
   const FVector Goal(BranchLeg?0:End*15000,Side*FCultDominationRoute::BranchY,BranchLeg?-5000:0);
   P->MoveMatchToward(Goal,.016f);
   if(FVector::Dist2D(P->FeetLocation(),Goal)<350&&FMath::Abs(P->FeetLocation().Z-Goal.Z)<100) {
    Test->AddInfo(FString::Printf(TEXT("Crypt branch %d %s feet %s"),BranchCase,BranchLeg?TEXT("descent"):TEXT("ascent"),*P->FeetLocation().ToCompactString()));
    if(!BranchLeg) {
     if(BranchCase==0) {
      W->GetFirstPlayerController()->SetControlRotation(FRotator(-8,180,0));
      FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/DominationCryptPortal.png")),true,false);
     }
     BranchLeg=1; At=W->GetTimeSeconds(); return false; }
    if(++BranchCase<4) { BranchLeg=0; P->RelocateMatch(FVector(0,BranchCase<2?-12500:12500,-5000)); At=W->GetTimeSeconds(); return false; }
    Test->TestTrue(TEXT("All four keep exits support actual full-height walking in both directions"),true);
   } else if(W->GetTimeSeconds()-At<25) return false;
   else Test->AddError(FString::Printf(TEXT("Crypt branch %d leg %d failed at %s"),BranchCase,BranchLeg,*P->FeetLocation().ToCompactString()));
   FCultMatchTestAccess::Park(M);
   for(int I=0;I<M->Fighters().Num();++I) { LiveDamageStart+=M->Fighters()[I].DamageTaken; LivePointStart[I]=M->Fighters()[I].PointSeconds; }
   FCultMatchTestAccess::HoldBots(M,false); P->RelocateMatch(M->Base(0)+FVector(2600,0,0)); At=W->GetTimeSeconds(); Phase=8; return false;
  }
  if(Phase==8) {
   if(W->GetTimeSeconds()-At>12&&!LiveShot) {
    auto* Camera=W->SpawnActor<ACameraActor>(FVector(-34000,-35000,43000),FRotator::ZeroRotator); Camera->SetActorRotation((FVector(0,0,2000)-Camera->GetActorLocation()).Rotation()); Overview=Camera; W->GetFirstPlayerController()->SetViewTarget(Camera);
    FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/DominationLive.png")),true,false); LiveShot=true; return false;
   }
   if(W->GetTimeSeconds()-At>25&&!CombatSignalShot&&Overview.IsValid()) {
    for(TActorIterator<ACultSkillAttack> It(W);It;++It) if(It->IsWindingUp()&&Cast<ACultUlhuPlayerPawn>(It->GetOwner())&&FVector::Dist2D(It->GetActorLocation(),M->Objective())<9000) {
     const FVector Focus=It->GetActorLocation(); auto* Camera=Overview.Get(); Camera->SetActorLocation(Focus+FVector(-5500,-6500,6500));
     Camera->SetActorRotation((Focus+FVector(0,0,1000)-Camera->GetActorLocation()).Rotation());
     FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/DominationCombatSignals.png")),true,false); CombatSignalShot=true; break;
    }
   }
   if(W->GetTimeSeconds()-At<65) return false;
   for(const auto& F:M->Fighters()) if(F.Pawn.IsValid()) Test->AddInfo(FCultMatchTestAccess::Describe(F.Pawn.Get()));
   if(Overview.IsValid()) { W->GetFirstPlayerController()->SetViewTarget(P); Overview->Destroy(); }
   int Underground[2]={},Flankers[2]={}; for(const auto& F:M->Fighters()) { Underground[F.Team]+=F.DomTunnelVisited; Flankers[F.Team]+=F.DomFlankCompleted; }
   for(int I:{4,9}) { const auto& F=M->Fighters()[I]; Test->AddInfo(FString::Printf(TEXT("Flanker team%d underground%d completed%d step%d/%d escape%d pointSeconds%.1f"),F.Team,F.DomTunnelVisited,F.DomFlankCompleted,F.DomPathIndex,F.DomPath.Num(),F.DomEscape,F.PointSeconds)); }
   Test->TestTrue(TEXT("Both teams independently use the underground connections"),Underground[0]>0&&Underground[1]>0);
   Test->TestTrue(TEXT("Both teams complete their physical flank routes and rejoin the seal fight"),Flankers[0]>0&&Flankers[1]>0);
   int Capturers[2]={}; float Damage=-LiveDamageStart; for(int I=0;I<M->Fighters().Num();++I) { const auto& F=M->Fighters()[I]; if(F.PointSeconds-LivePointStart[I]>1) ++Capturers[F.Team]; Damage+=F.DamageTaken; }
   Test->TestTrue(TEXT("Allied bots independently reach and hold the actual seal"),Capturers[0]>0);
   Test->TestTrue(TEXT("Enemy bots independently reach and contest the actual seal"),Capturers[1]>0);
   Test->TestTrue(TEXT("Independent bot play deals new physical damage beyond every scripted fixture"),Damage>0);
   Test->AddInfo(FString::Printf(TEXT("Objective bots: %d allied and %d enemy seal participants; %.1f real damage"),Capturers[0],Capturers[1],Damage));
    FCultMatchTestAccess::ToMatchPoint(M); M->Tick(.02f);
    Test->TestTrue(TEXT("Target score finishes the match"),M->IsOver()&&M->Winner()==0);
    Test->TestFalse(TEXT("Results stop hero simulation while leaving rematch input available"),P->IsActorTickEnabled());
    float Time=M->Elapsed(),Score=M->Score(0); M->Tick(5); Test->TestEqual(TEXT("Finished match freezes its clock"),M->Elapsed(),Time); Test->TestEqual(TEXT("Finished match freezes its score"),M->Score(0),Score);
   Phase=4; At=FPlatformTime::Seconds(); return false;
  }
  if(Phase==10) {
   const auto Goal=FCultMobaJungle::Ground(2); P->MoveMatchToward(Goal,.016f);
   if(FVector::Dist2D(P->FeetLocation(),Goal)<450&&P->FeetLocation().Z>3400) {
    Test->AddInfo(FString::Printf(TEXT("Jungle ramp arrival feet %s"),*P->FeetLocation().ToCompactString()));
    Test->TestTrue(TEXT("The full-size player walks a real jungle ramp onto the higher plateau"),true);
    FCultMatchTestAccess::VerifyRelicHeight(Test,M,P); TerrainUnit=FCultMatchTestAccess::TerrainReturn(M,P); Test->TestEqual(TEXT("A miss on elevated jungle ground preserves half the minion's remaining life"),TerrainUnit->Health,40.f);
    Test->TestTrue(TEXT("Elevated miss actually lands on the plateau"),TerrainUnit->GetActorLocation().Z>3500);
    P->RelocateMatch(M->Base(0)+FVector(2600,0,0)); At=W->GetTimeSeconds(); Phase=11; return false;
   }
   if(W->GetTimeSeconds()-At<12) return false;
   Test->AddError(FString::Printf(TEXT("Jungle ramp traversal failed at %s"),*P->FeetLocation().ToCompactString())); TerrainDone=true; Phase=2; return false;
  }
  if(Phase==11) {
   if(TerrainUnit.IsValid()&&!TerrainUnit->RejoiningLane&&FCultMobaRoute::Project(1,2,TerrainUnit->GetActorLocation()).Distance<500&&TerrainUnit->GetActorLocation().Z<400) {
    Test->TestTrue(TEXT("A thrown minion physically descends the jungle ramp and rejoins its original curved lane"),true);
   } else if(W->GetTimeSeconds()-At<22) return false;
   else Test->AddError(FString::Printf(TEXT("Elevated minion return failed at %s"),TerrainUnit.IsValid()?*TerrainUnit->GetActorLocation().ToCompactString():TEXT("destroyed")));
   if(TerrainUnit.IsValid()) TerrainUnit->Destroy(); TerrainDone=true; Phase=2; return false;
  }
  if(Phase==3) {
   for(TActorIterator<ACultMatchUnit> It(W);It;++It) if(!It->IsStructure()&&!It->IsInTransit()) {
    const auto OnLane=FCultMobaRoute::Project(It->Team,It->Lane,It->GetActorLocation());
    if(OnLane.Distance<1000) RouteProgress[It->Team][It->Lane]=FMath::Max(RouteProgress[It->Team][It->Lane],OnLane.Progress);
   }
   if(M->Elapsed()>45&&!LiveShot) {
    auto* Camera=W->SpawnActor<ACameraActor>(FVector(0,-28000,36000),FRotator(-55,90,0)); Camera->SetActorRotation((FVector::ZeroVector-Camera->GetActorLocation()).Rotation()); Overview=Camera; W->GetFirstPlayerController()->SetViewTarget(Camera);
    FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots/MobaLive.png")),true,false); LiveShot=true; return false;
   }
   if(M->Elapsed()<70) return false;
   if(Overview.IsValid()) { W->GetFirstPlayerController()->SetViewTarget(P); Overview->Destroy(); }
   Test->TestTrue(TEXT("An uninterrupted temple invocation actually grants an artifact"),M->Fighter(P)->RelicMult>1.f);
   float Damage=0; for(const auto& F:M->Fighters()) Damage+=F.DamageTaken;
   Test->TestTrue(TEXT("Actual bot attacks inflict physical damage on other heroes"),Damage>0);
   Test->AddInfo(FString::Printf(TEXT("Real hero damage during MOBA observation: %.1f"),Damage));
   Test->TestTrue(TEXT("Real match clock advances and the second wave arrives"),M->Elapsed()>30);
   int Routed=0; for(const auto& F:M->Fighters()) if(F.Pawn.IsValid()&&F.Pawn->IsBot()&&F.LaneEntered) ++Routed;
   for(const auto& F:M->Fighters()) if(F.Pawn.IsValid()&&F.Pawn->IsBot()&&!F.LaneEntered) Test->AddInfo(FString::Printf(TEXT("Route pending: %s team %d lane %d step %d at %s"),*F.Name,F.Team,F.Lane,F.RouteStep,*F.Pawn->FeetLocation().ToCompactString()));
   Test->TestTrue(TEXT("Every bot follows its assigned lane entrance"),Routed==9); Test->AddInfo(FString::Printf(TEXT("Assigned-lane entries observed: %d / 9 bots"),Routed));
   for(int Team=0;Team<2;++Team) for(int Lane=0;Lane<3;++Lane) {
    Test->TestTrue(TEXT("Each team physically advances a wave along every assigned curved route"),RouteProgress[Team][Lane]>.22f);
    Test->AddInfo(FString::Printf(TEXT("Team %d lane %d observed route progress %.3f"),Team,Lane,RouteProgress[Team][Lane]));
   }
   int Fighting=0; for(const auto& F:M->Fighters()) Fighting+=F.Kills+F.Deaths;
   int Advanced=0; for(TActorIterator<ACultMatchUnit> It(W);It;++It) if(!It->IsStructure()&&FMath::Abs(It->GetActorLocation().X)<18000) ++Advanced;
   Test->TestTrue(TEXT("Lane units physically advance into contested territory"),Advanced>0);
   int Animated=0;
   for(TActorIterator<ACultMatchUnit> It(W);It;++It) if(!It->IsStructure()) if(auto* Pose=It->FindComponentByClass<UPoseableMeshComponent>()) if(auto* Mesh=Cast<USkeletalMesh>(Pose->GetSkinnedAsset())) {
    const auto& Rest=Mesh->GetRefSkeleton().GetRefBonePose();
    for(int I=0;I<FMath::Min(Rest.Num(),Pose->BoneSpaceTransforms.Num());++I) if(!Rest[I].Equals(Pose->BoneSpaceTransforms[I],.001f)) { ++Animated; break; }
   }
   Test->TestTrue(TEXT("Retained wave character rigs actually animate"),Animated>0);
   Test->AddInfo(FString::Printf(TEXT("Animated authored lane rigs: %d"),Animated));
   Test->AddInfo(FString::Printf(TEXT("Live MOBA: %d advanced minions, %d combined hero kills/deaths after %.1fs"),Advanced,Fighting,M->Elapsed()));
   auto Lane=FCultMatchTestAccess::Units(M,1,3,1); for(auto* U:Lane) if(U->Health>0) U->Hurt(10000,P);
   Test->TestFalse(TEXT("Clearing only one lane leaves the enemy god protected"),M->CoreOpen(1));
   auto Nexus=FCultMatchTestAccess::Units(M,1,5); Test->TestEqual(TEXT("One physical enemy nexus ward"),Nexus.Num(),1);
   if(Nexus.Num()) { float Hp=Nexus[0]->Health; Nexus[0]->Hurt(10000,P); Test->TestEqual(TEXT("Nexus rejects backdoor damage while other lanes survive"),Nexus[0]->Health,Hp); }
   for(int L:{0,2}) { auto Wards=FCultMatchTestAccess::Units(M,1,3,L); for(int Pass=0;Pass<2;++Pass) for(auto* U:Wards) if(U->Health>0&&!M->UnitProtected(U)) U->Hurt(10000,P); }
   Test->TestTrue(TEXT("All six lane wards are destroyed"),M->LaneWardsCleared(1));
   Test->TestFalse(TEXT("God remains protected behind its nexus ward"),M->CoreOpen(1));
   if(Nexus.Num()) { Test->TestFalse(TEXT("Clearing all lanes exposes the nexus ward"),M->UnitProtected(Nexus[0])); Nexus[0]->Hurt(10000,P); }
   Test->TestTrue(TEXT("Destroying the exposed nexus ward finally exposes the god"),M->CoreOpen(1));
   auto Cores=FCultMatchTestAccess::Units(M,1,4); if(Cores.Num()) Cores[0]->Hurt(10000,P);
   Test->TestTrue(TEXT("Destroying the actual exposed god produces victory"),M->IsOver()&&M->Winner()==0);
   Phase=4; At=FPlatformTime::Seconds(); return false;
  }
  if(Phase==4) {
   if(FPlatformTime::Seconds()-At<.3) return false;
   FScreenshotRequest::RequestScreenshot(FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Screenshots")/(Moba?TEXT("MobaVictory.png"):TEXT("DominationVictory.png"))),true,false);
   Previous=M; At=FPlatformTime::Seconds(); Phase=5; return false;
  }
  if(Phase==5) { if(FPlatformTime::Seconds()-At<.3) return false; M->Rematch(); Phase=6; return false; }
  if(Phase==6) { if(M==Previous.Get()||M->Fighters().Num()!=10) return false; Test->TestFalse(TEXT("Rematch creates a fresh unfinished round"),M->IsOver()); Test->TestEqual(TEXT("Rematch resets elapsed time"),M->Elapsed(),0.f); Test->TestFalse(TEXT("Rematch restores mouse look instead of leaving the result cursor"),W->GetFirstPlayerController()->bShowMouseCursor); Test->TestEqual(TEXT("Rematch retains the selected mode"),M->Mode(),Moba?ECultPlayMode::Dotgoo:ECultPlayMode::Domination); return true; }
  return false;
 }
};
class FCultMobaClearanceObservation:public IAutomationLatentCommand {
 FAutomationTestBase* T; bool Started=false; double At=FPlatformTime::Seconds();
public:
 explicit FCultMobaClearanceObservation(FAutomationTestBase* In):T(In) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-At>45) { T->AddError(TEXT("MOBA clearance setup timed out")); return true; }
  UWorld* W=nullptr; for(auto& C:GEngine->GetWorldContexts()) if(C.World()&&C.World()->IsGameWorld()) W=C.World(); if(!W) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) {
   if(!Started) { Started=true; auto* GI=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); GI->SelectedCharacterId=TEXT("cthulhu_avatar"); GI->OpenCharacterSelect(ECultPlayMode::Dotgoo); GI->OpenBeliefSelect(); } return false;
  }
  auto* M=ACultMatchDirector::Find(W); if(!M||M->Fighters().Num()!=10) return false;
  FCultMatchTestAccess::VerifyMobaTerrain(T,M); return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultMobaClearanceTest,"CultUlhu.Menu.MobaLaneClearance",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultMobaClearanceTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultMobaClearanceObservation(this)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultMobaJungleReturnsObservation:public IAutomationLatentCommand {
 FAutomationTestBase* T; int Phase=0,Completed=0; double Start=FPlatformTime::Seconds(); float At=0;
 TArray<TWeakObjectPtr<ACultMatchUnit>> Returning;
public:
 explicit FCultMobaJungleReturnsObservation(FAutomationTestBase* In):T(In) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Start>100) { T->AddError(TEXT("Jungle return verification timed out")); return true; }
  UWorld* W=nullptr; for(auto& C:GEngine->GetWorldContexts()) if(C.World()&&C.World()->IsGameWorld()) W=C.World(); if(!W) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) {
   if(Phase==0) { Phase=1; auto* GI=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); GI->SelectedCharacterId=TEXT("cthulhu_avatar"); GI->OpenCharacterSelect(ECultPlayMode::Dotgoo); GI->OpenBeliefSelect(); } return false;
  }
  auto* M=ACultMatchDirector::Find(W); if(!M||M->Warmup()>0||M->Fighters().Num()!=10) return false;
  if(Phase==1) {
   FCultMatchTestAccess::IsolateJungleReturns(M); auto* P=M->Fighters()[0].Pawn.Get();
   for(int Camp=0;Camp<4;++Camp) for(int Lane=0;Lane<3;++Lane) Returning.Add(FCultMatchTestAccess::TerrainReturn(M,P,Camp,Lane));
   At=W->GetTimeSeconds(); Phase=2; return false;
  }
  for(int I=Returning.Num()-1;I>=0;--I) {
   auto* U=Returning[I].Get(); if(!U) { T->AddError(TEXT("A return fixture was destroyed before rejoining its lane")); Returning.RemoveAt(I); continue; }
   if(!U->RejoiningLane&&FCultMobaRoute::Project(U->Team,U->Lane,U->GetActorLocation()).Distance<500&&U->GetActorLocation().Z<400) {
    T->TestEqual(TEXT("Travel does not heal or consume the surviving thrown minion"),U->Health,40.f); ++Completed; U->Destroy(); Returning.RemoveAt(I);
   }
  }
  if(Returning.Num()>0&&W->GetTimeSeconds()-At<65) return false;
  for(auto& Weak:Returning) if(auto* U=Weak.Get()) T->AddError(FString::Printf(TEXT("Lane %d jungle return stuck at %s toward %s (%d path points left)"),U->Lane,*U->GetActorLocation().ToCompactString(),*U->RejoinPoint.ToCompactString(),U->RejoinPath.Num()));
  T->TestEqual(TEXT("All four plateaus return minions to all three original lanes by physical travel"),Completed,12);
  T->AddInfo(FString::Printf(TEXT("Verified jungle-to-lane returns: %d / 12"),Completed)); return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultMobaJungleReturnsTest,"CultUlhu.Menu.MobaJungleReturns",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultMobaJungleReturnsTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultMobaJungleReturnsObservation(this)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultSummonCreditObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test; ECultPlayMode Mode; bool Cannon,Entered=false; double Started=FPlatformTime::Seconds();
public:
 FCultSummonCreditObservation(FAutomationTestBase* In,ECultPlayMode Choice,bool CheckCannon=false):Test(In),Mode(Choice),Cannon(CheckCannon) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Started>90) { Test->AddError(TEXT("Summon credit verification timed out")); return true; }
  auto* W=GEditor->PlayWorld.Get(); if(!W||W->bIsTearingDown) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) { if(!Entered) { auto* GI=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); GI->SelectedCharacterId=TEXT("shub_niggurath"); GI->OpenCharacterSelect(Mode); GI->OpenBeliefSelect(); Entered=true; } return false; }
  auto* M=ACultMatchDirector::Find(W); auto* P=Cast<ACultUlhuPlayerPawn>(UGameplayStatics::GetPlayerPawn(W,0)); if(!M||!P||W->GetTimeSeconds()<.5f) return false;
  UGameplayStatics::SetGamePaused(W,true);
  if(Cannon) FCultMatchTestAccess::VerifySporeCannon(Test,M,P);
  else FCultMatchTestAccess::VerifySummonCredit(Test,M,P);
  UGameplayStatics::SetGamePaused(W,false); return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultMobaSummonCreditTest,"CultUlhu.Menu.SummonCombatCredit.Moba",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultMobaSummonCreditTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultSummonCreditObservation(this,ECultPlayMode::Dotgoo)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultDomSummonCreditTest,"CultUlhu.Menu.SummonCombatCredit.Domination",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultDomSummonCreditTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultSummonCreditObservation(this,ECultPlayMode::Domination)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultSporeCannonTest,"CultUlhu.Menu.SporeCannon",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultSporeCannonTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultSummonCreditObservation(this,ECultPlayMode::Domination,true)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultAlliedObjectiveRoutingObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test; int Phase=0; double Began=FPlatformTime::Seconds(); float At=0; TArray<TWeakObjectPtr<ACultMatchUnit>> Probes;
public:
 explicit FCultAlliedObjectiveRoutingObservation(FAutomationTestBase* In):Test(In) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Began>90) { Test->AddError(TEXT("Allied objective routing timed out")); return true; }
  auto* W=GEditor->PlayWorld.Get(); if(!W||W->bIsTearingDown) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) { if(!Phase) { auto* G=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); G->SelectedCharacterId=TEXT("cthulhu_avatar"); G->OpenCharacterSelect(ECultPlayMode::Dotgoo); G->OpenBeliefSelect(); Phase=1; } return false; }
  auto* M=ACultMatchDirector::Find(W); if(!M||W->GetTimeSeconds()<1) return false;
  if(Phase==1) { Probes=FCultMatchTestAccess::AlliedObjectiveRouteProbes(M); At=W->GetTimeSeconds(); Phase=2; return false; }
  if(W->GetTimeSeconds()-At<15) return false;
  for(auto& Weak:Probes) {
   auto* U=Weak.Get(); Test->TestNotNull(TEXT("Allied routing probe survives its own structures"),U); if(!U) continue;
   Test->TestTrue(TEXT("Every minion class on both teams passes its own nexus using real director routing"),FMath::Abs(U->GetActorLocation().X)<24000);
   Test->AddInfo(FString::Printf(TEXT("Allied route team=%d kind=%d waypoint=%d position=%s goal=%s"),U->Team,U->Kind,U->Waypoint,*U->GetActorLocation().ToCompactString(),*M->LaneWaypoint(U->Team,1,U->Waypoint).ToCompactString()));
  }
  return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultAlliedObjectiveRoutingTest,"CultUlhu.Menu.AlliedObjectiveRouting",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultAlliedObjectiveRoutingTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultAlliedObjectiveRoutingObservation(this)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultBotThreatObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test; ECultPlayMode Mode; bool Entered=false; double Started=FPlatformTime::Seconds();
 int Phase=0; float At=0,Hp=0; bool Dashed=false; TSharedRef<bool> Contact=MakeShared<bool>(false);
public:
 FCultBotThreatObservation(FAutomationTestBase* T,ECultPlayMode M):Test(T),Mode(M) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Started>90) { Test->AddError(TEXT("Bot threat decision check timed out")); return true; }
  auto* W=GEditor->PlayWorld.Get(); if(!W||W->bIsTearingDown) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) { if(!Entered) { auto* G=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); G->SelectedCharacterId=TEXT("cthulhu_avatar"); G->OpenCharacterSelect(Mode); G->OpenBeliefSelect(); Entered=true; } return false; }
  auto* M=ACultMatchDirector::Find(W); if(!M||W->GetTimeSeconds()<.5f) return false;
  if(Phase==0) {
   UGameplayStatics::SetGamePaused(W,true); FCultMatchTestAccess::VerifyBotThreatDecisions(Test,M);
   // Isolated supported platform: actual movement and projectile sweeps tick freely;
   // objective navigation and other heroes cannot accidentally avoid the control shot.
   auto* Floor=W->SpawnActor<AStaticMeshActor>(FVector(0,0,60000),FRotator::ZeroRotator);
   Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable); Floor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube"))); Floor->SetActorScale3D(FVector(400,400,1));
   auto* Bot=FCultMatchTestAccess::PreparePhysicalDodge(M,true,Contact); FCultMatchTestAccess::VerifyDashSafety(Test,Bot);
   Hp=Bot->GetHealth(); At=W->GetTimeSeconds(); Phase=1; UGameplayStatics::SetGamePaused(W,false); return false;
  }
  auto* Bot=M->Fighters()[1].Pawn.Get();
  if(Phase==1) Dashed|=FCultMatchTestAccess::ObservePhysicalDodge(M,W->GetTimeSeconds());
  if(W->GetTimeSeconds()-At<2.5f) return false;
  if(Phase==1) {
   Test->TestTrue(TEXT("A delayed reaction starts an actual physical dash"),Dashed);
   Test->TestTrue(TEXT("Physical dash moves the capsule outside the bolt corridor"),FMath::Abs(Bot->GetActorLocation().Y)>Bot->GetCapsuleComponent()->GetScaledCapsuleRadius()+40);
   Test->TestFalse(TEXT("The swept projectile never contacts the dodging capsule"),*Contact); Test->TestEqual(TEXT("A physically avoided projectile preserves health"),Bot->GetHealth(),Hp);
   Test->AddInfo(FString::Printf(TEXT("Physical dodge mode=%d lateral=%.1f contact=%d hp=%.1f"),int(Mode),Bot->GetActorLocation().Y,int(*Contact),Bot->GetHealth()));
   *Contact=false; Bot=FCultMatchTestAccess::PreparePhysicalDodge(M,false,Contact); Hp=Bot->GetHealth(); At=W->GetTimeSeconds(); Phase=2; return false;
  }
  Test->TestTrue(TEXT("The identical control projectile contacts a stationary capsule"),*Contact);
  Test->TestEqual(TEXT("The control projectile deals its real twenty damage"),Hp-Bot->GetHealth(),20.f);
  Test->AddInfo(FString::Printf(TEXT("Physical control mode=%d contact=%d lost=%.1f"),int(Mode),int(*Contact),Hp-Bot->GetHealth())); return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultDomBotThreatTest,"CultUlhu.Menu.BotThreatDecisions.Domination",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultDomBotThreatTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultBotThreatObservation(this,ECultPlayMode::Domination)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultMobaBotThreatTest,"CultUlhu.Menu.BotThreatDecisions.Moba",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultMobaBotThreatTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultBotThreatObservation(this,ECultPlayMode::Dotgoo)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultBotHeavyOpportunityObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test; ECultPlayMode Mode; bool Entered=false; double Began=FPlatformTime::Seconds();
public:
 FCultBotHeavyOpportunityObservation(FAutomationTestBase* T,ECultPlayMode M):Test(T),Mode(M) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Began>90) { Test->AddError(TEXT("Bot heavy opportunity test timed out")); return true; }
  auto* W=GEditor->PlayWorld.Get(); if(!W||W->bIsTearingDown) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) { if(!Entered) { auto* G=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); G->SelectedCharacterId=TEXT("cthulhu_avatar"); G->OpenCharacterSelect(Mode); G->OpenBeliefSelect(); Entered=true; } return false; }
  auto* M=ACultMatchDirector::Find(W); if(!M||W->GetTimeSeconds()<1) return false;
  UGameplayStatics::SetGamePaused(W,true); FCultMatchTestAccess::VerifyBotHeavyOpportunity(Test,M); UGameplayStatics::SetGamePaused(W,false); return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultDomBotHeavyOpportunityTest,"CultUlhu.Menu.BotHeavyOpportunity.Domination",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultDomBotHeavyOpportunityTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultBotHeavyOpportunityObservation(this,ECultPlayMode::Domination)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultMobaBotHeavyOpportunityTest,"CultUlhu.Menu.BotHeavyOpportunity.Moba",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultMobaBotHeavyOpportunityTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultBotHeavyOpportunityObservation(this,ECultPlayMode::Dotgoo)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultBotAbilityOpportunityObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test; ECultPlayMode Mode; bool Entered=false; double Began=FPlatformTime::Seconds();
public:
 FCultBotAbilityOpportunityObservation(FAutomationTestBase* T,ECultPlayMode M):Test(T),Mode(M) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Began>90) { Test->AddError(TEXT("Bot ability opportunity test timed out")); return true; }
  auto* W=GEditor->PlayWorld.Get(); if(!W||W->bIsTearingDown) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) { if(!Entered) { auto* G=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); G->SelectedCharacterId=TEXT("cthulhu_avatar"); G->OpenCharacterSelect(Mode); G->OpenBeliefSelect(); Entered=true; } return false; }
  auto* M=ACultMatchDirector::Find(W); if(!M||W->GetTimeSeconds()<1) return false;
  UGameplayStatics::SetGamePaused(W,true); FCultMatchTestAccess::VerifyBotAbilityOpportunity(Test,M); UGameplayStatics::SetGamePaused(W,false); return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultDomBotAbilityOpportunityTest,"CultUlhu.Menu.BotAbilityOpportunity.Domination",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultDomBotAbilityOpportunityTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultBotAbilityOpportunityObservation(this,ECultPlayMode::Domination)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultMobaBotAbilityOpportunityTest,"CultUlhu.Menu.BotAbilityOpportunity.Moba",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultMobaBotAbilityOpportunityTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultBotAbilityOpportunityObservation(this,ECultPlayMode::Dotgoo)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultBotMeleeReachObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test; ECultPlayMode Mode; bool Entered=false; double Began=FPlatformTime::Seconds();
public:
 FCultBotMeleeReachObservation(FAutomationTestBase* T,ECultPlayMode M):Test(T),Mode(M) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Began>90) { Test->AddError(TEXT("Bot melee reach test timed out")); return true; }
  auto* W=GEditor->PlayWorld.Get(); if(!W||W->bIsTearingDown) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) { if(!Entered) { auto* G=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); G->SelectedCharacterId=TEXT("mi_go"); G->OpenCharacterSelect(Mode); G->OpenBeliefSelect(); Entered=true; } return false; }
  auto* M=ACultMatchDirector::Find(W); if(!M||W->GetTimeSeconds()<1) return false;
  UGameplayStatics::SetGamePaused(W,true); FCultMatchTestAccess::VerifyBotMeleeReach(Test,M); UGameplayStatics::SetGamePaused(W,false); return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultDomBotMeleeReachTest,"CultUlhu.Menu.BotMeleeReach.Domination",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultDomBotMeleeReachTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultBotMeleeReachObservation(this,ECultPlayMode::Domination)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultMobaBotMeleeReachTest,"CultUlhu.Menu.BotMeleeReach.Moba",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultMobaBotMeleeReachTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultBotMeleeReachObservation(this,ECultPlayMode::Dotgoo)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultDominationMatchTest,"CultUlhu.Menu.DominationMatch",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultDominationMatchTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f)); ADD_LATENT_AUTOMATION_COMMAND(FCultMatchObservation(this,false)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultMobaMatchTest,"CultUlhu.Menu.MobaMatch",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultMobaMatchTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(.5f)); ADD_LATENT_AUTOMATION_COMMAND(FCultMatchObservation(this,true)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
class FCultNaturalWaveObservation:public IAutomationLatentCommand {
 FAutomationTestBase* Test; int Phase=0; double Began=FPlatformTime::Seconds(); float At=0;
 TArray<TWeakObjectPtr<ACultMatchUnit>> First,Siege; float Progress[2][3]={};
public:
 explicit FCultNaturalWaveObservation(FAutomationTestBase* T):Test(T) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Began>150) { Test->AddError(TEXT("Natural creep waves timed out")); return true; }
  auto* W=GEditor->PlayWorld.Get(); if(!W||W->bIsTearingDown) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) { if(!Phase) { auto* G=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); G->SelectedCharacterId=TEXT("mi_go"); G->OpenCharacterSelect(ECultPlayMode::Dotgoo); G->OpenBeliefSelect(); Phase=1; } return false; }
  auto* M=ACultMatchDirector::Find(W); if(!M) return false;
  if(Phase==1) { FCultMatchTestAccess::HoldWaveObservers(M); Phase=2; }
  if(Phase==2) {
   if(FCultMatchTestAccess::WaveNumber(M)<1) return false;
   int Count[2][3]={};
   for(TActorIterator<ACultMatchUnit> It(W);It;++It) if(!It->IsStructure()) { First.Add(*It); ++Count[It->Team][It->Lane]; }
   for(int T=0;T<2;++T) for(int L=0;L<3;++L) Test->TestEqual(TEXT("The automatic first wave spawns four creeps on every team/lane"),Count[T][L],4);
   At=M->Elapsed(); Phase=3;
  }
  for(auto& Weak:First) if(auto* U=Weak.Get()) Progress[U->Team][U->Lane]=FMath::Max(Progress[U->Team][U->Lane],FCultMobaRoute::Project(U->Team,U->Lane,U->GetActorLocation()).Progress);
  if(Phase==3&&M->Elapsed()-At>15) {
   for(auto& Weak:First) if(auto* U=Weak.Get()) {
    const float P=FCultMobaRoute::Project(U->Team,U->Lane,U->GetActorLocation()).Progress;
    Test->TestTrue(TEXT("Every original melee and ranged creep physically exits its base"),P>.10f);
    if(P<=.10f) {
     FHitResult Hit; FCollisionQueryParams Q(SCENE_QUERY_STAT(CreepSpawnProbe),false,U); auto* C=U->FindComponentByClass<UCapsuleComponent>();
     W->SweepSingleByObjectType(Hit,U->GetActorLocation(),U->GetActorLocation()+FVector(0,0,200),FQuat::Identity,FCollisionObjectQueryParams(ECC_WorldStatic),FCollisionShape::MakeCapsule(C->GetScaledCapsuleRadius(),C->GetScaledCapsuleHalfHeight()),Q);
     Test->AddInfo(FString::Printf(TEXT("Stalled wave team=%d lane=%d kind=%d speed=%.1f at=%s waypoint=%d progress=%.3f blocker=%s penetration=%d normal=%s"),U->Team,U->Lane,U->Kind,U->Speed,*U->GetActorLocation().ToCompactString(),U->Waypoint,P,*GetNameSafe(Hit.GetActor()),int(Hit.bStartPenetrating),*Hit.ImpactNormal.ToCompactString()));
    }
   }
   Phase=4;
  }
  if(Phase==4&&FCultMatchTestAccess::WaveNumber(M)>=3) {
   int Count[2][3]={}; for(TActorIterator<ACultMatchUnit> It(W);It;++It) if(It->Kind==2) { Siege.Add(*It); ++Count[It->Team][It->Lane]; }
   for(int T=0;T<2;++T) for(int L=0;L<3;++L) Test->TestEqual(TEXT("The automatic third wave includes a siege creep on every team/lane"),Count[T][L],1);
   At=M->Elapsed(); Phase=5;
  }
  if(Phase==5&&M->Elapsed()-At>18) {
   for(auto& Weak:Siege) if(auto* U=Weak.Get()) Test->TestTrue(TEXT("Slower siege creeps also physically leave their base"),FCultMobaRoute::Project(U->Team,U->Lane,U->GetActorLocation()).Progress>.10f);
   for(int T=0;T<2;++T) for(int L=0;L<3;++L) { Test->TestTrue(TEXT("Real first waves advance down every lane into contested territory"),Progress[T][L]>.28f); Test->AddInfo(FString::Printf(TEXT("Natural wave team %d lane %d progress %.3f"),T,L,Progress[T][L])); }
   return true;
  }
  return false;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultNaturalWaveTest,"CultUlhu.Menu.NaturalCreepWaves",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultNaturalWaveTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultNaturalWaveObservation(this)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }

class FCultLocalMenuEnd:public IAutomationLatentCommand {
 FAutomationTestBase* T; bool Started=false; double Began=FPlatformTime::Seconds();
public:
 FCultLocalMenuEnd(FAutomationTestBase* In):T(In) {}
 bool Update() override {
  if(FPlatformTime::Seconds()-Began>60) { T->AddError(TEXT("Local menu finish test timeout")); return true; }
  auto* W=GEditor->PlayWorld.Get(); if(!W||W->bIsTearingDown) return false;
  if(W->GetName().Contains(TEXT("L_MainMenu"))) { if(!Started) { Started=true; auto* G=Cast<UCultUlhuGameInstance>(W->GetGameInstance()); G->OpenCharacterSelect(ECultPlayMode::Domination); G->StartPlay(); } return false; }
  auto* M=ACultMatchDirector::Find(W); if(!M||M->Warmup()>0) return false;
  M->TogglePause(); const float Before=M->Elapsed(); M->Tick(1);
  T->TestTrue(TEXT("Menu remains open while match advances"),M->IsPaused()&&M->Elapsed()>Before&&!UGameplayStatics::IsGamePaused(W));
  FCultMatchTestAccess::FinishForMenuTest(M);
  T->TestTrue(TEXT("A match ending behind Escape replaces menu with results"),M->IsOver()&&!M->IsPaused()&&!UGameplayStatics::IsGamePaused(W)); return true;
 }
};
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCultLocalMenuEndTest,"CultUlhu.Menu.CompetitiveMenuEnd",EAutomationTestFlags::EditorContext|EAutomationTestFlags::EngineFilter)
bool FCultLocalMenuEndTest::RunTest(const FString&) { ADD_LATENT_AUTOMATION_COMMAND(FCultStartFreshPIE()); ADD_LATENT_AUTOMATION_COMMAND(FCultLocalMenuEnd(this)); ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand()); return true; }
#endif
