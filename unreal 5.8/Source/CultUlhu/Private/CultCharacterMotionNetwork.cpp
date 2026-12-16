#include "CultUlhuPlayerPawn.h"
#include "CultCharacterModel.h"
#include "CultAbilityFX.h"
#include "CultCombatAudio.h"
#include "GameFramework/GameStateBase.h"
#include "TimerManager.h"

void ACultUlhuPlayerPawn::MulticastMotionCue_Implementation(uint8 Kind,float Seconds) {
 if(!FMath::IsFinite(Seconds)||Seconds<=0||Seconds>5) return;
 if(Kind==3) { ACultCharacterModel::Cue(this,TEXT("hit"),Seconds); return; }
 if(Kind!=1&&Kind!=2) return;
 if(Kind==1) ACultAbilityFX::CancelMuzzleCharge(this);
 AttackPlayback_=HeldAttack_;
 ACultCharacterModel::Cue(this,Kind==1?TEXT("dash"):TEXT("taunt"),Seconds);
}

void ACultUlhuPlayerPawn::PlayAttackMotion(CultAttackMotion::EMove Move,float Contact,float Seconds,uint8 Variant) {
 if(!HasAuthority()||IsActorBeingDestroyed()) return;
 const auto* State=GetWorld()->GetGameState();
 const float Now=State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();
 MulticastAttackMotion(uint8(Move),Variant,Contact,Seconds,Now);
}

void ACultUlhuPlayerPawn::MulticastAttackMotion_Implementation(uint8 Move,uint8 Variant,float Contact,float Seconds,float ServerStart) {
 using namespace CultAttackMotion;
 if(Move>=uint8(EMove::Count)||!FMath::IsFinite(Contact)||!FMath::IsFinite(Seconds)||!FMath::IsFinite(ServerStart)) return;
 if(Contact<0||Seconds<.12f||Seconds>5||Contact>Seconds-.06f) return;
 const float Now=GetWorld()->GetTimeSeconds();
 const auto* State=GetWorld()->GetGameState();
 const float Age=State&&!HasAuthority()?FMath::Max(0.f,float(State->GetServerWorldTimeSeconds()-ServerStart)):0.f;
 if(MatchDead()||!FMath::IsFinite(Age)) return;
 const auto AttackMove=EMove(Move);
 const bool ReleasesHold=AttackMove==EMove::None||AttackMove==EMove::Lower||AttackMove==EMove::RockThrow||
                         AttackMove==EMove::MinionThrow||AttackMove==EMove::WaveThrow;
 // Reliable delivery can outlive the clip. A late lift still establishes a
 // persistent pose, and an expired throw must still put that pose down.
 const bool Expired=Age>=Seconds;
 if(Expired&&!IsHold(AttackMove)) {
  if(ReleasesHold) { HeldAttack_={}; AttackPlayback_={}; }
  return;
 }
 AttackPlayback_={AttackMove,Variant,Now-Age,Contact,Seconds,AttackFrame()};
 if(IsHold(AttackMove)) HeldAttack_=AttackPlayback_;
 else if(ReleasesHold) HeldAttack_={};
 if(Expired) return;
 FString MotionRole=TEXT("attack_overlay");
 if(AttackMove==EMove::Melee) {
  MotionRole=FString::Printf(TEXT("%s%d"),(Variant&4)?TEXT("melee_back_"):TEXT("melee_"),FMath::Clamp(int32(Variant&3),1,3));
 }
 ACultCharacterModel::Cue(this,MotionRole,Seconds,Age);
 CultAbilityFX::CastCue(this,CharacterId_,Move,Contact,Age);
 if(IsLocallyControlled()&&AttackMove==EMove::Primary&&CharacterId_==TEXT("yog_sothoth")) {
  auto Kick=FTimerDelegate::CreateWeakLambda(this,[this,Began=AttackPlayback_.Began] {
   if(AttackPlayback_.Move!=CultAttackMotion::EMove::Primary||AttackPlayback_.Began!=Began||
      MatchDead()||IsDashing()||IsIncapacitated()) return;
   // A delayed packet or timer hitch must not kick the camera during recovery.
   if(GetWorld()->GetTimeSeconds()-Began>AttackPlayback_.Contact+.10f) return;
   PlayCultCombatCue(GetWorld(),ECultCombatCue::GateCannon,.33f);
   AddCameraKick(.27f);
  });
  if(Age>=Contact) Kick.ExecuteIfBound();
  else { FTimerHandle Handle; GetWorldTimerManager().SetTimer(Handle,Kick,Contact-Age,false); }
 }
}

void ACultUlhuPlayerPawn::EmitAbilityBurst(uint8 Look,uint8 Event,FVector Location,FVector Heading,float Size) {
 if(!HasAuthority()||Look==0) return;
 const auto* State=GetWorld()->GetGameState();
 const float Start=State?float(State->GetServerWorldTimeSeconds()):GetWorld()->GetTimeSeconds();
 MulticastAbilityBurst(Look,Event,Location,Heading.GetSafeNormal(),Size,Start);
}

void ACultUlhuPlayerPawn::MulticastAbilityBurst_Implementation(uint8 Look,uint8 Event,FVector_NetQuantize Location,
                                                             FVector_NetQuantizeNormal Heading,float Size,float ServerStart) {
 using namespace CultAbilityFX;
 const auto* State=GetWorld()->GetGameState();
 const float Age=State&&!HasAuthority()?float(State->GetServerWorldTimeSeconds()-ServerStart):0.f;
 ACultAbilityFX::Spawn(GetWorld(),ELook(Look),EEvent(Event),Location,Heading,Size,nullptr,0.f,Age);
}

CultAttackMotion::FFrame ACultUlhuPlayerPawn::AttackFrame() const {
 using namespace CultAttackMotion;
 if(IsIncapacitated()||Control_.Stop) return {};
 if(IsDashing()&&AttackPlayback_.Move!=EMove::Melee&&!IsHold(HeldAttack_.Move)&&!IsSurge(CharacterId_,AttackPlayback_.Move)) return {};
 const float Now=GetWorld()->GetTimeSeconds();
 const auto Active=Sample(CharacterId_,AttackPlayback_,Now);
 if(HeldAttack_.Move==EMove::None||IsHold(AttackPlayback_.Move)) return Active;
 const float UntilEnd=AttackPlayback_.Began+AttackPlayback_.Duration-Now;
 const float ReturnWeight=1.f-FMath::SmoothStep(0.f,.16f,UntilEnd);
 return Blend(Active,Sample(CharacterId_,HeldAttack_,Now),ReturnWeight);
}
