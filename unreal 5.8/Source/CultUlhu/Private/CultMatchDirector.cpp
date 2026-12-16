#include "CultMatchDirector.h"
#include "CultBattlefieldLayout.h"
#include "CultUlhuPlayerController.h"
#include "CultReplicatedBody.h"
#include "CultMatchSpawn.h"
#include "CultHUDSpace.h"
#include "CultMatchState.h"
#include "CultMobaJungle.h"
#include "CultDominationRoute.h"
#include "CultDominationArt.h"
#include "CultJungleCamp.h"
#include "CultUlhuPlayerPawn.h"
#include "CultMatchUnit.h"
#include "CultWorldDirector.h"
#include "CultSkillAttack.h"
#include "CultCombatCredit.h"
#include "CultKitRuntime.h"
#include "CultCorpse.h"
#include "CultBlastFX.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Engine/ReflectionCapture.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "modes/Match.h"

namespace {
const TCHAR* const SealControlNotices[]={
 TEXT("Blue team controls the seal +1 / second"),
 TEXT("Orange team controls the seal +1 / second")
};
}

ACultMatchDirector::ACultMatchDirector() { PrimaryActorTick.bCanEverTick=true; bReplicates=true; bAlwaysRelevant=true; SetNetUpdateFrequency(10.f); CreateDefaultSubobject<UCultReplicatedBody>(TEXT("NetworkBody")); }
bool ACultMatchDirector::IsMatch(UWorld* W) { auto* G=W?Cast<UCultUlhuGameInstance>(W->GetGameInstance()):nullptr; return G&&G->SelectedMode!=ECultPlayMode::FreeRoam&&!W->GetName().Contains(TEXT("L_MainMenu")); }
ACultMatchDirector* ACultMatchDirector::Find(UWorld* W) { if(W) for(TActorIterator<ACultMatchDirector> It(W);It;++It) return *It; return nullptr; }
ECultPlayMode ACultMatchDirector::Mode() const { return State_?State_->Mode:ECultPlayMode::FreeRoam; }
bool ACultMatchDirector::IsOver() const { return State_&&State_->Over; }
bool ACultMatchDirector::IsPaused() const { return State_&&(State_->LocalMenu); }
int ACultMatchDirector::Winner() const { return State_?State_->Winner:-1; }
float ACultMatchDirector::Elapsed() const { return State_?State_->Time:0; }
float ACultMatchDirector::Warmup() const { return State_?State_->Warmup:0; }
float ACultMatchDirector::Score(int T) const { return !HasAuthority()&&State_?State_->RemoteScores[FMath::Clamp(T,0,1)]:State_&&State_->Capture?State_->Capture->score(FMath::Clamp(T,0,1)):0; }
float ACultMatchDirector::CoreHealth(int T) const { return !HasAuthority()&&State_?State_->RemoteCore[FMath::Clamp(T,0,1)]:State_&&State_->Moba?State_->Moba->baseHp(FMath::Clamp(T,0,1)):0; }
int ACultMatchDirector::TowersAlive(int T) const { return !HasAuthority()&&State_?State_->RemoteTowers[FMath::Clamp(T,0,1)]:State_&&State_->Moba?State_->Moba->aliveTowerCount(FMath::Clamp(T,0,1)):0; }
bool ACultMatchDirector::LaneWardsCleared(int T) const { return State_&&State_->Moba&&TowersAlive(T)==0; }
bool ACultMatchDirector::NexusAlive(int T) const { return State_&&State_->Moba&&!State_->NexusDestroyed[FMath::Clamp(T,0,1)]; }
bool ACultMatchDirector::CoreOpen(int T) const { return LaneWardsCleared(T)&&!NexusAlive(T); }
FVector ACultMatchDirector::LaneWaypoint(int T,int L,int Step) const { return State_&&State_->Moba?State_->Moba->Waypoint(T,L,Step):FVector::ZeroVector; }
bool ACultMatchDirector::Contested() const { return State_&&(!HasAuthority()?State_->RemoteContested:State_->Capture&&State_->Capture->contested()); }
bool ACultMatchDirector::Overtime() const { return State_&&(!HasAuthority()?State_->RemoteOvertime:State_->Capture&&State_->Capture->overtime()); }
int ACultMatchDirector::Holder() const { return State_?(!HasAuthority()?State_->RemoteHolder:State_->Capture?State_->Capture->holder():-1):-1; }
FVector ACultMatchDirector::Base(int T) const { return FVector((T==0?-1:1)*(Mode()==ECultPlayMode::Dotgoo?30000.f:23000.f),0,0); }
const TArray<FCultMatchFighter>& ACultMatchDirector::Fighters() const { static const TArray<FCultMatchFighter> Empty; return State_?State_->Fighters:Empty; }
int ACultMatchDirector::Slot(const AActor* P) const { if(P&&State_) for(int I=0;I<State_->Fighters.Num();++I) if(State_->Fighters[I].Pawn==P) return I; return -1; }
const FCultMatchFighter* ACultMatchDirector::Fighter(const ACultUlhuPlayerPawn* P) const { int I=Slot(P); return I>=0?&State_->Fighters[I]:nullptr; }
float ACultMatchDirector::RespawnFor(const ACultUlhuPlayerPawn* P) const { auto* F=Fighter(P); return F?F->Respawn:0; }
bool ACultMatchDirector::CanAct(const ACultUlhuPlayerPawn* P) const { auto* F=Fighter(P); return F&&F->Respawn<=0&&P->GetHealth()>0&&!State_->Over&&!State_->Paused&&State_->Warmup<=0; }
void ACultMatchDirector::BeginPlay() {
 Super::BeginPlay(); State_=new FState;
 auto* GI=Cast<UCultUlhuGameInstance>(GetGameInstance()); State_->Mode=GI->SelectedMode;
 if(!HasAuthority()) {
  for(TActorIterator<AActor> It(GetWorld());It;++It) if(It->IsA<AReflectionCapture>()) It->Destroy(); else if(It->HasAnyFlags(RF_WasLoaded)) { TArray<UStaticMeshComponent*> Parts; It->GetComponents(Parts); if(Parts.Num()) { It->SetActorEnableCollision(false); It->SetActorHiddenInGame(true); } }
  BuildArena(GetWorld(),State_->Mode); RefreshRemoteMatch(); return;
 }
 if(Mode()==ECultPlayMode::Domination) { State_->Capture=std::make_unique<cultulhu::CapturePointMode>(State_->Bus,State_->Clock); State_->Capture->addPoint({0,0,0},35); }
 else {
  State_->Moba=std::make_unique<FCultNativeMoba>(State_->Bus,State_->Clock,State_->Rng); State_->Moba->Setup();
  int I=0; for(const auto& T:State_->Moba->Towers()) { AddUnit(T.team,T.lane,3,I++,FVector(T.pos.x,T.pos.z,0)*200,T.hp,T.dps,T.range*200+1800,0); }
  for(int T=0;T<2;++T) {
   AddUnit(T,1,4,T,Base(T),cultulhu::MobaDefense::GOO_MAX_HP,0,0,0);
   AddUnit(T,-1,5,T,Base(T)+FVector(T?-4000:4000,0,0),4000,22,4600,0);
  }
  State_->Relics={{FCultMobaJungle::Ground(0),TEXT("Jungle relic"),1,.12f,0,0,5}, {FCultMobaJungle::Ground(1),TEXT("Jungle relic"),1,.12f,0,0,5}, {FCultMobaJungle::Ground(2),TEXT("Eldritch relic"),2,.23f,0,0,6}, {FCultMobaJungle::Ground(3),TEXT("Eldritch relic"),2,.23f,0,0,6}, {FVector(0,0,0),TEXT("Mythic relic"),3,.38f,600,0,8}, {FVector::ZeroVector,TEXT("Veilheart"),0,.16f,120,0,7}};
 }
 const auto& Roster=UCultUlhuGameInstance::Roster();
 // Mirrored compositions keep the local match fair; deferred IDs cannot enter here.
 const FString Picks[]={GI->SelectedCharacterId,TEXT("dagon"),TEXT("yig"),TEXT("mother_hydra"),TEXT("nyarlathotep")};
 for(int I=0;I<10;++I) {
  FCultMatchFighter F; F.Team=I/5; F.Lane=(I%5)%3; F.Kit=Picks[I%5];
  for(const auto& R:Roster) if(R.Id==F.Kit) { F.Name=R.DisplayName; int Comma; if(F.Name.FindChar(',',Comma)) F.Name.LeftInline(Comma); }
  if(I==0) { F.Pawn=Cast<ACultUlhuPlayerPawn>(UGameplayStatics::GetPlayerPawn(GetWorld(),0)); F.Name+=TEXT(" (YOU)"); if(F.Pawn.IsValid()) if(auto* C=Cast<ACultUlhuPlayerController>(F.Pawn->GetController())) C->MatchSlot=0; }
  State_->Fighters.Add(F); SpawnFighter(I);
 }
 if(Mode()==ECultPlayMode::Dotgoo) for(int Camp=0;Camp<FCultMobaJungle::Camps;++Camp) {
  FTransform Transform(FCultMobaJungle::Ground(Camp));
  auto* Encounter=GetWorld()->SpawnActorDeferred<ACultJungleCamp>(ACultJungleCamp::StaticClass(),Transform,this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
  Encounter->CampIndex=Camp; Encounter->FinishSpawning(Transform);
 }
 Announce(Mode()==ECultPlayMode::Domination?TEXT("DOMINATION | Hold the seal. Hero kills +5. First to 400."):TEXT("DEFENSE OF THE GREAT OLD ONES | Break all six lane wards, then the nexus ward and their god."));
 UE_LOG(LogTemp,Log,TEXT("[CultMatch] %s ready: 10 heroes, %d objective actors"),*UCultUlhuGameInstance::ModeDisplayName(Mode()),State_->Units.Num());
}
void ACultMatchDirector::EndPlay(const EEndPlayReason::Type R) { delete State_; State_=nullptr; Super::EndPlay(R); }
void ACultMatchDirector::SpawnFighter(int I) {
 State_->BotThreats[I]=FCultBotThreatMemory();
 auto& F=State_->Fighters[I];
 // The lead vessel's right-shoulder camera looks outside the formation.
 // Mirror both axes for the opposing team; the same layout applies on respawn.
 // Keep the lead shoulder view inside the temple's flank columns as well.
 const FVector Feet=CultMatchSpawn::Feet(Mode(),F.Team,I%5);
 if(!F.Pawn.IsValid()) {
  FTransform T(Feet+FVector(0,0,1500)); auto* P=GetWorld()->SpawnActorDeferred<ACultUlhuPlayerPawn>(ACultUlhuPlayerPawn::StaticClass(),T,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
  P->ConfigureBot(F.Kit,F.Team); F.Pawn=P; P->FinishSpawning(T);
 }
 if(F.Pawn.IsValid()) { F.Pawn->RespawnMatch(Feet); F.Pawn->SetActorRotation(FRotator(0,F.Team?180:0,0)); }
 F.DomPath.Reset(); F.DomPathIndex=0; F.DomEscape=false;
 if(Mode()==ECultPlayMode::Domination&&I%5==4) F.DomPath=F.Deaths%2?FCultDominationRoute::OuterFlank(F.Team,(F.Team?-1:1)):FCultDominationRoute::Flank(F.Team,(F.Team?-1:1));
 F.Shield=3; F.Respawn=0; F.Recall=F.Invoke=0; F.RelicNeedsRelease=false; F.RouteStep=1; F.Retreating=false; if(F.Pawn.IsValid()) F.Pawn->MarkCombat(); F.Pawn->Tags.AddUnique(FName(*FString::Printf(TEXT("MatchFighter%d"),I)));
}
void ACultMatchDirector::Announce(const FString& Text) { State_->Notice=Text; State_->NoticeTime=6; UE_LOG(LogTemp,Log,TEXT("[CultMatch] %s"),*Text); }
FString ACultMatchDirector::Announcement() const {
 if(!State_) return FString();
 if(State_->Time<State_->RelicNoticeUntil) return State_->RelicNotice;
 return State_->NoticeTime>0?State_->Notice:FString();
}
const TArray<FCultMatchElimination>& ACultMatchDirector::Eliminations() const { static const TArray<FCultMatchElimination> Empty; return State_?State_->Eliminations:Empty; }
void ACultMatchDirector::Tick(float Dt) {
 Super::Tick(Dt);
 if(!State_) return;
 if(!HasAuthority()) {
  if(Mode()==ECultPlayMode::Domination) {
   CultRitual::AdvanceGuest(Dt,State_->RemoteReady,State_->Over,State_->Warmup,State_->Time,State_->NoticeTime);
  } else {
   if(!State_->Over) State_->Time+=Dt;
   State_->Warmup=FMath::Max(0.f,State_->Warmup-Dt);
  }
  RefreshRemoteMatch();
  return;
 }
 if(State_->Paused) return;
 State_->NoticeTime=FMath::Max(0.f,State_->NoticeTime-Dt);
 if(State_->Over) return;
 for(auto& Entry:State_->Eliminations) Entry.Remaining-=Dt;
 State_->Eliminations.RemoveAll([](const auto& Entry){return Entry.Remaining<=0;});
 if(State_->Warmup>0) { State_->Warmup=FMath::Max(0.f,State_->Warmup-Dt); if(State_->Warmup<=0) Announce(TEXT("The battle begins. Follow your objective marker.")); return; }
 State_->Time+=Dt; State_->Clock.advance(Dt);
 UpdateFighters(Dt);
 if(State_->Capture) {
  int Counts[2]={0,0};
  // Use the scoring sample itself for both humans and bots. Time spent
  // denying the enemy a point counts even when neither team scores.
  for(auto& F:State_->Fighters) {
   if(!(F.Pawn.IsValid()&&F.Respawn<=0&&F.Pawn->GetHealth()>0&&InsideCapture(F.Pawn->FeetLocation()))) continue;
   ++Counts[F.Team];
   F.PointSeconds+=Dt;
  }
  const int PreviousHolder=Holder();
  const bool WasContested=Contested(), WasOT=Overtime();
  State_->Capture->setOccupants(0,Counts[0],Counts[1]); State_->Capture->update(Dt);
  if(Contested()||Holder()<0) {
   if(State_->Notice==SealControlNotices[0]||State_->Notice==SealControlNotices[1]) State_->NoticeTime=0;
  } else if(PreviousHolder!=Holder()||WasContested) {
   Announce(SealControlNotices[Holder()]);
  }
  if(!WasOT&&Overtime()) Announce(TEXT("SUDDEN DEATH | First score wins. Contest the seal!"));
  if(State_->Capture->isOver()) Finish(State_->Capture->winner());
 } else {
  State_->Moba->Advance(Dt); State_->NextWave-=Dt; if(State_->NextWave<=0) { SpawnWaves(); State_->NextWave=cultulhu::MobaDefense::WAVE_INTERVAL; }
  UpdateUnits(Dt); UpdateRelics(Dt);
  if(State_->Moba->isOver()) Finish(State_->Moba->winner());
 }
}
void ACultMatchDirector::UpdateFighters(float Dt) {
 for(int I=0;I<State_->Fighters.Num();++I) {
  auto& F=State_->Fighters[I]; F.Shield=FMath::Max(0.f,F.Shield-Dt);
  if(F.Respawn>0) { F.Respawn-=Dt; if(F.Respawn<=0) SpawnFighter(I); continue; }
  if(!F.Pawn.IsValid()) continue; auto* P=F.Pawn.Get();
  if(FVector::Dist2D(P->FeetLocation(),Base(F.Team))<3400&&State_->Time-F.LastHurt>2) P->HealMatch(P->GetMaxHealth()*.12f*Dt);
  if(P->FeetLocation().Z<(Mode()==ECultPlayMode::Domination?-6500.f:-500.f)||FMath::Abs(P->GetActorLocation().X)>(Mode()==ECultPlayMode::Dotgoo?39000:31000)||FMath::Abs(P->GetActorLocation().Y)>(Mode()==ECultPlayMode::Dotgoo?22000:29000)) P->RelocateMatch(Base(F.Team)+FVector(F.Team?-2600:2600,0,0));
  if(F.Recall>0||F.Invoke>0) {
   if(FVector::Dist2D(P->FeetLocation(),F.ChannelOrigin)>80) { F.Recall=F.Invoke=0; P->Notify(TEXT("Channel interrupted.")); }
   else if(F.Recall>0) { F.Recall-=Dt; if(F.Recall<=0) { P->RelocateMatch(Base(F.Team)+FVector(F.Team?-2600:2600,0,0)); P->Notify(TEXT("Returned to your temple. Healing.")); } }
   else { F.Invoke+=Dt; if(F.Invoke>=20) { --F.Invokes; F.RelicMult=FMath::Min(3.f,F.RelicMult+(F.Level>=30?.38f:F.Level>=20?.23f:.12f)); F.Invoke=0; P->Notify(TEXT("Artifact invoked. Damage power increased.")); } }
  }
  if(P->IsBot()) BotThink(I,Dt);
 }
}
bool ACultMatchDirector::AbilityAvailable(ACultUlhuPlayerPawn* P,int Which,bool Choose) {
 auto* Existing=Fighter(P); if(!Existing||!CanAct(P)) return false; if(Mode()!=ECultPlayMode::Dotgoo||Which<0) return true;
 auto& F=State_->Fighters[Slot(P)];
 if(Which==2) return F.Level>=6;
 if(F.Level>=3) return true;
 if(F.FirstPick==Which) return true;
 if(F.FirstPick<0&&Choose) { F.FirstPick=Which; P->Notify(TEXT("First ability chosen. The other unlocks at level 3; R at level 6.")); return true; }
 return false;
}
void ACultMatchDirector::OnAction(ACultUlhuPlayerPawn* P) { int I=Slot(P); if(I>=0) { auto& F=State_->Fighters[I]; F.Recall=F.Invoke=0; F.LastAction=State_->Time; F.Shield=0; } }
bool ACultMatchDirector::DamageAllowed(ACultUlhuPlayerPawn* P,AActor* Source) {
 if(!CanAct(P)) return false; int I=Slot(P); if(State_->Fighters[I].Shield>0) return false;
 if(Source) { if(auto* Hero=Cast<ACultUlhuPlayerPawn>(Source)) if(Hero->GetFaction()==P->GetFaction()) return false; if(auto* Unit=Cast<ACultMatchUnit>(Source)) if(Unit->Team==P->GetFaction()) return false; }
 if(auto* Person=Cast<ACultPopulation>(Source)) if(Person->GetFaction()==P->GetFaction()) return false;
 return true;
}
void ACultMatchDirector::NoteDamage(ACultUlhuPlayerPawn* P,AActor* Source,float Actual) {
 if(Actual<=0) return; int I=Slot(P); if(I<0) return; auto& F=State_->Fighters[I]; F.LastHurt=State_->Time; F.Recall=F.Invoke=0;
 F.DamageTaken+=Actual; int From=Slot(CultCombatCredit::Hero(Source)); if(From>=0&&From!=I) { F.RecentAttackers.Add(From,State_->Time); State_->Fighters[From].DamageDone+=Actual; }
}
void ACultMatchDirector::HeroDied(ACultUlhuPlayerPawn* P,AActor* Source) {
 int I=Slot(P); if(I<0||State_->Fighters[I].Respawn>0||State_->Over) return;
 auto& Victim=State_->Fighters[I]; ++Victim.Deaths; int Killer=Slot(CultCombatCredit::Hero(Source));
 if(Killer<0) { float Latest=-100; for(auto& Hit:Victim.RecentAttackers) if(State_->Time-Hit.Value<8&&Hit.Value>Latest) { Latest=Hit.Value; Killer=Hit.Key; } }
 if(Killer>=0&&State_->Fighters[Killer].Team!=Victim.Team) {
  auto& K=State_->Fighters[Killer]; ++K.Kills;
  if(State_->Capture) State_->Capture->notePlayerKill(K.Team);
  GrantXP(Killer,CultMatchBalance::HeroKillXP(K.Level,Victim.Level));
 }
 // Eliminations must not replace capture, overtime, rally or defense messages.
 FCultMatchElimination Entry; Entry.Attacker=Killer>=0?State_->Fighters[Killer].Name:TEXT("ENVIRONMENT");
 Entry.Victim=Victim.Name; Entry.AttackerTeam=Killer>=0?State_->Fighters[Killer].Team:-1; Entry.VictimTeam=Victim.Team; Entry.Local=I==0||Killer==0; Entry.AttackerSlot=Killer; Entry.VictimSlot=I;
 if(State_->Eliminations.Num()>=4) State_->Eliminations.RemoveAt(0);
 State_->Eliminations.Add(MoveTemp(Entry));
 UE_LOG(LogTemp,Log,TEXT("[CultMatch] %s eliminated %s"),*State_->Eliminations.Last().Attacker,*Victim.Name);
 for(auto& Hit:Victim.RecentAttackers) if(Hit.Key!=Killer&&State_->Time-Hit.Value<8) { ++State_->Fighters[Hit.Key].Assists; GrantXP(Hit.Key,CultMatchBalance::HeroAssistXP); }
 Victim.RecentAttackers.Reset(); Victim.Respawn=Mode()==ECultPlayMode::Domination?5:FMath::Min(20.f,5.f+State_->Time/60); Victim.Recall=Victim.Invoke=0;
 P->SetMatchDead();
}
float ACultMatchDirector::DamageMultiplier(const ACultUlhuPlayerPawn* P) const { auto* F=Fighter(P); return F?(1.f+.02f*F->Level)*F->RelicMult:1.f; }
void ACultMatchDirector::GrantXP(int I,int Amount) {
 if(!State_||!State_->Fighters.IsValidIndex(I)||Mode()!=ECultPlayMode::Dotgoo||Amount<=0) return;
 auto& F=State_->Fighters[I]; int Old=F.Level; F.XP+=Amount; F.Level=FMath::Min(30,1+F.XP/50);
 if(F.Level>Old) { F.Invokes+=F.Level-Old; if(I==0&&F.Pawn.IsValid()) F.Pawn->Notify(FString::Printf(TEXT("LEVEL %d%s"),F.Level,F.Level>=6&&Old<6?TEXT(" | Ultimate unlocked!"):F.Level>=3&&Old<3?TEXT(" | Both Q and F unlocked!"):TEXT(""))); }
}
void ACultMatchDirector::StartRecall(ACultUlhuPlayerPawn* P) {
 if(!CanAct(P)) return; auto& F=State_->Fighters[Slot(P)];
 if(F.Recall>0) { F.Recall=0; return; } F.Invoke=0; F.Recall=8; F.ChannelOrigin=P->FeetLocation(); P->Notify(TEXT("Recalling: remain still for 8 seconds. Damage or attacking cancels."));
}
void ACultMatchDirector::Interact(ACultUlhuPlayerPawn* P) {
 if(!CanAct(P)) return; auto& F=State_->Fighters[Slot(P)];
 if(Mode()==ECultPlayMode::Dotgoo&&FVector::Dist2D(P->FeetLocation(),Base(F.Team))<3400) {
  if(F.Level<10||F.Invokes<=0) { P->Notify(TEXT("Artifact invocation requires level 10 and a level-up charge. The temple heals you automatically.")); return; }
  F.Recall=0; F.Invoke=.001f; F.ChannelOrigin=P->FeetLocation(); P->Notify(TEXT("Invoking an artifact: stay still for 20 seconds.")); return;
 }
 if(Mode()==ECultPlayMode::Dotgoo&&NearbyRelic(P)==INDEX_NONE) P->Notify(TEXT("Hold E beside a jungle relic to claim it. G recalls to your temple."));
}
void ACultMatchDirector::Ping(ACultUlhuPlayerPawn* P) {
 if(!CanAct(P)) return; const auto Hit=P->CameraAim(25000,true); if(!Hit.bBlockingHit) { P->Notify(TEXT("Aim your rally at solid ground.")); return; }
 if(!HasAuthority()) { if(auto* PC=Cast<ACultUlhuPlayerController>(P->GetController())) PC->ServerMatchAction(1,Hit.ImpactPoint); return; } PingAt(P,Hit.ImpactPoint);
}
void ACultMatchDirector::PingAt(ACultUlhuPlayerPawn* P,FVector Point) {
 if(!HasAuthority()||!CanAct(P)||Point.ContainsNaN()||FVector::Dist2D(Point,P->FeetLocation())>30000) return;
 const int32 Team=Fighter(P)->Team;
 if(Team<0||Team>=2) return;
 const auto Extent=CultBattlefieldLayout::HalfExtent(Mode()==ECultPlayMode::Dotgoo)-FVector2D(2000);
 auto& Rally=State_->Rallies[Team];
 Rally.Point=FVector(FMath::Clamp(Point.X,-Extent.X,Extent.X),FMath::Clamp(Point.Y,-Extent.Y,Extent.Y),Point.Z);
 Rally.ExpiresAt=State_->Time+12.f;
 for(const auto& F:State_->Fighters) {
  if(F.Team!=Team||!F.Pawn.IsValid()||F.Pawn->IsBot()) continue;
  F.Pawn->TeamRally_=Rally;
  F.Pawn->ForceNetUpdate();
 }
}
void ACultMatchDirector::Finish(int T) {
 if(State_->Over) return; State_->LocalMenu=false; State_->Over=true; State_->Winner=T;
 for(TActorIterator<ACultSkillAttack> It(GetWorld());It;++It) It->Destroy();
 for(auto& F:State_->Fighters) if(F.Pawn.IsValid()) { F.Pawn->GetCharacterMovement()->DisableMovement(); F.Pawn->SetActorTickEnabled(false); }
 for(auto& U:State_->Units) if(U.IsValid()) U->SetActorTickEnabled(false);
 Announce(T<0?TEXT("DRAW"):TEXT("Match complete."));
 if(auto* PC=GetWorld()->GetFirstPlayerController()) { PC->bShowMouseCursor=true; FInputModeGameAndUI Input; Input.SetHideCursorDuringCapture(false); PC->SetInputMode(Input); }
}
void ACultMatchDirector::TogglePause() {
 if(!State_||State_->Over) return;
 State_->LocalMenu=!State_->LocalMenu;
 if(auto* PC=GetWorld()->GetFirstPlayerController()) {
  PC->bShowMouseCursor=IsPaused();
  if(IsPaused()) {
   if(auto* P=Cast<ACultUlhuPlayerPawn>(PC->GetPawn())) P->CancelPendingInput();
   FInputModeGameAndUI Input;
   Input.SetHideCursorDuringCapture(false);
   PC->SetInputMode(Input);
  } else {
   FInputModeGameOnly Input;
   Input.SetConsumeCaptureMouseDown(false);
   PC->SetInputMode(Input);
  }
 }
}
void ACultMatchDirector::Rematch() {
 if(!State_||!IsOver()) return; if(!HasAuthority()) { if(auto* P=Cast<ACultUlhuPlayerPawn>(UGameplayStatics::GetPlayerPawn(this,0))) P->Notify(TEXT("Only the host can restart the room.")); return; }
 auto* G=Cast<UCultUlhuGameInstance>(GetGameInstance()); G->bPlayChosen=true; UGameplayStatics::SetGamePaused(this,false);
 if(GetNetMode()==NM_ListenServer) { GetWorld()->ServerTravel(FString::Printf(TEXT("/Game/Maps/L_DarkWilds?listen?CultProtocol=1?CultMode=%d?CultKey=%s"),int(Mode()),*G->RoomKey),true); return; }
 UGameplayStatics::OpenLevel(this,TEXT("/Game/Maps/L_DarkWilds"));
}
void ACultMatchDirector::ClickResult() {
 if(!IsOver()&&!IsPaused()) return; auto* PC=GetWorld()->GetFirstPlayerController(); FVector2D Pointer; if(!CultHUDSpace::Pointer(PC,Pointer)) return;
 if(State_->RoomCopyBounds.bIsValid&&State_->RoomCopyBounds.IsInside(Pointer)) { if(auto* G=Cast<UCultUlhuGameInstance>(GetGameInstance())) G->CopyRoomCode(); return; }
 for(int I=0;I<State_->ResultButtons.Num();++I) if(State_->ResultButtons[I].IsInside(Pointer)) {
  if(IsPaused()&&I==0) TogglePause();
  else if(IsOver()&&I==0) Rematch();
  else if(auto* G=Cast<UCultUlhuGameInstance>(GetGameInstance())) G->LeaveCompetitiveMatch(); return;
 }
}
FString ACultMatchDirector::Hint(const ACultUlhuPlayerPawn* P) const {
 auto* F=Fighter(P); if(!F) return FString();
 if(F->Respawn>0) return FString::Printf(TEXT("Reforming at your temple in %.0fs"),FMath::CeilToFloat(F->Respawn));
 if(State_->Warmup>0) return FString::Printf(TEXT("BATTLE STARTS IN %.0f"),FMath::CeilToFloat(State_->Warmup));
 if(F->Recall>0) return FString::Printf(TEXT("RECALLING  %.1fs | Movement or damage cancels"),F->Recall);
 if(F->Invoke>0) return FString::Printf(TEXT("INVOKING ARTIFACT  %.0f%%"),F->Invoke/20*100);
 if(Mode()==ECultPlayMode::Domination) { const auto Route=CultDominationArt::RouteHint(P->FeetLocation()); if(!Route.IsEmpty()) return Route; }
 if(Mode()==ECultPlayMode::Domination) return TEXT("Hold the central seal +1/s | Hero kills +5 | G recall | ALT + click rally");
 for(TActorIterator<ACultJungleCamp> It(GetWorld());It;++It) if(FVector::Dist2D(P->FeetLocation(),It->GetActorLocation())<3500&&FMath::Abs(P->FeetLocation().Z-It->GetActorLocation().Z)<800) {
  if(It->Resetting()) return It->Title()+TEXT(" is resetting | Return to the plateau to fight");
  if(It->RespawnRemaining()>0) return FString::Printf(TEXT("%s returns in %.0fs"),*It->Title(),FMath::CeilToFloat(It->RespawnRemaining()));
  return FString::Printf(TEXT("%s | +%d XP | Dodge its committed swing; stay on the plateau"),*It->Title(),It->RewardXP());
 }
 if(F->Level<3&&F->FirstPick<0) return TEXT("CHOOSE YOUR FIRST ABILITY: press Q or F | Clear waves to level up");
 return TEXT("Push all three lanes | Six lane wards > nexus ward > god | G recall | E invoke");
}
