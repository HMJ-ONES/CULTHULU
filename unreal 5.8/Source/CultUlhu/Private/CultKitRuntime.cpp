#include "CultKitRuntime.h"
#include "CultHydraBrine.h"
#include "CultShoggPolicy.h"
#include "CultBokrugDrowned.h"
#include "CultHasturStage.h"
#include "CultSghllorMist.h"
#include "CultTwinAcid.h"
#include "CultSecondaryProfile.h"
#include "CultChaosShield.h"
#include "CultLeviathanWhip.h"
#include "CultAbilityFX.h"
#include "CultActorLabels.h"
#include "ProfilingDebugging/CsvProfiler.h"
CSV_DEFINE_CATEGORY(CultRuntime,true);
#include <algorithm>
#include "CultSkillAttack.h"
#include "CultMatchDirector.h"
#include "CultMatchBalance.h"
#include "CultMovementTuning.h"
#include "CultMatchUnit.h"
#include "CultUlhuGameInstance.h"
#include "CultUlhuPlayerPawn.h"
#include "CultPopulation.h"
#include "CultFeralBeast.h"
#include "CultDestructible.h"
#include "CultBlastFX.h"
#include "CultWorldDirector.h"
#include "EngineUtils.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Subsystems/CultBeliefSubsystem.h"
#include "combat/KitCaster.h"
#include "combat/Attacks.h"
#include "entities/Units.h"
#include "entities/Structures.h"

namespace { cultulhu::Vec3 CorePos(FVector P) { return {float(P.X / 100), float(P.Z / 100), float(P.Y / 100)}; }
FVector UnrealPos(cultulhu::Vec3 P) { return FVector(P.x, P.z, P.y) * 100; }
float ActorHp(AActor* A) { if(auto* U=::Cast<ACultMatchUnit>(A)) return U->IsInTransit()?0:U->GetHealth(); if(auto* B=::Cast<ACultFeralBeast>(A)) return B->IsDead()?0:B->GetHealth(); if(auto* P=::Cast<ACultPopulation>(A)) return P->GetHealth(); if(auto* B=::Cast<ACultDestructible>(A)) return B->IsDestroyed()?0:B->GetHealth(); if(auto* P=::Cast<ACultUlhuPlayerPawn>(A)) return P->GetHealth(); return 0; }
}
FCultKitRuntime::FCultKitRuntime(ACultUlhuPlayerPawn* InOwner):Owner(InOwner) {}
bool FCultKitRuntime::Initialize(const FString& Id)
{
 if(!CultCanonicalKit::Load(Id,Def)) return false;
 Primary=CultPrimary::Find(Id);
 if(Id==TEXT("nug_and_yeb")) if(const auto* M=ACultMatchDirector::Find(Owner->GetWorld());M&&M->Mode()==ECultPlayMode::Domination) Primary.Name=TEXT("Nug acid splash");
 if(ACultMatchDirector::IsMatch(Owner->GetWorld())) {
  const auto* Game=::Cast<UCultUlhuGameInstance>(Owner->GetGameInstance());
  Def.maxHp=CultMatchBalance::HeroHealth(Game->SelectedMode,Def.maxHp);
  if(Game->SelectedMode==ECultPlayMode::Domination) Cooldowns[2]=Def.rAbility.cooldownSec+5;
 }
 WorldImpact=std::make_unique<cultulhu::Entity>(cultulhu::EntityType::Building,-1,cultulhu::Vec3{},1000000000.f);
 Caster=std::make_unique<cultulhu::Entity>(cultulhu::EntityType::EldritchAvatar,Owner->GetFaction(),CorePos(Owner->FeetLocation()),Def.maxHp);
 auto Chain=cultulhu::defaultBasicFlurry(); Chain.id=Def.meleeComboId; Combo=cultulhu::ComboTracker(Chain);
 Effects.setVictimBeliefs([this](uint64_t Id)->const cultulhu::BeliefSystem* { auto* D=ACultWorldDirector::Find(Owner->GetWorld()); if(!D) return nullptr; for(auto& M:Mirrors) if(M.Core->id()==Id&&M.Actor.IsValid()&&M.Core->faction()>=0) return &D->Beliefs(M.Core->faction()); return nullptr; });
 Effects.setHardControlGate([this](uint64_t TargetId,float Duration) {
  auto* Match=ACultMatchDirector::Find(Owner->GetWorld());
  if(!Match||Match->Mode()!=ECultPlayMode::Domination) return true;
  if(!Owner->HasAuthority()) return false;
  for(const auto& M:Mirrors) if(M.Core->id()==TargetId) {
   auto* Victim=::Cast<ACultUlhuPlayerPawn>(M.Actor.Get());
   if(!Victim) return true;
   if(!Victim->Kit_||!Match->DamageAllowed(Victim,Owner)||Victim->IsEvading()) return false;
   auto& Recovery=Victim->Kit_->ControlRecovery;
   if(!Recovery.accept(Owner->GetWorld()->GetTimeSeconds(),Duration)) return false;
   Victim->OwnerControl_.HardControlReadyAt=float(Recovery.readyAt());
   return true;
  }
  return true;
 });
 Rmb=cultulhu::createRmbAbility(Def.rmbAbilityId); Stamina.value=Def.maxStamina; return true;
}
void FCultKitRuntime::Snapshot()
{
 CSV_SCOPED_TIMING_STAT(CultRuntime, KitSnapshot);
 Mirrors.erase(std::remove_if(Mirrors.begin(),Mirrors.end(),[](const Mirror& M){return !M.Actor.IsValid();}),Mirrors.end());
 Caster->setPosition(CorePos(Owner->FeetLocation()));
 TSet<AActor*> Known; for(auto& M:Mirrors) if(M.Actor.IsValid()) Known.Add(M.Actor.Get());
 for(TActorIterator<AActor> It(Owner->GetWorld());It;++It)
 {
  AActor* A=*It; if(A==Owner || ActorHp(A)<=0) continue;
  if(Known.Contains(A)) continue;
  Mirror M; M.Actor=A; const auto P=CorePos(A->GetActorLocation()); const float Hp=ActorHp(A);
  if(auto* U=::Cast<ACultMatchUnit>(A)) { if(U->IsStructure()) M.Core=std::make_unique<cultulhu::Building>(U->Team,P,Hp); else M.Core=std::make_unique<cultulhu::Creature>(U->Team,P,"lane_minion",Hp); }
  else if(auto* C=::Cast<ACultPopulation>(A)) { if(C->IsSummoned()) M.Core=std::make_unique<cultulhu::Creature>(C->GetFaction(),P,"summoned",C->GetMaxHealth()); else if(C->IsCultist()) M.Core=std::make_unique<cultulhu::Cultist>(C->GetFaction(),P,C->GetMaxHealth()); else M.Core=std::make_unique<cultulhu::Civilian>(P,C->GetMaxHealth()); }
  else if(auto* B=::Cast<ACultFeralBeast>(A)) M.Core=std::make_unique<cultulhu::Monstrosity>(-1,P,"feral",true,Hp);
  else if(auto* Structure=::Cast<ACultDestructible>(A)) M.Core=std::make_unique<cultulhu::Building>(Structure->GetFaction(),P,Hp);
  else if(auto* Rival=::Cast<ACultUlhuPlayerPawn>(A)) M.Core=std::make_unique<cultulhu::Entity>(cultulhu::EntityType::EldritchAvatar,Rival->GetFaction(),P,Rival->GetMaxHealth());
  if(M.Core) Mirrors.push_back(std::move(M));
 }
 for(auto& M:Mirrors)
 {
  if(!M.Actor.IsValid()) { M.Core->takeDamage(100000); continue; }
  const float NativeHp=ActorHp(M.Actor.Get());
  if(auto* Person=::Cast<ACultPopulation>(M.Actor.Get())) if(Person->GetFaction()!=M.Core->faction()) { if(Person->IsCultist()) M.Core=std::make_unique<cultulhu::Cultist>(Person->GetFaction(),CorePos(Person->GetActorLocation()),100.f); else M.Core=std::make_unique<cultulhu::Civilian>(CorePos(Person->GetActorLocation()),50.f); }
  M.Core->revive(NativeHp);
  // Compare against the initialized simulation value, never against a health
  // value the mirror couldn't represent. Synchronization is not a damage event.
  M.BeforeHp=M.Core->hp();
  M.BeforePosition=M.Actor->GetActorLocation(); M.Core->setPosition(CorePos(M.BeforePosition));
  if(auto* P=::Cast<ACultPopulation>(M.Actor.Get())) if(M.Core->type()==cultulhu::EntityType::Cultist) { auto* C=static_cast<cultulhu::Cultist*>(M.Core.get()); C->setDevotion(P->GetLoyalty()); C->setState(P->IsLunatic()?cultulhu::CultistState::Lunatic:cultulhu::CultistState::Loyal); }
 }
}
void FCultKitRuntime::Apply()
{
 CSV_SCOPED_TIMING_STAT(CultRuntime, KitApply);
 const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());
 const bool Domination=Match&&Match->Mode()==ECultPlayMode::Domination;
 for(auto& M:Mirrors) if(M.Actor.IsValid())
 {
  AActor* A=M.Actor.Get(); const float D=M.BeforeHp-M.Core->hp();
  if(D>0 && M.Core->faction()>=0 && M.Core->faction()!=Owner->GetFaction()) if(auto* World=ACultWorldDirector::Find(Owner->GetWorld())) World->DeclareWar(Owner->GetFaction(),M.Core->faction());
  const float NativeBefore=ActorHp(A);
  if(D>0) {
   if(auto* U=::Cast<ACultMatchUnit>(A)) U->Hurt(D,Owner);
   else if(auto* B=::Cast<ACultFeralBeast>(A)) B->ApplyDamage(D);
   else if(auto* P=::Cast<ACultPopulation>(A)) P->ReceiveAttack(D,Owner->GetFaction(),true);
   else if(auto* Building=::Cast<ACultDestructible>(A)) Building->ApplyDamage(D,LastEffectLocation,Owner->GetFaction());
   else if(auto* Pawn=::Cast<ACultUlhuPlayerPawn>(A)) {
    // Wave impacts and drops use lethal core damage for civilians. Projecting
    // that directly onto a Domination hero bypassed the arena burst budget.
    Pawn->ReceiveDamage(Domination?FMath::Min(D,18.f):D,Owner);
   }
  }
  if(D>0&&!::Cast<ACultUlhuPlayerPawn>(A)) {
   const float After=IsValid(A)?ActorHp(A):0.f;
   Owner->RecordCombatHit(A,LastEffectLocation.IsNearlyZero()?M.BeforePosition:LastEffectLocation,FMath::Clamp(NativeBefore-After,0.f,NativeBefore),After<=0);
  }
  if(D<0&&CanHeal(A)) { if(auto* P=::Cast<ACultPopulation>(A)) P->Heal(-D); if(auto* P=::Cast<ACultUlhuPlayerPawn>(A)) P->HealMatch(-D); }
  if(!IsValid(A)) continue;
  const FVector Position=UnrealPos(M.Core->position());
  if(!Position.Equals(M.BeforePosition,.1)&&!(::Cast<ACultMatchUnit>(A)&&::Cast<ACultMatchUnit>(A)->IsStructure())) A->SetActorLocation(Position,true); // Native collision also constrains held and launched bodies.
  const bool Fear=Effects.has(M.Core->id(),cultulhu::CCType::Fear);
  const bool Stop=Effects.isRooted(M.Core->id()); const float Speed=Fear?1.f:Effects.moveMultiplier(M.Core->id());
  { // Publish inactive states too, so expired effects clear independently of other casters.
 if(auto* U=::Cast<ACultMatchUnit>(A)) if(!U->IsStructure()) U->SetControlState(Stop,Fear,Speed,Owner->GetActorLocation(),Effects.has(M.Core->id(),cultulhu::CCType::Stun),Owner->GetUniqueID());
 if(auto* Pawn=::Cast<ACultUlhuPlayerPawn>(A)) Pawn->SetControlState(Stop,Fear,Speed,Owner->GetActorLocation(),Effects.has(M.Core->id(),cultulhu::CCType::Stun),Owner->GetUniqueID());
 if(auto* B=::Cast<ACultFeralBeast>(A)) B->SetControlState(Stop,Fear,Speed,Owner->GetActorLocation(),Effects.has(M.Core->id(),cultulhu::CCType::Stun),Owner->GetUniqueID());
  if(auto* P=::Cast<ACultPopulation>(A)) P->SetControlState(Stop,Fear,Speed,Owner->GetActorLocation(),Effects.has(M.Core->id(),cultulhu::CCType::Stun),Owner->GetUniqueID());
 }
 }
}
cultulhu::Entity* FCultKitRuntime::Target(float MaxRange,FVector& Aim)
{
 const FHitResult Hit=Owner->CameraAim(MaxRange); Aim=Hit.bBlockingHit?Hit.ImpactPoint:Hit.TraceEnd;
 cultulhu::Entity* Best=nullptr; float Distance=200.f;
 for(auto& M:Mirrors) if(M.Actor.IsValid() && M.Core->alive() && M.Core->faction()!=Caster->faction())
 {
  const float D=FVector::Dist(M.Actor->GetActorLocation(),Aim);
  if(M.Actor==Hit.GetActor()) { Best=M.Core.get(); Distance=D; if(M.Actor==Hit.GetActor()) break; }
 }
 return Best;
}
cultulhu::RmbContext FCultKitRuntime::Context()
{
 CSV_SCOPED_TIMING_STAT(CultRuntime, KitContext);
 auto* S=ACultWorldDirector::Find(Owner->GetWorld());
 cultulhu::RmbContext C(S->Bus(Owner->GetFaction()),Effects,S->Beliefs(Owner->GetFaction()),S->Rng(Owner->GetFaction())); C.cooldownScale=CultSecondary::CooldownMultiplier; C.caster=Caster.get(); FVector Front=Owner->AimRotation().Vector().GetSafeNormal2D()*Owner->GetCapsuleComponent()->GetScaledCapsuleRadius(); Caster->setPosition(CorePos(Owner->FeetLocation()+Front)); C.casterYaw=FMath::DegreesToRadians(float(Owner->AimRotation().Yaw));
 FVector Aim; if(auto* T=Target(2500,Aim)) C.targetedEntityId=T->id();
 for(auto& M:Mirrors) if(M.Actor.IsValid()) { if(auto* P=::Cast<ACultUlhuPlayerPawn>(M.Actor.Get())) if(P->IsEvading()) continue; if(ACultSkillAttack::Clear(Owner->GetWorld(),Owner->FeetLocation()+Front+FVector(0,0,100),M.Actor->GetActorLocation(),Owner,M.Actor.Get())) C.entities.push_back(M.Core.get()); }
 C.spatialImpact=[this](cultulhu::Vec3 From,cultulhu::Vec3 To,const cultulhu::Entity* Self)->cultulhu::Entity* {
  AActor* Source=nullptr; for(auto& M:Mirrors) if(M.Core.get()==Self) Source=M.Actor.Get();
  FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(WaveBodySweep),false,Owner); Q.AddIgnoredActor(Source);
  FCollisionShape Shape=FCollisionShape::MakeSphere(35); if(Source) if(auto* Capsule=Source->FindComponentByClass<UCapsuleComponent>()) Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
  if(!Owner->GetWorld()->SweepSingleByChannel(H,UnrealPos(From),UnrealPos(To),FQuat::Identity,ECC_Visibility,Shape,Q)) return nullptr;
  for(auto& M:Mirrors) if(M.Actor==H.GetActor()&&M.Core->alive()) { if(auto* Pawn=::Cast<ACultUlhuPlayerPawn>(M.Actor.Get())) if(Pawn->IsEvading()) return nullptr; return M.Core.get(); }
  WorldImpact->revive(1000000000.f); return WorldImpact.get();
 };
 C.waveOverlap=[this](const cultulhu::Entity& E,cultulhu::Vec3 Origin) { for(auto& M:Mirrors) if(M.Core->id()==E.id()&&M.Actor.IsValid()) { float Half=90; if(auto* Cap=M.Actor->FindComponentByClass<UCapsuleComponent>()) Half=Cap->GetScaledCapsuleHalfHeight(); const float Z=M.Actor->GetActorLocation().Z; return Z-Half<=Origin.y*100+120 && Z+Half>=Origin.y*100-50; } return false; };
 C.groundHeight=[this](cultulhu::Vec3 P) { FHitResult H; FVector V=UnrealPos(P); FCollisionQueryParams Q(SCENE_QUERY_STAT(KitGround),false,Owner); return Owner->GetWorld()->LineTraceSingleByObjectType(H,V+FVector(0,0,10000),V-FVector(0,0,20000),FCollisionObjectQueryParams(ECC_WorldStatic),Q)?float(H.ImpactPoint.Z/100):P.y; };
 return C;
}
void FCultKitRuntime::Tick(float Dt)
{
 CSV_SCOPED_TIMING_STAT(CultRuntime, KitTick);
 if(ACultBokrugDrowned::Enabled(Owner)) ACultBokrugDrowned::Get(Owner,true);
 if(ACultHasturStage::Enabled(Owner)) ACultHasturStage::Ensure(Owner);
 if(ACultSghllorMist::Enabled(Owner)) ACultSghllorMist::Get(Owner,true);
 if(ACultTwinAcid::Enabled(Owner)) ACultTwinAcid::Get(Owner,true);
 if(!Caster || !ACultWorldDirector::Find(Owner->GetWorld())) return; for(float& C:Cooldowns) C=FMath::Max(0.f,C-Dt); HeavyCooldown=FMath::Max(0.f,HeavyCooldown-Dt); BuffTime=FMath::Max(0.f,BuffTime-Dt); if(BuffTime<=0) BuffMult=1;
 if(WardTime>0) {
  WardTime=FMath::Max(0.f,WardTime-Dt);
  if(WardTime==0) Caster->clearWard();
 }
 // Check before advancing timers: the last active frame must still publish
 // cleared control state. Cast/input/contact paths take fresh snapshots themselves.
 // Keep the original RMB state machine synchronized, including its cooldown.
 const bool StatefulRmb=Rmb&&!UsesMinionThrow()&&!Owner->HoldingRock();
 const bool Synchronize=StatefulRmb||Effects.activeCount()>0;
 if(Synchronize) Snapshot();
 Effects.tick(Dt); TickMinionThrow(Dt); TickRock(); TickCorrosion(Dt);
 if(StatefulRmb) { auto C=Context(); float Remaining=Dt; while(Remaining>0) { const float Step=FMath::Min(.016f,Remaining); Rmb->update(C,Step); Remaining-=Step; } UpdateDominationPose(); }
 if(Synchronize) Apply();
}
FCultCastArea FCultKitRuntime::CastArea(int Slot) const
{
 FCultCastArea Area;
 if(Slot<0||Slot>3) return Area;
 float Radius;
 bool Shield=false,Shell=false;
 if(Slot==3) {
  const auto* Secondary=CultSecondary::Find(Def.id);
  if(!Secondary||Secondary->Delivery!=CultSecondary::EDelivery::Disk) return Area;
  Radius=Secondary->Reach;
 } else {
  const auto& Spell=Slot==0?Def.qAbility:Slot==1?Def.fAbility:Def.rAbility;
  const auto& Kind=Spell.effectKind;
  Shell=Kind=="shell_shield";
  Shield=Kind=="chaos_shield"||Shell;
  if(!Shield&&Kind!="summon"&&Kind!="aoe_damage"&&Kind!="fear_aura"&&Kind!="pull"&&Spell.id!="fertile_rot") return Area;
  Radius=Spell.range*100.f;
 }
 Area.Slot=Slot;
 Area.Radius=Radius*CultMovement::AbilityAreaMultiplier;
 FHitResult Aim=Owner->CameraAim();
 if(Shield&&Owner->IsBot()&&IsValid(Owner->GetBotAim())) {
  const FVector Feet=Owner->FeetLocation();
  const FVector Toward=Owner->GetBotAim()->GetActorLocation()-Feet;
  const FVector Desired=Feet+Toward.GetSafeNormal2D()*FMath::Clamp(Toward.Size2D()*.52,850.0,3600.0);
  FCollisionQueryParams Query(SCENE_QUERY_STAT(ChaosShieldGround),false,Owner);
  Aim=FHitResult();
  Owner->GetWorld()->LineTraceSingleByObjectType(Aim,Desired+FVector(0,0,500),Desired-FVector(0,0,1100),
   FCollisionObjectQueryParams(ECC_WorldStatic),Query);
 }
 Area.Center=Aim.ImpactPoint;
 const float CastDistance=Shield?Radius:18000.f;
 const FVector CastOrigin=Shield?Owner->FeetLocation():Owner->GetActorLocation();
 Area.OutOfRange=Aim.bBlockingHit&&FVector::DistSquared(CastOrigin,Area.Center)>
  FMath::Square(CastDistance+Owner->GetSimpleCollisionRadius());
 // A wall is not a cast floor. An actor hit can still anchor a disk at
 // crosshair height, including on a ledge or during a jump.
 const bool Surface=Aim.bBlockingHit&&(Aim.ImpactNormal.Z>(Shield?.65f:.35f)||(!Shield&&ACultSkillAttack::Alive(Aim.GetActor())));
 Area.Valid=Surface&&!Area.OutOfRange;
 if(Shield) {
  Area.Radius=ACultChaosShield::HalfWidth;
  Area.ShieldNormal=(Area.Center-Owner->FeetLocation()).GetSafeNormal2D();
  if(Area.ShieldNormal.IsNearlyZero()) Area.ShieldNormal=Owner->AimRotation().Vector().GetSafeNormal2D();
  if(Area.ShieldNormal.IsNearlyZero()) Area.ShieldNormal=Owner->GetActorForwardVector().GetSafeNormal2D();
  Area.Valid&=!ACultSkillAttack::Alive(Aim.GetActor());
  Area.ShieldHeight=Shell?Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*1.56f:ACultChaosShield::Height;
  if(Shell&&Area.Valid) {
   const FTransform Placement=Area.ShieldTransform();
   FCollisionQueryParams Query(SCENE_QUERY_STAT(AbyssalShellPlacement),false,Owner);
   Area.ShellBlocked=FVector::Dist2D(Owner->FeetLocation(),Area.Center)<Owner->GetSimpleCollisionRadius()+120||
    Owner->GetWorld()->OverlapBlockingTestByChannel(Placement.GetLocation(),Placement.GetRotation(),ECC_Pawn,
     FCollisionShape::MakeBox(FVector(70,Area.Radius,Area.ShieldHeight*.5f)),Query);
   Area.Valid=!Area.ShellBlocked;
  }
 }
 return Area;
}
bool FCultKitRuntime::Cast(int Slot)
{
 // Invalid placement, failed spawns and empty heals must preserve protection and channels.
 if(!Owner->HasAuthority()||!TryCast(Slot)) return false;
 if(auto* Match=ACultMatchDirector::Find(Owner->GetWorld())) Match->OnAction(Owner);
 return true;
}
bool FCultKitRuntime::TryCast(int Slot)
{
 if(auto* M=ACultMatchDirector::Find(Owner->GetWorld())) if(!M->AbilityAvailable(Owner,Slot,false)) return false;
 if(!ACultWorldDirector::Find(Owner->GetWorld()) || !Caster || Slot<0 || Slot>2 || Cooldowns[Slot]>0) return false;
 cultulhu::SpellDef S=Slot==0?Def.qAbility:Slot==1?Def.fAbility:Def.rAbility;
 const FCultCastArea Area=CastArea(Slot);
 if(Area.Slot!=INDEX_NONE&&!Area.Valid) {
  Owner->Notify(Area.ShellBlocked?TEXT("Shell needs clear ground ahead."):Area.OutOfRange?TEXT("Target out of range. Aim at a closer surface."):TEXT("Aim at a solid surface."));
  return false;
 }
 if(auto* M=ACultMatchDirector::Find(Owner->GetWorld())) {
  if(M->Mode()==ECultPlayMode::Domination&&S.effectKind=="summon") {
   auto Surge=S; Surge.effectKind="domination_summon";
   if(!LaunchSpatial(Surge,Slot,Area.Center)) return false;
   Owner->MarkCombat(); Cooldowns[Slot]=S.cooldownSec; EmitCast(S,Slot); return true;
  }
 }
 if(S.effectKind=="heal") return CastHeal(S,Slot);
 if(S.effectKind=="leviathan_whip") {
  const FTransform Transform(Owner->GetActorTransform());
  auto* Whip=Owner->GetWorld()->SpawnActorDeferred<ACultLeviathanWhip>(ACultLeviathanWhip::StaticClass(),Transform,Owner,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
  if(!Whip) return false;
  if(Leviathan.IsValid()) Leviathan->Destroy();Leviathan=Whip;
  Whip->FinishSpawning(Transform);Whip->AttachToActor(Owner,FAttachmentTransformRules::KeepWorldTransform);
  Cooldowns[Slot]=S.cooldownSec;Owner->MarkCombat();Owner->PlayAttackMotion(CultAttackMotion::EMove::R,.25f,.8f);
  Owner->Notify(TEXT("Leviathan 12s: LMB crack + poison | RMB alternating sweep +25% buildup"));EmitCast(S,Slot);return true;
 }
 if(S.effectKind=="chaos_shield"||S.effectKind=="shell_shield") {
  const bool Shell=S.effectKind=="shell_shield";
  const FTransform Transform=Area.ShieldTransform();
  auto* Shield=Owner->GetWorld()->SpawnActorDeferred<ACultChaosShield>(
   ACultChaosShield::StaticClass(),Transform,Owner,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
  if(!Shield) return false;
  Shield->Initialize(Owner->GetFaction(),S.effectPower);
  if(Shell) Shield->MakeShell(Area.ShieldHeight);
  if(!Shell&&Def.id=="rhan_tegoth"&&Slot==0&&S.id=="fossil_veil") Shield->ConfigureFossilVeil(Area.Center);
  Shield->FinishSpawning(Transform);
  if(ChaosShield.IsValid()) ChaosShield->Destroy();
  ChaosShield=Shield;
  Cooldowns[Slot]=S.cooldownSec;
  LastEffectLocation=Area.Center;
  Owner->PlayAttackMotion(CultAttackMotion::AbilitySlot(Slot),0,.52f);
  EmitCast(S,Slot);
  return true;
 }
 if(S.effectKind=="projectile"||S.effectKind=="aoe_damage"||S.effectKind=="stun"||S.effectKind=="debuff"||S.effectKind=="fear_aura"||S.effectKind=="pull") {
  const FVector Point=Area.Slot!=INDEX_NONE?Area.Center:Owner->CameraAim().ImpactPoint;
  if(!LaunchSpatial(S,Slot,Point)) return false;
  Owner->MarkCombat(); Cooldowns[Slot]=S.cooldownSec; EmitCast(S,Slot); return true;
 }
 Snapshot(); FVector Aim=Area.Center; auto* T=Target(25000,Aim);
 if(Area.Slot!=INDEX_NONE) Aim=Area.Center;
 std::vector<cultulhu::Entity*> Foes;
 for(auto& M:Mirrors) if(M.Actor.IsValid() && M.Core->alive() && M.Core->faction()!=Caster->faction()) Foes.push_back(M.Core.get());
 TArray<FVector> SummonPoints;
 int Count=0; for(TActorIterator<ACultPopulation> It(Owner->GetWorld());It;++It) ++Count;
 if(S.effectKind=="summon") {
  if(Count+int(S.effectPower)>512) { Owner->Notify(TEXT("No room for the complete summon")); return false; }
  for(int I=0;I<int(S.effectPower);++I) {
   bool Placed=false;
   for(int Try=0;Try<24;++Try) { const float A=FMath::FRand()*2*PI; const float R=Try==23?0.f:FMath::FRand()*Area.Radius; FVector P=Aim+FVector(FMath::Cos(A)*R,FMath::Sin(A)*R,0); FHitResult H; FCollisionQueryParams Q(SCENE_QUERY_STAT(KitSummonPlan),false,Owner);
    // Begin near the aimed surface, so a cavern ceiling cannot replace its floor.
    if(Owner->GetWorld()->LineTraceSingleByObjectType(H,P+FVector(0,0,200),P-FVector(0,0,20000),FCollisionObjectQueryParams(ECC_WorldStatic),Q)&&H.ImpactNormal.Z>.65f) { SummonPoints.Add(H.ImpactPoint); Placed=true; break; }
   }
   if(!Placed) { Owner->Notify(TEXT("No safe ground for the complete summon")); return false; }
  }
 }
 auto* Core=ACultWorldDirector::Find(Owner->GetWorld());
 const bool CompetitiveWard=S.effectKind=="shield"&&ACultMatchDirector::IsMatch(Owner->GetWorld());
 if(S.effectKind=="shield") {
  Caster->clearWard();
  if(CompetitiveWard) S.effectPower=FMath::Min(S.effectPower,CultMatchBalance::CompetitiveBaseHealth*.18f);
 }
 auto Result=cultulhu::castKitSpell(S,*Caster,T,Foes,Core->Beliefs(Owner->GetFaction()),Core->Bus(Owner->GetFaction()),Effects,BuffMult*Core->CombatMultiplier(Owner->GetFaction()),Slot);
 if(CompetitiveWard&&Result.ok) {
  WardTime=4.f;
  Owner->Notify(FString::Printf(TEXT("%s: %.0f shield for 4s"),UTF8_TO_TCHAR(S.name.c_str()),Ward()));
 } else Owner->Notify(UTF8_TO_TCHAR(Result.message.c_str()));
 if(!Result.ok) return false;
 Owner->MarkCombat();
 Core->CombatActivity(Owner->GetFaction());
 Cooldowns[Slot]=S.cooldownSec;
 const bool Self=S.effectKind=="buff"||S.effectKind=="shield";
 LastEffectLocation=Self?Owner->FeetLocation():Aim;
 const auto Look=CultAbilityFX::ForSlot(UTF8_TO_TCHAR(Def.id.c_str()),Slot);
 if(Result.buffSeconds>0) { BuffTime=Result.buffSeconds; BuffMult=Result.buffMult; }
 for(const auto& Summon:Result.summons) for(int I=0;I<Summon.second && Count<512;++I,++Count)
 {
  FActorSpawnParameters Spawn; Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
  if(auto* Unit=Owner->GetWorld()->SpawnActor<ACultPopulation>(SummonPoints[I]+FVector(0,0,100),FRotator::ZeroRotator,Spawn)) { Unit->SetOwner(Owner); Unit->SummonTo(Owner->GetFaction()); if(ACultMatchDirector::IsMatch(Owner->GetWorld())) Unit->SetLifeSpan(Def.id=="shub_niggurath"?37.5f:30.f); CultActorLabels::Set(Unit,UTF8_TO_TCHAR(Summon.first.c_str())); Unit->Tags.Add(FName(UTF8_TO_TCHAR(Summon.first.c_str()))); Unit->SetAttackOrder(true);
   Owner->EmitAbilityBurst(uint8(Look),uint8(CultAbilityFX::EEvent::Arrival),SummonPoints[I],Owner->AimRotation().Vector(),230.f);
  }
 }
 Apply();
 Owner->PlayAttackMotion(CultAttackMotion::AbilitySlot(Slot),0.f,Slot==2?.75f:.57f);
 if(S.effectKind!="summon") {
  const float Size=FMath::Clamp(Owner->GetSimpleCollisionRadius()*.98f,190.f,920.f);
  Owner->EmitAbilityBurst(uint8(Look),uint8(CultAbilityFX::EEvent::Release),LastEffectLocation,Owner->AimRotation().Vector(),Size);
 }
 return true;
}
bool FCultKitRuntime::HasAimedSecondary() const { return !ACultTwinAcid::Enabled(Owner)&&!ACultLeviathanWhip::Find(Owner)&&CultSecondary::Find(Def.id)!=nullptr; }

FString FCultKitRuntime::HeavyHint() const
{
 if(ACultTwinAcid::Enabled(Owner)) {auto* Acid=ACultTwinAcid::Get(Owner);return Acid?Acid->Hint():TEXT("RMB inhale  0/6");}
 if(ACultLeviathanWhip::Find(Owner)) return TEXT("RMB Leviathan sweep | 25% poison buildup");
 if(!HasAimedSecondary()) return MinionThrowHint();
 if(HeavyCooldown>0) return FString::Printf(TEXT("RMB  %.0fs"),FMath::CeilToFloat(HeavyCooldown));
 return FString::Printf(TEXT("RMB  %s"),UTF8_TO_TCHAR(CultSecondary::Find(Def.id)->Name));
}

void FCultKitRuntime::CancelHeavyHold()
{
 // A normal release can cast a secondary or throw a lifted unit.
 if(WhipHeavyHeld) { WhipHeavyHeld=false; return; }
 if(HasAimedSecondary()) return;
 if(UsesMinionThrow()&&HeldMinion.IsValid()) { CancelMinionThrow(); return; }
 Heavy(false);
}

void FCultKitRuntime::Heavy(bool Press)
{
 if(ACultTwinAcid::Enabled(Owner)) {if(auto* Acid=ACultTwinAcid::Get(Owner,true)) Acid->Collect(Press);return;}
 if(!Press&&WhipHeavyHeld) {WhipHeavyHeld=false;return;}
 if(auto* Whip=ACultLeviathanWhip::Find(Owner)) {if(Press) {WhipHeavyHeld=true;Whip->Strike(true);}return;}
 if(const auto* Secondary=CultSecondary::Find(Def.id)) {
  if(Press||HeavyCooldown>0||!Caster||Owner->IsIncapacitated()||Owner->IsSwinging()||
     !ACultWorldDirector::Find(Owner->GetWorld())) return;
  auto* Match=ACultMatchDirector::Find(Owner->GetWorld());
  if(Match&&!Match->CanAct(Owner)) return;
  const auto Area=CastArea(3);
  if(Area.Slot==3&&!Area.Valid) {
   Owner->Notify(Area.OutOfRange?TEXT("Target out of range"):TEXT("Aim at a surface"));
   return;
  }
  cultulhu::SpellDef S;
  S.id=std::string(Secondary->Id)+"_secondary";
  S.name=Secondary->Name;
  S.effectKind=Area.Slot==3?"aoe_damage":"projectile";
  S.effectPower=Secondary->Damage;
  S.range=Secondary->Reach/100.f;
  if(!LaunchSpatial(S,-1,Area.Slot==3?Area.Center:Owner->CameraAim().ImpactPoint)) return;
  if(Match) Match->OnAction(Owner);
  Owner->MarkCombat();
  HeavyCooldown=CultSecondary::Cooldown(Secondary->Cooldown);
  if(!Owner->IsBot()&&!Owner->IsLocallyControlled()) Owner->ClientAbilityCommitted(3,HeavyCooldown);
  EmitCast(S,-1);
  return;
 }
 if(UsesMinionThrow()&&MinionThrowInput(Press)) return;
 if(RockInput(Press)||UsesMinionThrow()) return;
 if(!Caster || !ACultWorldDirector::Find(Owner->GetWorld())) return; if(Press) Owner->MarkCombat(); Snapshot(); auto C=Context();
 if(Rmb) {
  if(!Press) { Rmb->onRelease(C); Apply(); UpdateDominationPose(); return; }
  if(HeavyCooldown>0||!Rmb->ready()) return;
  if(C.targetedEntityId) { cultulhu::SpellDef S; S.id="wave_direct"; S.name=Def.rightClick.name; S.effectKind="projectile"; S.effectPower=110; S.range=25; if(LaunchSpatial(S,-1,Owner->CameraAim().ImpactPoint)) { EmitCast(S,-1); HeavyCooldown=CultSecondary::Cooldown(7.f); if(!Owner->IsBot()&&!Owner->IsLocallyControlled()) Owner->ClientAbilityCommitted(3,HeavyCooldown); } }
  else { C.targetedEntityId=0; Rmb->onPress(C); if(!Rmb->ready()) { HeavyCooldown=CultSecondary::Cooldown(Rmb->cooldownSec()); if(!Owner->IsBot()&&!Owner->IsLocallyControlled()) Owner->ClientAbilityCommitted(3,HeavyCooldown); } Apply(); UpdateDominationPose(); }
  return;
 }
}
bool FCultKitRuntime::LeftClick()
{
 if(ACultTwinAcid::Enabled(Owner)) return false;
 if(auto* Whip=ACultLeviathanWhip::Find(Owner)) {Whip->Strike(false);return true;}
 if(Owner->HoldingRock()) { ReleaseRock(); return true; }
 if(UsesMinionThrow()) { if(HeldMinion.IsValid()&&HeldMinion->IsHeldBy(Owner)) { ThrowOnReady=true; if(HoldTime>=.3f) LaunchMinion(); return true; } return false; }
 if(!Rmb || !Owner->IsRmbHeld() || !ACultWorldDirector::Find(Owner->GetWorld())) return false; Snapshot(); auto C=Context(); Rmb->onLeftClick(C); Apply(); UpdateDominationPose(); return true;
}
void FCultKitRuntime::UpdateDominationPose() {
 using State=cultulhu::AnimationState;
 using Move=CultAttackMotion::EMove;
 const auto Next=Rmb->suggestedCasterState();
 if(Next==DominationPose) return;
 const auto Previous=DominationPose;
 DominationPose=Next;
 if(Next==State::CastWave) Owner->PlayAttackMotion(Move::Wave,0,.66f);
 else if(Next==State::Levitate) Owner->PlayAttackMotion(Move::WaveHold,.27f,.72f);
 else if(Next==State::Launch) Owner->PlayAttackMotion(Move::WaveThrow,0,.62f);
 else if(Previous==State::Levitate) Owner->PlayAttackMotion(Move::Lower,.11f,.44f);
}
void FCultKitRuntime::Mouse(float X,float Y) { if(Rmb && !UsesMinionThrow() && !Owner->HoldingRock() && Caster && ACultWorldDirector::Find(Owner->GetWorld())) { auto C=Context(); Rmb->onMouseMove(C,X,Y); } }
float FCultKitRuntime::Damage(float Amount) { if(Caster) Caster->takeDamage(Amount); return Hp(); }
void FCultKitRuntime::Heal(float Amount) { if(Caster) Caster->heal(Amount); }
FString FCultKitRuntime::Status() const
{
 return FString::Printf(TEXT("HP %.0f/%.0f | Stamina %.0f | Q %s %.0fs | F %s %.0fs | R %s %.0fs"),Hp(),Def.maxHp,Stamina.value,UTF8_TO_TCHAR(Def.qAbility.name.c_str()),Cooldowns[0],UTF8_TO_TCHAR(Def.fAbility.name.c_str()),Cooldowns[1],UTF8_TO_TCHAR(Def.rAbility.name.c_str()),Cooldowns[2]);
}

float FCultKitRuntime::BeginMelee()
{
 Owner->MarkCombat();
 if(auto* D=ACultWorldDirector::Find(Owner->GetWorld())) D->CombatActivity(Owner->GetFaction());
 MeleeRewarded=false; Combo.onLmbClick(Owner->GetWorld()->GetTimeSeconds()); const auto* Stage=Combo.stageDef();
 if(!Stage) return 1.f;
 Snapshot(); auto* Director=ACultWorldDirector::Find(Owner->GetWorld()); if(!Director) return Stage->damageMult;
 Apply(); return Stage->damageMult*Director->CombatMultiplier(Owner->GetFaction())*Director->Beliefs(Owner->GetFaction()).meleeBonus()*Director->Beliefs(Owner->GetFaction()).spellEffectiveness();
}

void FCultKitRuntime::MeleeContact(AActor* Actor) {
 const auto* Stage=Combo.stageDef(); auto* D=ACultWorldDirector::Find(Owner->GetWorld()); if(D&&!MeleeRewarded) { D->CombatActivity(Owner->GetFaction(),true); MeleeRewarded=true; } if(!Stage||!D||Stage->ccType.empty()) return; Snapshot();
 for(auto& M:Mirrors) if(M.Actor==Actor&&M.Core->alive()) for(int I=0;I<4;++I) if(Stage->ccType==cultulhu::ccTypeName(static_cast<cultulhu::CCType>(I))) Effects.apply(M.Core->id(),static_cast<cultulhu::CCType>(I),Stage->ccSeconds,D->Beliefs(Owner->GetFaction()),D->Bus(Owner->GetFaction())); Apply();
}

bool FCultKitRuntime::CanHeal(AActor* Target) const {
 if(!IsValid(Target)||ActorHp(Target)<=0) return false;
 if(auto* Hero=::Cast<ACultUlhuPlayerPawn>(Target)) return Hero->GetFaction()==Owner->GetFaction()&&!Hero->MatchDead();
 if(ACultMatchDirector::IsMatch(Owner->GetWorld())) return false;
 if(auto* Person=::Cast<ACultPopulation>(Target)) return Person->GetFaction()==Owner->GetFaction()&&(Person->IsCultist()||Person->IsSummoned());
 return false; // Wild or imprisoned beasts are not members of a cult; buildings never receive healing.
}
// Both the local card and the authoritative cast resolve their own camera hit.
// A living enemy rejects the cast. Empty ground keeps the original self heal.
AActor* ACultUlhuPlayerPawn::HealingPatient(AActor* Aimed,float Reach,bool& OutBlocked) {
 OutBlocked=false;
 AActor* Patient=IsValid(Aimed)&&ActorHp(Aimed)>0?Aimed:this;
 if(!CanHealActor(Patient)) return nullptr;
 if(Patient==this) return this;
 FVector Closest=Patient->GetActorLocation();
 if(auto* Cap=Patient->FindComponentByClass<UCapsuleComponent>())
  Cap->GetClosestPointOnCollision(GetActorLocation(),Closest);
 OutBlocked=FVector::Dist2D(GetActorLocation(),Closest)>Reach||
  !ACultSkillAttack::Clear(GetWorld(),GetActorLocation(),Patient->GetActorLocation(),this,Patient);
 return OutBlocked?nullptr:Patient;
}

bool FCultKitRuntime::CastHeal(const cultulhu::SpellDef& Spell,int Slot) {
 bool Blocked=false;
 AActor* Patient=Owner->HealingPatient(Owner->CameraAim().GetActor(),Spell.range*100.f+Owner->GetSimpleCollisionRadius(),Blocked);
 if(!Patient) {
  Owner->Notify(Blocked?TEXT("Healing target is out of reach or behind cover."):
   TEXT("Heal an allied hero. Friendly cult members also qualify in Free Roam."));
  return false;
 }
 const float Before=ActorHp(Patient);
 auto* Hero=::Cast<ACultUlhuPlayerPawn>(Patient);
 const bool UnderPressure=Owner->RecentlyInCombat()||(Hero&&Hero->RecentlyInCombat());
 const float Capacity=Hero?Hero->GetMaxHealth():100.f;
 const float Power=FMath::Min(Spell.effectPower*ACultWorldDirector::Find(Owner->GetWorld())->Beliefs(Owner->GetFaction()).healMultiplier(),
                             Capacity*(UnderPressure?.045f:.105f));
 if(Hero) Hero->HealMatch(Power);
 if(auto* Person=::Cast<ACultPopulation>(Patient)) Person->Heal(Power);
 const float Actual=ActorHp(Patient)-Before;
 if(Actual<=0) { Owner->Notify(TEXT("Target is already at full health.")); return false; }
 // No speculative reservation: the successful ally heal retains its original budget.
 const float Shared=Slot==1&&Spell.id=="brine_blessing"?CultHydra::ShareUnused(Owner,Hero,Power,Actual,UnderPressure):0.f;
 Cooldowns[Slot]=Spell.cooldownSec;
 cultulhu::GameEvent E(cultulhu::EventType::HealPerformed); E.sourceId=Caster->id(); E.amount=Actual+Shared; ACultWorldDirector::Find(Owner->GetWorld())->Bus(Owner->GetFaction()).publish(E);
 LastEffectLocation=Patient->GetActorLocation(); EmitCast(Spell,Slot);
 const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());
 // Show only this patient's actual gain. Hydra's share belongs to the caster.
 if(Match&&Match->Mode()==ECultPlayMode::Domination&&Hero&&Hero!=Owner&&!Hero->IsBot()&&Hero->GetController())
  Hero->ClientAllyHeal(Actual,Owner->GetWorld()->GetTimeSeconds());
 const bool Renewal=Slot==1&&Spell.id=="formless_rush"&&Match&&Match->Mode()==ECultPlayMode::Domination;
 Owner->PlayAttackMotion(CultAttackMotion::AbilitySlot(Slot),0,Renewal?CultShogg::RenewalDuration:.61f);
 Owner->Notify(Shared>0?FString::Printf(TEXT("%s: ally +%.0f / shared +%.0f HP"),UTF8_TO_TCHAR(Spell.name.c_str()),Actual,Shared):FString::Printf(TEXT("%s: +%.0f HP"),UTF8_TO_TCHAR(Spell.name.c_str()),Actual));
 if(Renewal) {
  // Snapshot both endpoints at acceptance. Self heals send zero length.
  const FVector Back=Owner->GetActorLocation()-Patient->GetActorLocation();
  Owner->EmitAbilityBurst(uint8(CultAbilityFX::ELook::Mend),uint8(CultAbilityFX::EEvent::Renewal),
   Patient->GetActorLocation(),Back,float(Back.Size()));
 } else {
  using Event=CultAbilityFX::EEvent;
  Event Stage=Event::Recovery;
  if(Match&&Match->Mode()==ECultPlayMode::Domination&&Slot==1) {
   if(Def.id=="yig"&&Spell.id=="coil") Stage=Event::Remedy;
   else if(Def.id=="mother_hydra"&&Spell.id=="brine_blessing") Stage=Event::Brine;
  }
  Owner->EmitAbilityBurst(uint8(CultAbilityFX::ELook::Mend),uint8(Stage),
   Patient->GetActorLocation(),FVector::UpVector,FMath::Clamp(Patient->GetSimpleCollisionRadius()*.85f,125.f,720.f));
 }
 return true;
}
