#include "CultCharacterModel.h"
#include "CultYigPolicy.h"
#include "CultShubPolicy.h"
#include "CultRhanPolicy.h"
#include "CultNodensPolicy.h"
#include "CultHydraPolicy.h"
#include "CultGhatanPolicy.h"

#include "CultFluidAnimInstance.h"
#include "CultMatchDirector.h"
#include "CultUlhuPlayerPawn.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"

void ACultCharacterModel::UpdateCombatGesture(float DeltaSeconds) {
 auto Pose=Pawn_->AttackFrame();
 const float Lateral=FVector::DotProduct(GetActorRightVector(),Pawn_->GetVelocity())/FMath::Max(1.f,WalkSpeed_);
 GuardWeight_=FMath::FInterpTo(GuardWeight_,FMath::Clamp(Lateral,-1.f,1.f),DeltaSeconds,8.f);
 if(Pawn_->IsDashing()) {
  const float Direction=FVector::DotProduct(GetActorForwardVector(),Pawn_->GetVelocity().GetSafeNormal2D());
  Pose.Body.X+=12.f*Direction;
  Pose.Body.W-=2.5f;
  Pose.Details.Y+=Direction<-.2f?14.f:7.f;
 } else if(Pawn_->GetCharacterMovement()->IsFalling()||Pawn_->GetCharacterMovement()->IsFlying()) {
  const float Lift=FMath::Clamp(Pawn_->GetVelocity().Z/FMath::Max(1.f,WalkSpeed_),-1.f,1.f);
  Pose.Body.X-=Lift*8.f;
  Pose.Details.Y+=FMath::Abs(Lift)*8.f;
 }

 uint8 Rig=0;
 if(CharacterId_==TEXT("cthulhu_avatar")) Rig=1;
 if(CharacterId_==TEXT("mi_go")) Rig=2;
 if(CharacterId_==TEXT("yog_sothoth")) Rig=3;
 if(CharacterId_==TEXT("dagon")) Rig=4;
 if(CharacterId_==TEXT("nyarlathotep")) Rig=5;
 if(CharacterId_==TEXT("shoggoths")) Rig=6;
 if(CharacterId_==TEXT("rhan_tegoth")) Rig=7;
 if(CharacterId_==TEXT("yig")) for(const auto& Part:Parts_) if(auto* Skin=Cast<USkeletalMeshComponent>(Part.Get()))
  for(int Bone=0;Bone<Skin->GetNumBones();++Bone) if(Skin->GetBoneName(Bone).ToString().ToLower().Contains(TEXT("bip001"))) {Rig=8;break;}
 const auto& Motion=Pawn_->AttackPlayback();
 const float Age=GetWorld()->GetTimeSeconds()-Motion.Began;
 const auto* Match=ACultMatchDirector::Find(GetWorld());
 const bool Domination=Match&&Match->Mode()==ECultPlayMode::Domination;
 if(Domination&&Age>=0&&Age<Motion.Duration&&Motion.Contact>0) {
  const float Gather=FMath::SmoothStep(0.f,Motion.Contact*.8f,Age)*(1-FMath::SmoothStep(Motion.Contact,Motion.Duration,Age));
  const float Release=FMath::Sin(PI*FMath::Clamp((Age-Motion.Contact)/FMath::Max(.01f,Motion.Duration-Motion.Contact),0.f,1.f));
  if(CharacterId_==TEXT("dagon")&&(Motion.Move==CultAttackMotion::EMove::Heavy||Motion.Move==CultAttackMotion::EMove::F)) {
   Pose.Limbs.X-=Gather*12;Pose.Limbs.Z-=Gather*15;Pose.Limbs.Y+=Release*8;
   Pose.Body.X-=Gather*3;Pose.Details.X-=Gather*4;
  }
 }
 if(Domination&&CharacterId_==TEXT("mother_hydra")) {
  if(StaticRest_.IsEmpty()) for(UMeshComponent* Part:Parts_) StaticRest_.Add(Part->GetRelativeTransform());
  const bool Casting=Age>=0&&Age<Motion.Duration&&(Motion.Move==CultAttackMotion::EMove::Primary||Motion.Move==CultAttackMotion::EMove::Heavy);
  const float Gather=Casting?FMath::SmoothStep(0.f,FMath::Max(.01f,Motion.Contact),Age)*(1-FMath::SmoothStep(Motion.Contact,Motion.Duration,Age)):0;
  const float Release=Casting?FMath::Sin(PI*FMath::Clamp((Age-Motion.Contact)/FMath::Max(.01f,Motion.Duration-Motion.Contact),0.f,1.f)):0;
  // The supplied creature has no verified jaw binding. Accent its existing
  // whole-mesh silhouette; first-person casting anatomy supplies the sac.
  // Blessing is instantaneous: this breath follows the heal, never delays it.
  const bool Blessing=Motion.Move==CultAttackMotion::EMove::F&&Motion.Contact==0&&Age>=0&&Age<Motion.Duration&&!Pawn_->MatchDead()&&!Pawn_->IsIncapacitated()&&!Pawn_->IsDashing()&&!Pawn_->GetCharacterMovement()->IsFalling()&&!Pawn_->GetCharacterMovement()->IsFlying();
  const auto Breath=Blessing?CultHydra::Breath(Age,Motion.Duration):CultHydra::FBreath{};
  const FTransform Gesture(FRotator(-3*Gather+2*Release-1.5f*Breath.Rise+Breath.Settle,0,0),FVector(-3*Gather,0,3*Breath.Rise),FVector(1-.025f*Gather,1+.045f*Gather+.012f*Breath.Rise,1-.025f*Gather+.008f*Breath.Rise));
  for(int I=0;I<Parts_.Num();++I) Parts_[I]->SetRelativeTransform(StaticRest_[I]*Gesture);
 }
 const bool YigVenom=Domination&&CharacterId_==TEXT("yig")&&Rig==8&&Motion.Move==CultAttackMotion::EMove::Heavy&&Age>=0&&Age<Motion.Duration&&!Pawn_->MatchDead()&&!Pawn_->IsIncapacitated()&&!Pawn_->IsDashing()&&!Pawn_->GetCharacterMovement()->IsFalling()&&!Pawn_->GetCharacterMovement()->IsFlying();
 if(YigVenom) {
  const auto Coil=CultYig::Coil(Age,Motion.Contact,Motion.Duration);
  Pose.Body.X+=-2*Coil.Gather+2*Coil.Recoil;
  Pose.Limbs.X+=-5*Coil.Gather+3*Coil.Recoil;
  Pose.Limbs.Z+=5*Coil.Gather-4*Coil.Recoil;
  Pose.Details.X+=-3*Coil.Gather+2*Coil.Recoil;
 }
 const bool Melee=Motion.Move==CultAttackMotion::EMove::Melee&&Age>=0&&Age<Motion.Duration&&!Pawn_->IsIncapacitated();
 for(UMeshComponent* Part:Parts_) {
  auto* Skin=Cast<USkeletalMeshComponent>(Part);
  auto* Anim=Skin?Cast<UCultFluidAnimInstance>(Skin->GetAnimInstance()):nullptr;
  if(!Anim) continue;
  Anim->Attack=Pose;
  Anim->CrouchWeight=CrouchBlend_;
  Anim->LateralLean=GuardWeight_;
  Anim->GestureRig=YigVenom?9:Rig; // verified Object_7 names only during Domination RMB
  Anim->MeleeStage=Melee?Motion.Variant&3:0;
  Anim->MeleeProgress=(Age-Motion.Contact)/.145f;
  Anim->MeleePitch=FMath::Clamp(FRotator::NormalizeAxis(Pawn_->AimRotation().Pitch),-53.f,45.f);
 }

 if(bOriginalOrb_&&Parts_.Num()==3) {
  // The light compresses along the firing axis, then the mist catches up.
  const double Expansion=Pose.Details.W;
  Parts_[0]->SetRelativeScale3D(Parts_[0]->GetRelativeScale3D()*FVector(1+Expansion,1-.42*Expansion,1-.42*Expansion));
  Parts_[0]->AddRelativeLocation(FVector(Pose.Body.Z,0,Pose.Body.W*.75));
  for(int32 Index=1;Index<3;++Index) {
   const double Side=Index==1?1:-1;
   Parts_[Index]->AddRelativeLocation(FVector(Pose.Body.Z*.55,Side*Pose.Details.Y*.3,Pose.Body.W*.8));
   Parts_[Index]->AddRelativeRotation(FRotator(Pose.Body.X*.6,Pose.Body.Y+Side*Pose.Details.Y,Pose.Details.Z*Side));
  }
 }

 if(Domination&&CharacterId_==TEXT("shub_niggurath")&&Motion.Move==CultAttackMotion::EMove::Q&&Motion.Contact>0&&Age>=0&&Age<Motion.Duration&&!Pawn_->MatchDead()&&!Pawn_->IsIncapacitated()&&!Pawn_->IsDashing()&&!Pawn_->GetCharacterMovement()->IsFalling()&&!Pawn_->GetCharacterMovement()->IsFlying()) {
  if(StaticRest_.IsEmpty())for(UMeshComponent* Part:Parts_)StaticRest_.Add(Part->GetRelativeTransform());
  const auto Trunk=CultShub::Trunk(Age,Motion.Contact,Motion.Duration);
  // Selected single static tree: whole-trunk opening, no fabricated bark rig.
  const FTransform Gesture(FRotator(-3*Trunk.Rise+Trunk.Settle,4*Trunk.Twist,0),FVector(0,0,3*Trunk.Rise-2*Trunk.Settle),FVector(1,1+.02f*Trunk.Rise,1+.015f*Trunk.Rise));
  for(int Index=0;Index<Parts_.Num();++Index)if(Cast<UStaticMeshComponent>(Parts_[Index]))Parts_[Index]->SetRelativeTransform(StaticRest_[Index]*Gesture);
  return;
 }
 if(Domination&&CharacterId_==TEXT("rhan_tegoth")&&Motion.Move==CultAttackMotion::EMove::Q&&Motion.Contact==0&&Age>=0&&Age<Motion.Duration&&!Pawn_->MatchDead()&&!Pawn_->IsIncapacitated()&&!Pawn_->IsDashing()&&!Pawn_->GetCharacterMovement()->IsFalling()&&!Pawn_->GetCharacterMovement()->IsFlying()) {
  if(StaticRest_.IsEmpty())for(UMeshComponent* Part:Parts_)StaticRest_.Add(Part->GetRelativeTransform());
  const float Weight=CultRhan::Hunker(Age,Motion.Duration);
  const FTransform Gesture(FRotator(2*Weight,0,0),FVector(0,0,-3*Weight),FVector(1,1,1-.015f*Weight));
  for(int Index=0;Index<Parts_.Num();++Index)if(Cast<UStaticMeshComponent>(Parts_[Index]))Parts_[Index]->SetRelativeTransform(StaticRest_[Index]*Gesture);
  return;
 }
 if(Domination&&CharacterId_==TEXT("ghatanothoa")&&Motion.Move==CultAttackMotion::EMove::Q&&Age>=0&&Age<Motion.Duration&&!Pawn_->MatchDead()&&!Pawn_->IsIncapacitated()&&!Pawn_->IsDashing()&&!Pawn_->GetCharacterMovement()->IsFalling()&&!Pawn_->GetCharacterMovement()->IsFlying()) {
  if(StaticRest_.IsEmpty()) for(UMeshComponent* Part:Parts_) StaticRest_.Add(Part->GetRelativeTransform());
  const auto Gaze=CultGhatan::Pose(Age,Motion.Contact,Motion.Duration);
  // Coherent static-body accent, not an imagined skeletal jaw/eye rig.
  const FTransform Gesture(FRotator(-2*Gaze.Gather+3*Gaze.Settle,0,0),FVector(-2*Gaze.Gather,0,-2*Gaze.Settle));
  for(int Index=0;Index<Parts_.Num();++Index) if(Cast<UStaticMeshComponent>(Parts_[Index])) Parts_[Index]->SetRelativeTransform(StaticRest_[Index]*Gesture);
  return;
 }
 const bool Yig=CharacterId_==TEXT("yig");
 if(bOriginalOrb_) return;
 if(bTemporary_&&!Yig&&CharacterId_!=TEXT("nyarlathotep")) {
  if(StaticRest_.IsEmpty()) for(UMeshComponent* Part:Parts_) StaticRest_.Add(Part->GetRelativeTransform());
  const float Speed=Pawn_->GetVelocity().Size2D()/FMath::Max(1.f,WalkSpeed_);
  const float Time=GetWorld()->GetTimeSeconds();
  const FTransform Gesture(FRotator(-Pose.Body.X*.5f,Pose.Body.Y*.5f,FMath::Sin(Time*5.5f)*FMath::Min(Speed,1.f)*2.5f),
   FVector(Pose.Body.Z,0,Pose.Body.W*.5f+FMath::Sin(Time*7.f)*FMath::Min(Speed,1.f)*1.7f));
  for(int32 Index=0;Index<Parts_.Num();++Index) if(Cast<UStaticMeshComponent>(Parts_[Index]))
   Parts_[Index]->SetRelativeTransform(StaticRest_[Index]*Gesture);
  return;
 }
 if(!Yig&&CharacterId_!=TEXT("nodens")) {
  if(StaticRest_.IsEmpty()) for(UMeshComponent* Part:Parts_) StaticRest_.Add(Part->GetRelativeTransform());
  const FTransform Gesture(FRotator(-Pose.Body.X*.7,Pose.Body.Y*.62,Pose.Details.Z*.32),
   FVector(Pose.Body.Z,0,Pose.Body.W*.7));
  for(int Index=0;Index<Parts_.Num();++Index) if(Cast<UStaticMeshComponent>(Parts_[Index]))
   Parts_[Index]->SetRelativeTransform(StaticRest_[Index]*Gesture);
  return;
 }
 if(StaticRest_.IsEmpty()) for(UMeshComponent* Part:Parts_) StaticRest_.Add(Part->GetRelativeTransform());
 const float Speed=Pawn_->GetVelocity().Size2D();
 const float WheelRoll=FMath::Sin(GetWorld()->GetTimeSeconds()*6.3f)*FMath::Clamp(Speed/800.f,0.f,1.f);
 const bool HunterWake=Domination&&CharacterId_==TEXT("nodens")&&Motion.Move==CultAttackMotion::EMove::F&&Age>=0&&Age<Motion.Duration&&!Pawn_->MatchDead()&&!Pawn_->IsIncapacitated()&&!Pawn_->IsDashing()&&!Pawn_->GetCharacterMovement()->IsFalling()&&!Pawn_->GetCharacterMovement()->IsFlying();
 const auto Wake=HunterWake?CultNodens::Wake(Age,Motion.Contact,Motion.Duration):CultNodens::FWake{};
 const float WakeGain=HunterWake&&Motion.Variant==1?1.25f:1.f;
 // Additive procession-body accent; authored wing loop and actor turn bank stay intact.
 // Yig's tail, armor and swords share the same pivot so the grip never opens.
 const FTransform Accent=Yig
  ?FTransform(FRotator(0,5*GuardWeight_+Pose.Body.Y*.42,0),FVector(Pose.Body.Z*.42,0,0))
  :FTransform(FRotator(-Pose.Body.X*.40+(2*Wake.Dip-1.5f*Wake.Lift)*WakeGain,Pose.Body.Y*.54,1.6f*WheelRoll+Pose.Details.Z*.12),
              FVector(Pose.Body.Z*.68,0,2*WheelRoll+Pose.Body.W*.55+(-4*Wake.Dip+3*Wake.Lift)*WakeGain));
 for(int32 Index=0;Index<Parts_.Num();++Index) Parts_[Index]->SetRelativeTransform(StaticRest_[Index]*Accent);
 if(Yig) {
  USkeletalMeshComponent* Torso=nullptr;
  USkeletalMeshComponent* Tail=nullptr;
  for(const auto& Part:Parts_) if(auto* Skin=Cast<USkeletalMeshComponent>(Part.Get())) {
   if(Skin->GetBoneIndex(TEXT("hips"))!=INDEX_NONE) Torso=Skin;
   if(Skin->GetBoneIndex(TEXT("tail01"))!=INDEX_NONE) Tail=Skin;
  }
  if(Torso&&Tail) {
   // Follow the torso's animated hip displacement while retaining the
   // assembled offset of the two meshes in the imported reference pose.
   const int Hips=Torso->GetBoneIndex(TEXT("hips"));
   const auto& Ref=Torso->GetSkeletalMeshAsset()->GetRefSkeleton();
   FTransform Rest=Ref.GetRefBonePose()[Hips];
   for(int Parent=Ref.GetParentIndex(Hips);Parent!=INDEX_NONE;Parent=Ref.GetParentIndex(Parent))
    Rest=Rest*Ref.GetRefBonePose()[Parent];
   const FVector HipDelta=Torso->GetBoneLocation(TEXT("hips"))-Torso->GetComponentTransform().TransformPosition(Rest.GetLocation());
   Tail->AddWorldOffset(HipDelta.GetClampedToMaxSize(Pawn_->GetSimpleCollisionRadius()*.33f));
   if(auto* Anim=Cast<UCultFluidAnimInstance>(Tail->GetAnimInstance())) {
    Anim->TailMotion=FMath::Clamp(Speed/FMath::Max(1.f,WalkSpeed_),0.f,1.f);
    Anim->TailPhase=GetWorld()->GetTimeSeconds()*6.f;
   }
  }
 }
}

void ACultCharacterModel::BindYigWeapons() {
 USkeletalMeshComponent* Torso=nullptr;
 USkeletalMeshComponent* Weapons=nullptr;
 for(const auto& Part:Parts_) if(auto* Skin=Cast<USkeletalMeshComponent>(Part.Get())) {
  if(Skin->GetBoneIndex(TEXT("lefthand"))!=INDEX_NONE) Torso=Skin;
  if(Skin->GetBoneIndex(TEXT("weaponsroot"))!=INDEX_NONE) Weapons=Skin;
 }
 if(!Torso||!Weapons) return;
 Weapons->AddTickPrerequisiteComponent(Torso);
 Weapons->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
 const TWeakObjectPtr<USkeletalMeshComponent> Body(Torso),Blades(Weapons);
 auto Refresh=[Body,Blades]() {
  if(!Body.IsValid()||!Blades.IsValid()) return;
  if(auto* Anim=Cast<UCultFluidAnimInstance>(Blades->GetAnimInstance())) {
   static const FName Hands[]={TEXT("lefthand"),TEXT("righthand"),TEXT("lefthand_001"),TEXT("righthand_001")};
   // The imported swords were baked into a common mesh around the origin.
   // These are grip coordinates in that bind mesh, not sword bone pivots.
   static const FVector Grips[]={{221.34,-168.53,387.54},{63.12,-404.28,437.32},
     {313.81,-281.57,311.60},{75.15,-471.12,316.00}};
   static const FQuat BindHand[]={{-.654077,-.119692,.472118,-.578759},{.719623,.580875,.348673,-.152164},
     {.830391,-.097219,.334078,.435192},{.432194,.563309,-.235759,.663558}};
   Anim->GripMask=0;
   for(int Index=0;Index<4;++Index) if(Body->GetBoneIndex(Hands[Index])!=INDEX_NONE) {
    const FTransform Hand=Body->GetSocketTransform(Hands[Index],RTS_Component);
    const FQuat Turn=(Hand.GetRotation()*BindHand[Index].Inverse()).GetNormalized();
    Anim->GripTargets[Index]=FTransform(Turn,Hand.GetLocation()-Turn.RotateVector(Grips[Index]));
    Anim->GripMask|=1<<Index;
   }
  }
 };
 Torso->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateWeakLambda(this,Refresh));
 Refresh();
}
