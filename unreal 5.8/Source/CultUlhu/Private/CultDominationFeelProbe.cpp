#if WITH_DEV_AUTOMATION_TESTS
// Opt-in, local-only measurement fixture. Never runs during ordinary matches.
#include "CultUlhuPlayerPawn.h"
#include "CultMatchDirector.h"
#include "CultSkillAttack.h"
#include "CultPrimaryProfile.h"
#include "CultKitRuntime.h"
#include "CultUlhuGameInstance.h"
#include "CultSecondaryProfile.h"
#include "Engine/Engine.h"
#include "Misc/CoreDelegates.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Containers/Ticker.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace {
void InventoryTravelingAttacks(UWorld* W,ACultUlhuPlayerPawn* Owner,const FString& Directory) {
 FString CSV=TEXT("character,attack,classification,projectiles,speed_cm_s,windup_s,radius_cm,reach_cm,gravity_cm_s2\n");
 for(const auto& Entry:UCultUlhuGameInstance::Roster()) {
  FCultKitRuntime Runtime(Owner);if(!Runtime.Initialize(Entry.Id)) continue;
  for(int Slot=-2;Slot<3;++Slot) {
   const auto* Secondary=CultSecondary::Find(Runtime.Def.id);
   const auto* Spell=Slot>=0?(Slot==0?&Runtime.Def.qAbility:Slot==1?&Runtime.Def.fAbility:&Runtime.Def.rAbility):nullptr;
   const FString Name=Slot==-2?TEXT("LMB"):Slot==-1?TEXT("RMB"):FString::Printf(TEXT("%c"),Slot==0?'Q':Slot==1?'F':'R');
   const bool Traveling=Slot==-2?Runtime.Primary.Ranged():Slot==-1?Secondary&&Secondary->Delivery!=CultSecondary::EDelivery::Beam&&Secondary->Delivery!=CultSecondary::EDelivery::Disk:
    Spell->effectKind=="projectile"||Spell->effectKind=="stun"||Spell->effectKind=="debuff";
   if(!Traveling) {CSV+=Entry.Id+TEXT(",")+Name+TEXT(",excluded_melee_beam_area_shield_or_special,0,0,0,0,0,0\n");continue;}
   if(Slot==-2) Runtime.LaunchPrimary();
   else {
    cultulhu::SpellDef S=Spell?*Spell:cultulhu::SpellDef();
    if(Slot==-1) {S.id=Runtime.Def.id+"_secondary";S.name=Secondary->Name;S.effectKind="projectile";S.effectPower=Secondary->Damage;S.range=Secondary->Reach/100.f;}
    Runtime.LaunchSpatial(S,Slot,Owner->GetActorLocation()+FVector(3500,0,0));
   }
   TArray<ACultSkillAttack*> Shots;for(TActorIterator<ACultSkillAttack> It(W);It;++It) if(It->GetOwner()==Owner) Shots.Add(*It);
   if(Shots.Num()) {
    const auto* A=Shots.Last();const bool Bolt=A->Shape==ACultSkillAttack::EShape::Bolt;
    CSV+=FString::Printf(TEXT("%s,%s,%s,%d,%.1f,%.3f,%.1f,%.1f,%.1f\n"),*Entry.Id,*Name,Bolt?(A->Gravity>0?TEXT("traveling_arc"):TEXT("traveling_bolt")):TEXT("excluded_beam_or_fixed_area"),Shots.Num(),Bolt?A->Speed:0,A->Windup,A->Radius,A->Reach,A->Gravity);
   }
   for(auto* A:Shots) A->Destroy();
  }
 }
 FFileHelper::SaveStringToFile(CSV,*(Directory/TEXT("traveling_inventory.csv")));
}
struct FDominationFeelProbe {
 TWeakObjectPtr<UWorld> World;
 TWeakObjectPtr<ACultUlhuPlayerPawn> Dagon,Hydra;
 TWeakObjectPtr<ACultMatchDirector> Match;
 TArray<TWeakObjectPtr<ACultUlhuPlayerPawn>> Fighters;
 TArray<FVector> OriginalFeet;
 TArray<bool> OriginalTicks;
 TWeakObjectPtr<AStaticMeshActor> Cover;
 FString Label,OutputDirectory=FPaths::ProjectSavedDir()/TEXT("DominationFeel20261202"),CSV=TEXT("case,view,shooter,response,distance_cm,speed_cm_s,windup_s,radius_cm,shot_count,first_movement_s,first_damage_s,damage_3s,cooldown_hint,frames,mean_frame_ms,max_frame_ms,dash_started,animation_duration_s\n");
 bool Master=false,VisualCapture=false,AimCaptured=false;
 int CaptureStage=0,AimAdjustments=0;
 FVector A,B; int Case=0,Phase=0,Frames=0,Shots=0;
 float At=0,HP=0,LowestHP=0,FirstMove=-1,FirstDamage=-1,Speed=0,Windup=0,Radius=0,SumDt=0,MaxDt=0,AnimationDuration=0;
 bool Responded=false,Dashed=false,OriginalThird=true;
 TWeakObjectPtr<ACultSkillAttack> Shot;
 FVector ShotStart;
 bool Tick(float Dt) {
  auto* W=World.Get();auto* P=Dagon.Get();auto* E=Hydra.Get();auto* M=Match.Get();
  if(!W||!P||!E||!M) return false;
  const float Now=W->GetTimeSeconds();
  const bool HydraShot=(Case%6)>=3; const int Response=Case%3;
  auto* Source=HydraShot?E:P;auto* Victim=HydraShot?P:E;
  if(Phase==0) {
   if(Case>=(Master&&!VisualCapture?24:12)) {
    const FString File=OutputDirectory/(Label+TEXT(".csv"));
    FFileHelper::SaveStringToFile(CSV,*File);
    if(P->IsThirdPerson()!=OriginalThird) P->ToggleCamera();
    for(int I=0;I<Fighters.Num();++I) if(auto* F=Fighters[I].Get()) {F->RelocateMatch(OriginalFeet[I]);F->SetActorTickEnabled(OriginalTicks[I]);}
    M->SetActorTickEnabled(true);
    UE_LOG(LogTemp,Display,TEXT("[DominationFeel] COMPLETE %s"),*File);P->Notify(TEXT("Duel measurements complete"));return false;
   }
   if(Cover.IsValid()) Cover->Destroy();
   for(TActorIterator<ACultSkillAttack> It(W);It;++It) if(It->GetOwner()==P||It->GetOwner()==E) It->Destroy();
   // Reset this opt-in offline fixture: the live 5v5 can kill its selected bot
   // before console entry. Every case needs living, equally fresh combatants.
   P->RespawnMatch(A);E->RespawnMatch(B);
   for(auto* Fighter:{P,E}) if(const auto* Entry=M->Fighter(Fighter)) {
    // Fighters() exposes read-only gameplay state; this development-only
    // fixture clears just respawn protection, without adding a shipping API.
    auto& FixtureEntry=const_cast<FCultMatchFighter&>(*Entry);
    FixtureEntry.Respawn=0;FixtureEntry.Shield=0;
   }
   P->GetCharacterMovement()->StopMovementImmediately();E->GetCharacterMovement()->StopMovementImmediately();
   if(P->IsThirdPerson()!=((Case%12)<6)) P->ToggleCamera();
   auto* PC=W->GetFirstPlayerController();PC->bShowMouseCursor=false;
   PC->SetControlRotation((E->GetActorLocation()-P->GetActorLocation()).Rotation());
   E->SetBotAim(P);
   if(Response==2) {
    auto* Wall=W->SpawnActor<AStaticMeshActor>((A+B)*.5f+FVector(0,0,1800),FRotator::ZeroRotator);
    Wall->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
    Wall->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube")));
    Wall->SetActorScale3D(FVector(2,35,40));Wall->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));Cover=Wall;
   }
   AimCaptured=false;CaptureStage=AimAdjustments=0;At=Now;Phase=1;return true;
  }
  if(Phase==1&&Now-At>.5f) {
   if(Case>=12&&!HydraShot&&AimAdjustments<4) {
    // A single bolt must be aimed through the actual shoulder camera, not
    // through the pawn's origin as the old wide-fan fixture did.
    auto* Camera=P->FindComponentByClass<UCameraComponent>();
    if(Camera) {
     const auto Aim=(E->GetActorLocation()-Camera->GetComponentLocation()).Rotation();
     P->GetWorld()->GetFirstPlayerController()->SetControlRotation(Aim);
     ++AimAdjustments;At=Now-.35f;return true;
    }
   }
   if(VisualCapture&&!HydraShot&&!AimCaptured) {
    Source->RoutePlayerInput(ECultPlayerInput::Heavy,true);AimCaptured=true;
    FScreenshotRequest::RequestScreenshot(OutputDirectory/FString::Printf(TEXT("aim_case%d.png"),Case),true,false);
    At=Now;return true;
   }
   HP=LowestHP=Victim->GetHealth();Victim->MarkCombat();Frames=Shots=0;SumDt=MaxDt=0;FirstMove=FirstDamage=-1;Responded=Dashed=false;Shot.Reset();
   const auto Key=Case>=12?(HydraShot?ECultPlayerInput::Heavy:ECultPlayerInput::F):(HydraShot?ECultPlayerInput::Primary:ECultPlayerInput::Heavy);
   Source->RoutePlayerInput(Key,true);
   Source->RoutePlayerInput(Key,false);
   AnimationDuration=Source->AttackPlayback().Duration;
   for(TActorIterator<ACultSkillAttack> It(W);It;++It) if(It->GetOwner()==Source) {++Shots;if(!Shot.IsValid()) {Shot=*It;Speed=It->Speed;Windup=It->Windup;Radius=It->Radius;ShotStart=It->ProjectilePosition();}}
   At=Now;Phase=2;return true;
  }
  if(Phase==2) {
   ++Frames;SumDt+=Dt;MaxDt=FMath::Max(MaxDt,Dt);LowestHP=FMath::Min(LowestHP,Victim->GetHealth());
   if(Shot.IsValid()&&FirstMove<0&&FVector::Dist(ShotStart,Shot->ProjectilePosition())>5) FirstMove=Now-At;
   if(FirstDamage<0&&Victim->GetHealth()<HP-.01f) FirstDamage=Now-At;
   if(Response==1&&!Responded&&Now-At>=.08f) {Dashed=Victim->TryDash(FVector(0,1,0));Responded=true;}
   if(VisualCapture&&CaptureStage<3&&Now-At>=(CaptureStage==0?.08f:CaptureStage==1?Windup+.05f:AnimationDuration+.05f)) {
    FScreenshotRequest::RequestScreenshot(OutputDirectory/FString::Printf(TEXT("cast_case%d_stage%d.png"),Case,CaptureStage),true,false);++CaptureStage;
   }
   if(Now-At>=3.f) {
    const FString Hint=Case>=12&&!HydraShot?FString::Printf(TEXT("F %.3fs"),Source->CombatHUD().Cooldowns[1]):Source->CombatHUD().RmbHint;
    const TCHAR* Attack=Case>=12?(HydraShot?TEXT("mother_hydra_RMB"):TEXT("dagon_F")):(HydraShot?TEXT("mother_hydra_LMB"):TEXT("dagon_RMB"));
    CSV+=FString::Printf(TEXT("%d,%s,%s,%s,3500,%.1f,%.3f,%.1f,%d,%.4f,%.4f,%.3f,%s,%d,%.3f,%.3f,%d,%.3f\n"),Case,(Case%12)<6?TEXT("third"):TEXT("first"),Attack,Response==0?TEXT("stationary"):Response==1?TEXT("early_dash"):TEXT("cover"),Speed,Windup,Radius,Shots,FirstMove,FirstDamage,HP-LowestHP,*Hint,Frames,1000*SumDt/FMath::Max(1,Frames),1000*MaxDt,Dashed,AnimationDuration);
    UE_LOG(LogTemp,Display,TEXT("[DominationFeel] case=%d shots=%d speed=%.1f hit=%.4f damage=%.3f dash=%d"),Case,Shots,Speed,FirstDamage,HP-Victim->GetHealth(),Dashed);
    if(Cover.IsValid()) Cover->Destroy();Case+=VisualCapture?3:1;At=Now;Phase=3;
   }
  }
  // Respawn deliberately preserves Q/F/R cooldowns. Respect Tidal Surge's
  // existing 14s recharge instead of recording blocked repeat inputs as shots.
  const float NextWait=Master&&(Case==13||Case==14||Case==19||Case==20)?11.f:1.6f;
  if(Phase==3&&Now-At>NextWait) Phase=0;
  return true;
 }
};
FAutoConsoleCommandWithWorldAndArgs DuelCommand(TEXT("Cult.DominationFeel"),TEXT("Local Dagon/Hydra measurement: Cult.DominationFeel baseline|after. Restart match afterward."),FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args,UWorld* W) {
 auto* M=ACultMatchDirector::Find(W);auto* PC=W?W->GetFirstPlayerController():nullptr;auto* P=PC?Cast<ACultUlhuPlayerPawn>(PC->GetPawn()):nullptr;
 if(!M||M->Mode()!=ECultPlayMode::Domination||M->Warmup()>0||!P||P->GetCharacterId()!=TEXT("dagon")||W->GetNetMode()!=NM_Standalone) {UE_LOG(LogTemp,Warning,TEXT("[DominationFeel] Requires offline Dagon Domination after warmup"));return;}
 auto Probe=MakeShared<FDominationFeelProbe>();Probe->World=W;Probe->Match=M;Probe->Dagon=P;Probe->OriginalThird=P->IsThirdPerson();
 Probe->Label=Args.Num()&&Args[0]==TEXT("after")?TEXT("after"):TEXT("baseline");
 Probe->VisualCapture=Args.Contains(TEXT("visual"));
 Probe->Master=Args.Contains(TEXT("master"))||Probe->VisualCapture;
 if(Probe->Master) {Probe->OutputDirectory=FPaths::ProjectSavedDir()/TEXT("DominationMaster20261203");Probe->Label=Probe->VisualCapture?TEXT("master_visual"):TEXT("master_after");}
 for(const auto& F:M->Fighters()) if(auto* Fighter=F.Pawn.Get()) {
  Probe->Fighters.Add(Fighter);Probe->OriginalFeet.Add(Fighter->FeetLocation());Probe->OriginalTicks.Add(Fighter->IsActorTickEnabled());
  if(Fighter->GetFaction()!=P->GetFaction()&&Fighter->GetCharacterId()==TEXT("mother_hydra")) Probe->Hydra=Fighter;
 }
 if(!Probe->Hydra.IsValid()) {UE_LOG(LogTemp,Warning,TEXT("[DominationFeel] Existing enemy Mother Hydra missing"));return;}
 // Background combatants are frozen, but their already-fired projectiles are
 // independent actors. Clear those too before recording an isolated encounter.
 for(TActorIterator<ACultSkillAttack> It(W);It;++It) It->Destroy();
 if(Probe->Master&&!Probe->VisualCapture) InventoryTravelingAttacks(W,P,Probe->OutputDirectory);
 // Same real arena floor and 35m separation for each run; no level or asset saved.
 Probe->A=FVector(-18000,0,0);Probe->B=Probe->A+FVector(3500,0,0);
 if(!ACultSkillAttack::Clear(W,Probe->A+FVector(0,0,1700),Probe->B+FVector(0,0,1700),P,Probe->Hydra.Get())) {UE_LOG(LogTemp,Warning,TEXT("[DominationFeel] Fixed corridor obstructed; refusing an incomparable run"));return;}
 for(auto Fighter:Probe->Fighters) if(Fighter.IsValid()) Fighter->SetActorTickEnabled(Fighter==Probe->Dagon||Fighter==Probe->Hydra);
 M->SetActorTickEnabled(false);
 FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Probe](float Dt){return Probe->Tick(Dt);}));
}));
// Explicit command-line opt-in avoids dependence on the desktop keyboard layout.
// It changes no shortcut, input bindings, saved settings or ordinary match flow.
struct FMasterProbeBoot {
 FMasterProbeBoot() { FCoreDelegates::OnFEngineLoopInitComplete.AddLambda([] {
  if(!FParse::Param(FCommandLine::Get(),TEXT("CultDominationMasterProbe"))) return;
  auto Entered=MakeShared<bool>(false);
  FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Entered](float) {
   if(!GEngine) return true;
   for(const auto& Context:GEngine->GetWorldContexts()) if(auto* W=Context.World();W&&W->IsGameWorld()&&!W->bIsTearingDown) {
    auto* G=Cast<UCultUlhuGameInstance>(W->GetGameInstance());if(!G) continue;
    if(W->GetName().Contains(TEXT("L_MainMenu"))) {
     if(!*Entered) {G->SelectedMode=ECultPlayMode::Domination;G->SelectedCharacterId=TEXT("dagon");G->StartPlay();*Entered=true;}
     return true;
    }
    auto* M=ACultMatchDirector::Find(W);auto* PC=W->GetFirstPlayerController();
    if(M&&PC&&M->Warmup()<=0&&W->GetTimeSeconds()>10) {PC->ConsoleCommand(FParse::Param(FCommandLine::Get(),TEXT("CultDominationMasterCapture"))?TEXT("Cult.DominationFeel visual"):TEXT("Cult.DominationFeel master"),false);return false;}
   }
   return true;
  }),.1f);
 }); }
} MasterProbeBoot;
}
#endif
