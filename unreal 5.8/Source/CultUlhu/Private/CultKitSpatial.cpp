#include "CultKitRuntime.h"
#include "CultYogPolicy.h"
#include "CultMiGoPolicy.h"
#include "CultYigFork.h"
#include "CultShoggPolicy.h"
#include "CultBorrowedFace.h"
#include "CultNodensPolicy.h"
#include "CultShubPolicy.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CultGhatanGaze.h"
#include "CultGhatanPolicy.h"
#include "CultCthulhuSlam.h"
#include "CultCthulhuPolicy.h"
#include "CultBokrugDrowned.h"
#include "CultHasturStage.h"
#include "CultHasturPolicy.h"
#include "CultSghllorMist.h"
#include "CultSghllorPolicy.h"
#include "CultSecondaryProfile.h"
#include "CultCharacterModel.h"
#include "CultAbilityFX.h"
#include "CultSkillAttack.h"
#include "CultUlhuPlayerPawn.h"
#include "CultWorldDirector.h"
#include "CultBlastFX.h"
#include "CultPopulation.h"
#include "CultMatchDirector.h"
#include "CultMatchBalance.h"
#include "CultMovementTuning.h"
#include "CultMatchUnit.h"
#include "Components/CapsuleComponent.h"
#include "combat/Attacks.h"
#include "EngineUtils.h"

namespace {
 cultulhu::Vec3 P(FVector V) { return {float(V.X/100),float(V.Z/100),float(V.Y/100)}; }
 bool BotHeavyOpportunity(ACultUlhuPlayerPawn* Owner,FVector Origin,FVector Direction,float Reach,float Radius,float HalfAngle,float Duration) {
  FCollisionQueryParams Query(SCENE_QUERY_STAT(BotHeavyOpportunity),false,Owner);
  bool NearbyEnemy=false;
  for(TActorIterator<AActor> It(Owner->GetWorld());It;++It) {
   if(ACultSkillAttack::Enemy(Owner,*It)) {
    FVector Closest;
    if(auto* Capsule=It->FindComponentByClass<UCapsuleComponent>()) {
     const float Distance=Capsule->GetClosestPointOnCollision(Origin,Closest);
     NearbyEnemy|=Distance>=0&&Distance<=Reach+Radius;
    } else {
     const FBox Bounds=It->GetComponentsBoundingBox(true);
     NearbyEnemy|=Bounds.IsValid&&FVector::DistSquared(Origin,Bounds.GetClosestPointTo(Origin))<=FMath::Square(Reach+Radius);
    }
   } else if(ACultSkillAttack::Alive(*It)) {
    // Match physical Sweep: allied living heroes/acolytes do not block the
    // attack; structures, terrain and other solid bodies still do.
    const auto* Unit=::Cast<ACultMatchUnit>(*It);
    if(::Cast<ACultUlhuPlayerPawn>(*It)||::Cast<ACultPopulation>(*It)||(Unit&&!Unit->IsStructure())) Query.AddIgnoredActor(*It);
   }
  }
  if(!NearbyEnemy) return false;
  auto Contact=[&](FVector From,FVector To) {
   TArray<FHitResult> Hits;
   Owner->GetWorld()->SweepMultiByChannel(Hits,From,To,FQuat::Identity,ECC_Visibility,FCollisionShape::MakeSphere(Radius),Query);
   for(const auto& Hit:Hits) {
    if(ACultSkillAttack::Enemy(Owner,Hit.GetActor())&&ACultSkillAttack::Clear(Owner->GetWorld(),Origin,Hit.ImpactPoint,Owner,Hit.GetActor())) return true;
    if(Hit.bBlockingHit) break;
   }
   return false;
  };
  // Sample the committed radial swing and the chords swept by its tip at
  // the attack's .012-second angular resolution. This only observes current
  // bodies/cover: movement during the original windup can still make it miss.
  const int Steps=FMath::Max(1,FMath::CeilToInt(Duration/.012f));
  FVector Previous=Origin;
  for(int I=0;I<=Steps;++I) {
   const FVector D=Direction.RotateAngleAxis(FMath::Lerp(-HalfAngle,HalfAngle,I/float(Steps)),FVector::UpVector);
   const FVector Tip=Origin+D*Reach;
   if((I>0&&Contact(Previous,Tip))||Contact(Origin+D*Radius,Tip)) return true;
   Previous=Tip;
  }
  return false;
 }
 FVector BotCommittedAim(ACultUlhuPlayerPawn* Owner,FVector Origin,FVector Aim,float Speed,float Delay,float Reach) {
  if(!Owner->IsBot()||Speed<=0) return Aim;
  auto* Target=Owner->GetBotAim(); if(!ACultSkillAttack::Enemy(Owner,Target)) return Aim;
  // Only lead the visible body the bot actually aimed at, not a stale target
  // beyond its range or an unrelated surface picked by the camera trace.
  if(FVector::Dist2D(Aim,Target->GetActorLocation())>Target->GetSimpleCollisionRadius()+100) return Aim;
  if(auto* Capsule=Target->FindComponentByClass<UCapsuleComponent>()) if(FMath::Abs(Aim.Z-Target->GetActorLocation().Z)>Capsule->GetScaledCapsuleHalfHeight()+100) return Aim;
  FVector Velocity=Target->GetVelocity(); Velocity.Z=0;
  if(Velocity.SizeSquared()<2500) return Aim;
  // Limited linear observation, not a perfect intercept or knowledge of the
  // player's next input. Reversals, dashes and changes of elevation can beat it.
  float Horizon=FMath::Clamp(Delay+float(FVector::Dist(Origin,Aim))/Speed,0.f,.6f);
  FVector Predicted=Aim;
  for(int I=0;I<3;++I) {
   Predicted=Aim+(Velocity*Horizon).GetClampedToMaxSize(FMath::Min(1600.f,Reach*.6f));
   Horizon=FMath::Clamp(Delay+float(FVector::Dist(Origin,Predicted))/Speed,0.f,.6f);
  }
  return ACultSkillAttack::Clear(Owner->GetWorld(),Origin,Predicted,Owner,Target)?Predicted:Aim;
 }
}
void FCultKitRuntime::EmitCast(const cultulhu::SpellDef& S,int Slot) {
 if(auto* D=ACultWorldDirector::Find(Owner->GetWorld())) { D->CombatActivity(Owner->GetFaction()); for(auto Type:{cultulhu::EventType::SpellCast,cultulhu::EventType::AbilityCast}) { cultulhu::GameEvent E(Type); E.sourceId=Caster->id(); E.tag=Type==cultulhu::EventType::SpellCast?S.id:S.name; E.amount=Type==cultulhu::EventType::SpellCast?1.f:float(Slot); E.pos=P(Owner->FeetLocation()); D->Bus(Owner->GetFaction()).publish(E); } }
}
bool FCultKitRuntime::LaunchSpatial(const cultulhu::SpellDef& S,int Slot,FVector Aim) {
 using Shape=ACultSkillAttack::EShape;
 const float H=Owner->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*2, Body=Owner->GetCapsuleComponent()->GetScaledCapsuleRadius();
 FVector Muzzle=Owner->FeetLocation()+FVector(0,0,H*.52f)+Owner->AimRotation().Vector()*Body*.8f;
 FVector Origin=Muzzle; Shape Kind=Shape::Bolt; float Delay=.20f,Life=0,Radius=35,Reach=S.range*100,Speed=2600,Angle=45;
 const auto& Id=S.id;
 const auto* Secondary=Slot==-1&&FString(UTF8_TO_TCHAR(Id.c_str())).EndsWith(TEXT("_secondary"))?CultSecondary::Find(Def.id):nullptr;
 if(S.effectKind=="aoe_damage") { Kind=Shape::GroundDisk; Origin=Aim; Delay=Slot==2?.9f:.5f; Life=.06f; Radius=120.f; }
 if(S.effectKind=="fear_aura"||S.effectKind=="pull"||S.effectKind=="domination_summon") {
  Kind=Shape::GroundDisk; Origin=Aim; Delay=Slot==2?.85f:.55f; Life=.06f; Radius=170.f;
 }
 if(Owner->HasAuthority()&&Def.id=="shoggoths"&&Slot==0&&Id=="protoplasm_slam"&&S.effectKind=="aoe_damage"&&Kind==Shape::GroundDisk)
  if(const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());Match&&Match->Mode()==ECultPlayMode::Domination) Delay=CultShogg::Delay(FVector::Dist(Owner->FeetLocation(),Origin));
 if(S.effectKind=="heavy") { if(Def.rightClick.kind==cultulhu::HeavyAttackKind::MeleeHeavy) { Kind=Shape::Sweep; Reach+=Body; Origin=Owner->FeetLocation()+FVector(0,0,FMath::Min(H*.48f,Reach*.55f)); Radius=FMath::Clamp(H*.04f,30.f,130.f); Delay=.24f; Life=.25f; } else { Radius=Def.rightClick.kind==cultulhu::HeavyAttackKind::AcidSpit?65:40; Speed=2200; Delay=.25f; } }
 // Individual source spells keep their identity: thin fast needles, wide slow cries,
 // paired fangs, a short piercing beam, and delayed ground impacts.
 bool BankNeedle=false;
 if(Id=="nerve_needle") {
  if(const auto* Match=ACultMatchDirector::Find(Owner->GetWorld()))
   BankNeedle=Def.id=="mi_go"&&Slot==0&&Kind==Shape::Bolt&&Match->Mode()==ECultPlayMode::Domination;
  Radius=14; Speed=4800; Delay=BankNeedle?CultMiGo::NeedleWindup:.12f;
 }
 if(Id=="dream_pierce"||Id=="abyssal_harpoon") { Radius=24; Speed=3400; }
 if(Id=="tattered_shriek") { Radius=100; Speed=1800; Delay=.3f; }
 if(Id=="tidal_surge") { Radius=85; Speed=3200; Delay=.28f; }
 if(Id=="thousand_lashes") { Radius=55; Speed=3000; }
 if(Id=="temporal_lash"||Id=="gate_lash") { Radius=45; Speed=2800; }
 if(Id=="obsidian_shards") { Radius=70; Speed=2400; }
 if(Id=="serpent_strike") { Radius=28; Speed=3600; }
 if(Id=="blight_ray") { Kind=Shape::Beam; Delay=.35f; Life=.12f; Radius=25; }
 if(Id=="petrifying_gaze") { Radius=85; Speed=4300; Delay=.34f; }
 if(Id=="cylinder_stasis") { Radius=24; Speed=7800; Delay=.20f; }
 if(Id=="chitin_spike") { Radius=65; Speed=5400; Delay=.29f; }
 if(Id=="fertile_rot") { Kind=Shape::GroundDisk; Origin=Aim; Delay=.58f; Life=.06f; Radius=135.f; }
 if(Secondary) {
  using Delivery=CultSecondary::EDelivery;
  Radius=Secondary->Radius;
  Delay=Secondary->Windup;
  if(Secondary->Speed>0) Speed=Secondary->Speed;
  if(Secondary->Delivery==Delivery::Beam) { Kind=Shape::Beam; Life=.14f; }
 }
 // Only Dagon's traveling fan in Domination; other kits/modes retain their profiles.
 if(Secondary&&Def.id=="dagon") if(const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());
    Match&&Match->Mode()==ECultPlayMode::Domination) Speed=4800.f;
 if(const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());Match&&Match->Mode()==ECultPlayMode::Domination) {
  if(Id=="tidal_surge") Speed=3500.f;
  if(Secondary&&Def.id=="mother_hydra") Speed=6200.f;
 }
 if(Kind==Shape::Bolt) Speed=CultCombatTuning::PlayerProjectileSpeed(Speed);
 if(Kind==Shape::GroundDisk||Kind==Shape::Sphere||Kind==Shape::Cone) {
  Reach*=CultMovement::AbilityAreaMultiplier;
  if(Kind==Shape::Sphere||Kind==Shape::GroundDisk) Radius*=CultMovement::AbilityAreaMultiplier;
 } else if(Kind==Shape::Bolt||Kind==Shape::Beam) Radius*=1.25f;
 if(Owner->IsBot()&&Kind==Shape::Sweep) {
  FVector Committed=(Aim-Origin).GetSafeNormal(); if(Committed.IsNearlyZero()) Committed=Owner->AimRotation().Vector();
  if(!BotHeavyOpportunity(Owner,Origin,Committed,Reach,Radius,Angle,Life)) return false;
 }
 if(Owner->IsBot()&&(Kind==Shape::GroundDisk||Kind==Shape::Sphere||Kind==Shape::Cone)) {
  FVector Committed=(Aim-Origin).GetSafeNormal(); if(Committed.IsNearlyZero()) Committed=Owner->AimRotation().Vector();
  bool Useful=false;
  // Use the attack's real geometric and cover checks. Area opportunities may
  // involve a different enemy from the bot's selected aim target.
  for(TActorIterator<AActor> It(Owner->GetWorld());It;++It) if(ACultSkillAttack::Enemy(Owner,*It)) {
   if(auto* Unit=::Cast<ACultMatchUnit>(*It)) if(Unit->IsStructure()&&(S.effectKind=="pull"||S.effectKind=="fear_aura"||S.effectKind=="stun"||S.effectKind=="debuff")) continue;
   FVector Contact;
   if(ACultSkillAttack::AreaContact(Kind,Origin,Committed,Reach,Radius,Angle,*It,Contact)&&ACultSkillAttack::Clear(Owner->GetWorld(),Origin+FVector(0,0,40),Contact,Owner,*It)) { Useful=true; break; }
  }
  if(!Useful) return false;
 }
 if(Kind==Shape::Bolt&&Owner->IsBot()) {
  if(auto* Target=Owner->GetBotAim()) if(ACultSkillAttack::Enemy(Owner,Target)) if(auto* Collision=::Cast<UPrimitiveComponent>(Target->GetRootComponent())) {
   FVector Closest; const float Distance=Collision->GetClosestPointOnCollision(Origin,Closest);
   const float ContactDistance=Distance>=0?Distance:FVector::Dist(Origin,Target->GetActorLocation())-Target->GetSimpleCollisionRadius();
   if(ContactDistance>Reach+Radius+5) return false;
  }
  Aim=BotCommittedAim(Owner,Origin,Aim,Speed*CultMovement::ProjectileSpeedMultiplier,Delay,Reach);
 }
 FVector Direction=(Aim-Origin).GetSafeNormal(); if(Direction.IsNearlyZero()) Direction=Owner->AimRotation().Vector();
 LastEffectLocation=Origin;
 TWeakObjectPtr<ACultUlhuPlayerPawn> Weak(Owner);
 const int Bolts=Secondary&&Secondary->Delivery==CultSecondary::EDelivery::Fan?3:
  Id=="twin_fangs"||(Secondary&&Secondary->Delivery==CultSecondary::EDelivery::Pair)?2:1;
 const FVector Across=FVector::CrossProduct(FVector::UpVector,Direction).GetSafeNormal();
 const auto* ForkMatch=ACultMatchDirector::Find(Owner->GetWorld());
 const bool YigFork=Owner->HasAuthority()&&Def.id=="yig"&&Slot==-1&&Secondary&&Secondary->Delivery==CultSecondary::EDelivery::Pair&&Kind==Shape::Bolt&&ForkMatch&&ForkMatch->Mode()==ECultPlayMode::Domination;
 for(int I=0;I<Bolts;++I) {
  FVector Start=Bolts==2?Origin+Across*(I==0?-80.f:80.f):Origin;
  if(YigFork&&!CultYig::ForkStart(Owner,Origin,Start,Radius,Start))continue;
  const FTransform T(Start); auto* A=Owner->GetWorld()->SpawnActorDeferred<ACultSkillAttack>(ACultSkillAttack::StaticClass(),T,Owner,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn); if(!A) return false;
  A->Shape=Kind; A->Direction=Bolts==2?(Aim-Start).GetSafeNormal():Direction; A->Windup=Delay; A->Reach=Reach; A->Radius=Radius; A->Speed=Speed; A->Duration=Life>0?Life:Reach/Speed+.05f; A->HalfAngle=Angle;
  if(Bolts==3) A->Direction=Direction.RotateAngleAxis((I-1)*(Def.id=="dagon"?11.f:6.f),FVector::UpVector);
  if(Secondary&&Secondary->Delivery==CultSecondary::EDelivery::Arc) {
   A->PrimaryAim=Aim;
   A->Gravity=Def.id=="bokrug"?5900.f:Def.id=="mi_go"?2500.f:4800.f;
  }
  A->ImpactPower=(Kind==Shape::Sweep?S.effectPower*(10.f/135.f):
   FMath::Clamp(S.effectPower*.12f/Bolts,3.f,18.f))*(Kind==Shape::Sweep?CultCombatTuning::PlayerMeleeDamage:CultCombatTuning::PlayerProjectileDamage);
  A->bLimbStrike=Kind==Shape::Sweep;
  A->bNeedleBank=BankNeedle;
  if(const auto* Match=ACultMatchDirector::Find(Owner->GetWorld())) A->bTideCrest=Def.id=="dagon"&&Slot==1&&Id=="tidal_surge"&&Kind==Shape::Bolt&&Match->Mode()==ECultPlayMode::Domination;
  if(Kind==Shape::Bolt) A->ConfigureProjectileFlight(Reach,(Secondary&&Secondary->LongFlight)||Id=="nerve_needle"||Id=="dream_pierce"||Id=="abyssal_harpoon"||Id=="gate_lash");
  A->AbilityLook=uint8(CultAbilityFX::ForSlot(UTF8_TO_TCHAR(Def.id.c_str()),Slot));
  cultulhu::SpellDef HitSpell=S; HitSpell.effectPower/=Bolts;
  const bool Corrosive=Secondary&&Secondary->Corrosive;
  const TWeakObjectPtr<ACultSkillAttack> Projectile(A);
  const bool ColourFracture=Secondary&&Def.id=="sghllor"&&ACultSghllorMist::Enabled(Owner);
  const bool CurtainLane=Secondary&&Def.id=="hastur"&&ACultHasturStage::Enabled(Owner);
  A->bReportContactLane=CurtainLane;
  if(CurtainLane) A->SignalStyle=uint8(CultPrimary::ESignal::Gold);
  if(Owner->HasAuthority()&&Def.id=="yog_sothoth"&&Slot==2&&Id=="key_and_gate"&&S.effectKind=="pull"&&Kind==Shape::GroundDisk)
   if(const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());Match&&Match->Mode()==ECultPlayMode::Domination) A->SignalStyle=CultYog::GateRimSignal;
  const bool Fold=Owner->HasAuthority()&&Def.id=="yog_sothoth"&&Slot==1&&Id=="between_spaces"&&
   S.effectKind=="aoe_damage"&&Kind==Shape::GroundDisk&&ForkMatch&&ForkMatch->Mode()==ECultPlayMode::Domination;
  if(Owner->HasAuthority()&&Def.id=="ghatanothoa"&&Slot==0&&Id=="petrifying_gaze"&&S.effectKind=="stun"&&
     Kind==Shape::Bolt&&ForkMatch&&ForkMatch->Mode()==ECultPlayMode::Domination)
   A->SignalStyle=CultGhatan::GazeSignal;
  if(Owner->HasAuthority()&&Def.id=="nodens"&&Slot==1&&Id=="hunters_wake"&&S.effectKind=="aoe_damage"&&
     Kind==Shape::GroundDisk&&ForkMatch&&ForkMatch->Mode()==ECultPlayMode::Domination)
   A->SignalStyle=CultNodens::WakeSignal;
  if(Owner->HasAuthority()&&Def.id=="shub_niggurath"&&Slot==0&&Id=="brood_surge"&&S.effectKind=="domination_summon"&&
     Kind==Shape::GroundDisk&&ForkMatch&&ForkMatch->Mode()==ECultPlayMode::Domination)
   A->SignalStyle=CultShub::BroodSignal;
  if(Fold) A->SignalStyle=CultYog::RiftSignal;
  if(Slot==1&&Id=="nightmare_veil"&&S.effectKind=="fear_aura"&&Kind==Shape::GroundDisk&&CultCthulhu::Enabled(Owner))
   A->SignalStyle=CultCthulhu::NightmareSignal;
  const bool DrownedStone=Secondary&&Def.id=="bokrug"&&ACultBokrugDrowned::Enabled(Owner);
  const TSharedPtr<bool> BodyContact=DrownedStone?MakeShared<bool>(false):TSharedPtr<bool>();
  const bool TentacleSpace=Slot==0&&Id=="tentacle_slam"&&Kind==Shape::GroundDisk&&CultCthulhu::Enabled(Owner);
  A->Hit=[Weak,Projectile,HitSpell,Slot,Origin,Reach,Corrosive,ColourFracture,CurtainLane,BodyContact,TentacleSpace,Fold](AActor* Target,FVector Point) {
   if(!Weak.IsValid()) return;
   if(BodyContact.IsValid()) *BodyContact=true;
   auto Impact=HitSpell;
   if(CurtainLane&&Projectile.IsValid()) Impact.effectPower*=CultHastur::Lane(Projectile->ContactAxisDistance,Projectile->Radius,Projectile->ContactPenetrating);
   if(Fold) Impact.effectPower*=CultYog::RiftScale(float(FVector::Dist2D(Origin,Point))/Reach);
   else if(Impact.effectKind=="aoe_damage") Impact.effectPower*=1.f-.5f*FMath::Clamp(float(FVector::Dist2D(Origin,Point))/Reach,0.f,1.f);
   if(Impact.effectKind=="projectile"&&Projectile.IsValid()) Impact.effectPower*=Projectile->ProjectileDamageScale(Point);
   const bool ColourReady=ColourFracture&&ACultSghllorMist::Primed(Weak.Get(),Target);
   if(ColourFracture) Impact.effectPower*=CultSghllor::Power(ColourReady);
   if(Slot==0&&Impact.id=="petrifying_gaze"&&Impact.effectKind=="stun"&&Projectile.IsValid())
    Impact.effectPower=CultGhatan::GazeDuration(Weak.Get(),Target,Projectile->Direction,Impact.effectPower);
   const float Before=ACultSkillAttack::HealthOf(Target);
   Weak->ResolveSkillHit(Impact,Target,Impact.effectKind=="pull"?Origin:Point,Slot);
   if(Corrosive&&IsValid(Target)&&ACultSkillAttack::HealthOf(Target)<Before) Weak->ApplyPrimaryCorrosion(Target);
   if(ColourReady&&ACultSkillAttack::HealthOf(Target)<Before) ACultSghllorMist::Confirm(Weak.Get(),Target,Point);
   if(TentacleSpace) CultCthulhu::ConfirmedShove(Weak.Get(),Target,Origin,Before,ACultSkillAttack::HealthOf(Target));
  };
  if(DrownedStone) A->Impact=[Weak,BodyContact](const FHitResult& Hit) {
   if(Weak.IsValid()) ACultBokrugDrowned::Land(Weak.Get(),Hit,BodyContact.IsValid()&&*BodyContact);
  };
  if(!A->AbilityLook) {
   A->Finished=[Weak,Origin,Kind](FVector Point) {
    if(Weak.IsValid()&&Kind!=Shape::Bolt) ACultBlastFX::SpawnBlast(Weak->GetWorld(),ECultBlastKind::ShockRing,Origin,1);
   };
  }
  A->FinishSpawning(T);
  if(Def.id=="nyarlathotep"&&Slot==1&&Id=="borrowed_face"&&Kind==Shape::GroundDisk) ACultBorrowedFace::Spawn(Owner,A,Origin,Delay,Life);
 }
 const float Contact=Kind==Shape::Sweep?Delay+Life*.5f:Delay;
 const float Recovery=Slot==2?.47f:Slot<0?.36f:.31f;
 if(Kind==Shape::Sweep) {
  Owner->SwingTime_=Delay+Life;
  Owner->PlayAttackMotion(CultAttackMotion::EMove::Melee,Contact,Contact+Recovery,3);
 } else {
  uint8 CosmeticVariant=0;
  const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());
  if(Owner->HasAuthority()&&Def.id=="nodens"&&Slot==1&&Id=="hunters_wake"&&Kind==Shape::GroundDisk&&Match&&Match->Mode()==ECultPlayMode::Domination) {
   const auto* Movement=Owner->GetCharacterMovement();
   const FVector Velocity=Owner->GetVelocity().GetSafeNormal2D(),ToAim=(Aim-Owner->FeetLocation()).GetSafeNormal2D();
   const FVector Intent=Movement->GetCurrentAcceleration().GetSafeNormal2D();
   const float Base=Def.moveSpeed*100.f*FMath::Sqrt(Owner->GetActorScale3D().X)*(1.25f*CultMovement::WalkIncrease);
   // Existing F is free. This records a presentation accent, not an earned refund.
   CosmeticVariant=CultNodens::Committed(Movement->IsMovingOnGround(),Owner->IsDashing(),Owner->IsIncapacitated(),Owner->GetVelocity().Size2D(),Base,FVector::Dist2D(Aim,Owner->FeetLocation()),FMath::Max(300.f,Owner->GetSimpleCollisionRadius()*2),FVector::DotProduct(Velocity,ToAim),FVector::DotProduct(Intent,Velocity))?1:0;
  }
  Owner->PlayAttackMotion(CultAttackMotion::AbilitySlot(Slot),Contact,Contact+Recovery,CosmeticVariant);
 }
 return true;
}
void FCultKitRuntime::ResolveSpatial(cultulhu::SpellDef S,AActor* Target,FVector Point,int Slot) {
 if(!Owner->HasAuthority()||!ACultSkillAttack::Alive(Target)) return;
 if(auto* Hero=::Cast<ACultUlhuPlayerPawn>(Target)) {
  // Reject protected contacts before the mirror can move or disable a hero.
  if(auto* Match=ACultMatchDirector::Find(Owner->GetWorld());Match&&!Match->DamageAllowed(Hero,Owner)) return;
  if(Hero->IsEvading()) { Hero->ConfirmEvade(); return; }
 }
 auto* D=ACultWorldDirector::Find(Owner->GetWorld()); if(!D) return; Snapshot(); Mirror* Found=nullptr; for(auto& M:Mirrors) if(M.Actor==Target) Found=&M; if(!Found||!Found->Core->alive()) return;
 if(auto* U=::Cast<ACultMatchUnit>(Target)) if(U->IsStructure()&&(S.effectKind=="pull"||S.effectKind=="fear_aura"||S.effectKind=="stun"||S.effectKind=="debuff")) return;
 auto& T=*Found->Core; auto& B=D->Beliefs(Owner->GetFaction()); auto& Bus=D->Bus(Owner->GetFaction()); const auto& K=S.effectKind;
 bool ControlLanded=false;
 if(K=="stun"||K=="debuff"||K=="fear_aura") {
  const auto Type=K=="debuff"?cultulhu::CCType::Slow:K=="fear_aura"?cultulhu::CCType::Fear:cultulhu::CCType::Stun;
  const float Duration=Slot==1&&S.id=="nightmare_veil"&&K=="fear_aura"?
   CultCthulhu::NightmareDuration(Owner,Target,S.effectPower):S.effectPower;
  ControlLanded=Effects.apply(T.id(),Type,Duration,B,Bus);
 } else if(K=="pull") {
  const double Distance=FVector::Dist2D(Point,Target->GetActorLocation());
  double PullDistance=FMath::Min(S.effectPower*100.f,Distance);
  if(Owner->HasAuthority()&&Def.id=="yog_sothoth"&&Slot==2&&S.id=="key_and_gate")
   if(const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());Match&&Match->Mode()==ECultPlayMode::Domination) PullDistance=CultYog::Pull(Distance,S.effectPower*100.f);
  const FVector Delta=(Point-Target->GetActorLocation()).GetSafeNormal2D()*PullDistance;
  const FVector BeforePull=Target->GetActorLocation();
  Target->SetActorLocation(BeforePull+Delta,true);
  Found->BeforePosition=Target->GetActorLocation();
  ControlLanded=!Found->BeforePosition.Equals(BeforePull,.1f);
  T.setPosition(P(Found->BeforePosition));
 }
 else {
  float Base=S.effectPower;
  Base*=K=="heavy"&&Def.rightClick.kind==cultulhu::HeavyAttackKind::MeleeHeavy?CultCombatTuning::PlayerMeleeDamage:CultCombatTuning::PlayerProjectileDamage;
  if(ACultMatchDirector::IsMatch(Owner->GetWorld())) Base*=K=="domination_summon"?9.f:K=="heavy"?10.f/135.f:.12f;
  else if(K=="heavy"&&::Cast<ACultUlhuPlayerPawn>(Target)) Base*=10.f/135.f;
  const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());
  if(auto* Hero=::Cast<ACultUlhuPlayerPawn>(Target))
   Base=FMath::Min(Base,(Match?CultMatchBalance::CompetitiveBaseHealth:Hero->GetMaxHealth())*.20f);
  if(Match) Base*=Match->DamageMultiplier(Owner);
  cultulhu::CCType CC=cultulhu::CCType::Count; float Seconds=0;
  if(K=="heavy") { Seconds=Def.rightClick.ccSeconds; for(int I=0;I<4;++I) if(Def.rightClick.ccType==cultulhu::ccTypeName(static_cast<cultulhu::CCType>(I))) CC=static_cast<cultulhu::CCType>(I); }
  cultulhu::castSpell(Caster->id(),Caster->type(),T,Base,cultulhu::DamageType::Shadow,CC,Seconds,B,Bus,Effects,cultulhu::EventType::CivilianSlain,BuffMult*D->CombatMultiplier(Owner->GetFaction()));
  if(K=="heavy"&&Def.rightClick.kind==cultulhu::HeavyAttackKind::EldritchGrasp&&!(::Cast<ACultMatchUnit>(Target)&&::Cast<ACultMatchUnit>(Target)->IsStructure())) { FVector Delta=(Owner->FeetLocation()-Target->GetActorLocation())*.4f; Target->SetActorLocation(Target->GetActorLocation()+Delta,true); T.setPosition(P(Target->GetActorLocation())); Found->BeforePosition=Target->GetActorLocation(); }
 }
 LastEffectLocation=Point;
 Apply();
 if(ControlLanded&&IsValid(Target)&&!Owner->IsBot()&&Owner->GetController())
  Owner->ClientControlContact(Slot,Target->GetActorLocation());
}
