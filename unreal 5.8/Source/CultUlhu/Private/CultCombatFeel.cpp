#include "CultUlhuPlayerPawn.h"
#include "CultCombatAudio.h"
#include "CultAbilityFX.h"
#include "CultMatchDirector.h"
#include "CultSkillAttack.h"
#include "CultBlastFX.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/GameStateBase.h"
#include "combat/CrowdControl.h"

float ACultUlhuPlayerPawn::ControlEscapeFraction() const
{
 if(bMatchDead_||Control_.Stop||Control_.Stun||Control_.Fear||OwnerControl_.HardControlReadyAt<=0) return 0;
 const auto* State=GetWorld()->GetGameState();
 if(!HasAuthority()&&!State) return 0;
 const double Now=HasAuthority()?GetWorld()->GetTimeSeconds():State->GetServerWorldTimeSeconds();
 const double Left=OwnerControl_.HardControlReadyAt-Now;
 constexpr double Window=cultulhu::HardControlRecovery::escapeSeconds;
 // Before the first projection tick the hit can be accepted but not yet displayed.
 return Left>0&&Left<=Window?float(Left/Window):0.f;
}

void ACultUlhuPlayerPawn::RecordCombatHit(AActor* Target,FVector Point,float Damage,bool Killed)
{
 if(!HasAuthority()||!FMath::IsFinite(Damage)||Damage<=0) return;
 MarkCombat();
 if(IsBot()) return;
 // Keep a stable grouping key even if the victim is destroyed before delivery.
 const uint32 Id=Target?Target->GetUniqueID():0;
 if(GetNetMode()!=NM_Standalone&&!IsLocallyControlled()) {
  if(GetController()) ClientCombatHit(IsValid(Target)&&Target->GetIsReplicated()?Target:nullptr,Id,Point,Damage,Killed);
  return;
 }
 ClientCombatHit_Implementation(Target,Id,Point,Damage,Killed);
}

void ACultUlhuPlayerPawn::ClientCombatHit_Implementation(AActor* Target,uint32 Id,FVector_NetQuantize Point,float Damage,bool Killed)
{
 if(!FMath::IsFinite(Damage)||Damage<=0) return;
 HitConfirmTime_=FMath::Max(HitConfirmTime_,Killed?.28f:.15f);
 if(Killed) KillConfirmTime_=.45f;
 CombatFocus_=Target; CombatFocusTime_=2.5f;
 bool Combined=false;
 for(auto& R:ImpactTexts_) if(R.TargetId==Id&&R.Age<.09f) { R.Amount+=Damage; R.Killed|=Killed; Combined=true; break; }
 if(!Combined) { if(ImpactTexts_.Num()>=8) ImpactTexts_.RemoveAt(0); ImpactTexts_.Add({Point,Damage,0,Killed,Id}); }
 const float Now=GetWorld()->GetTimeSeconds();
 // An ordinary hit in the same burst must never silence the kill cue.
 if(Now>=(Killed?NextKillSound_:NextImpactSound_)) {
  PlayCultCombatCue(GetWorld(),Killed?ECultCombatCue::Kill:ECultCombatCue::Hit);
  NextImpactSound_=Now+.065f;
  if(Killed) NextKillSound_=Now+.065f;
 }
 AddCameraKick(Killed?.15f:.08f);
 auto* Flash=ACultBlastFX::SpawnBlast(GetWorld(),ECultBlastKind::HitFlash,Point,Killed?.6f:.3f,Point-GetActorLocation());
 // Kit-level confirmed damage only (including abilities), never wall contact.
 // Reuse the existing flash: no extra actor, sound, light, shake or lifetime.
 if(Flash) if(const auto* Match=ACultMatchDirector::Find(GetWorld());Match&&Match->Mode()==ECultPlayMode::Domination) {
  if(GetCharacterId()==TEXT("mi_go")) Flash->Tags.Add(TEXT("IntentNeedle"));
  else if(GetCharacterId()==TEXT("hastur")) Flash->Tags.Add(TEXT("IntentSign"));
 }
}
void ACultUlhuPlayerPawn::ClientControlContact_Implementation(int32 Slot,FVector_NetQuantize Point)
{
 // A control effect uses the ability's own palette, never the damage marker.
 const auto Look=CultAbilityFX::ForSlot(GetCharacterId(),Slot);
 if(Look!=CultAbilityFX::ELook::None)
  ACultAbilityFX::Spawn(GetWorld(),Look,CultAbilityFX::EEvent::Contact,Point,FVector::UpVector,135.f);
}

void ACultUlhuPlayerPawn::ConfirmEvade()
{
 if(!HasAuthority()||IsBot()) return;
 if(GetNetMode()!=NM_Standalone&&!IsLocallyControlled()) {
  if(GetController()) ClientCombatEvade();
  return;
 }
 ClientCombatEvade_Implementation();
}
void ACultUlhuPlayerPawn::ClientCombatEvade_Implementation()
{
 if(EvadeConfirmTime_<=0) PlayCultCombatCue(GetWorld(),ECultCombatCue::Evade,.18f);
 EvadeConfirmTime_=.4f;
}
void ACultUlhuPlayerPawn::ClientCombatHurt_Implementation(FVector_NetQuantize Origin,bool Directional)
{
 if(HurtFeedbackTime_<=.23f) PlayCultCombatCue(GetWorld(),ECultCombatCue::Hurt,.32f);
 HurtFeedbackTime_=.32f;
 bIncomingDirection_=Directional;
 IncomingOrigin_=Origin;
 AddCameraKick(.2f);
}

void ACultUlhuPlayerPawn::ClientAllyHeal_Implementation(float Gained,float ServerAt)
{
 if(MatchDead()||!IsLocallyControlled()) return;
 const double Now=GetWorld()->GetTimeSeconds();
 const auto* State=GetWorld()->GetGameState();
 if(!HasAuthority()&&!State) return;
 AllyHeal_.Receive(Gained,ServerAt,HasAuthority()?Now:State->GetServerWorldTimeSeconds(),Now);
}

void ACultUlhuPlayerPawn::RecordBarrierContact(bool Defending,bool Broken)
{
 if(!HasAuthority()||IsBot()||!GetController()) return;
 const float Now=GetWorld()->GetTimeSeconds();
 if(!Broken&&Now<NextBarrierCue_) return;
 NextBarrierCue_=Now+.15f;
 ClientBarrierContact(Defending,Broken);
}
void ACultUlhuPlayerPawn::ClientBarrierContact_Implementation(bool Defending,bool Broken)
{
 if(!Broken&&bBarrierBroken_&&BarrierCueTime_>0) return;
 bBarrierBroken_=Broken;
 bDefendingBarrier_=Defending;
 BarrierCueTime_=Broken?.65f:.35f;
 PlayCultCombatCue(GetWorld(),Broken?ECultCombatCue::Shatter:ECultCombatCue::Barrier,Broken?.28f:.16f);
}

void ACultUlhuPlayerPawn::TickCombatFeedback(float Dt)
{
 BarrierCueTime_=FMath::Max(0.f,BarrierCueTime_-Dt);
 HitConfirmTime_=FMath::Max(0.f,HitConfirmTime_-Dt);
 for(auto& R:ImpactTexts_) R.Age+=Dt;
 ImpactTexts_.RemoveAll([](const FCultImpactText& R){return R.Age>.85f;});
 KillConfirmTime_=FMath::Max(0.f,KillConfirmTime_-Dt); HurtFeedbackTime_=FMath::Max(0.f,HurtFeedbackTime_-Dt);
 EvadeConfirmTime_=FMath::Max(0.f,EvadeConfirmTime_-Dt); CombatFocusTime_=FMath::Max(0.f,CombatFocusTime_-Dt);
}
void ACultUlhuPlayerPawn::TickCombatFeel(float Dt)
{
 if(Control_.Stop||Control_.Stun||Control_.Fear||IsRmbHeld()) { MeleeBuffer_=0; return; }
 if(auto* PC=Cast<APlayerController>(GetController())) if(PC->bShowMouseCursor) { MeleeBuffer_=0; return; }
 if(MeleeBuffer_>0) {
  // Consume at readiness before subtracting the frame, so an edge on a slow frame is not lost.
  if(SmashCooldown_<=0&&!IsSwinging()) { MeleeBuffer_=0; Smash(); }
  else MeleeBuffer_=FMath::Max(0.f,MeleeBuffer_-Dt);
 }
}
