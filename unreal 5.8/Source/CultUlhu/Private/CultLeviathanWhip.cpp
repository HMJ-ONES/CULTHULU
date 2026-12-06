#include "CultLeviathanWhip.h"
#include "CultUlhuPlayerPawn.h"
#include "CultCharacterModel.h"
#include "CultSkillAttack.h"
#include "CultMatchDirector.h"
#include "CultMatchUnit.h"
#include "CultDestructible.h"
#include "CultCombatTuning.h"
#include "CultAbilityFilaments.h"
#include "Components/CapsuleComponent.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Components/PoseableMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/RootMotionSource.h"
using namespace CultCombatTuning;
ACultLeviathanWhip::ACultLeviathanWhip() {
 bReplicates=true;SetReplicateMovement(true);PrimaryActorTick.bCanEverTick=true;SetNetUpdateFrequency(20);
 SetNetCullDistanceSquared(100000.f*100000.f);
 Flesh=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("LivingLeviathan"));SetRootComponent(Flesh);
 Flesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Flesh->SetCastShadow(false);Flesh->SetCanEverAffectNavigation(false);
 Creature=CreateDefaultSubobject<UPoseableMeshComponent>(TEXT("LeviathanCreature"));Creature->SetupAttachment(Flesh);
 Creature->SetCollisionEnabled(ECollisionEnabled::NoCollision);Creature->SetCastShadow(false);Creature->SetCanEverAffectNavigation(false);
}
float ACultLeviathanWhip::Now() const {const auto* State=GetWorld()->GetGameState();return State?State->GetServerWorldTimeSeconds():GetWorld()->GetTimeSeconds();}
bool ACultLeviathanWhip::Active() const {return Expires>Now();}
ACultLeviathanWhip* ACultLeviathanWhip::Find(const ACultUlhuPlayerPawn* Pawn) {
 if(!Pawn) return nullptr;TArray<AActor*> Attached;Pawn->GetAttachedActors(Attached);
 for(auto* Child:Attached) if(auto* Whip=Cast<ACultLeviathanWhip>(Child);Whip&&Whip->Active()) return Whip;
 return nullptr;
}
void ACultLeviathanWhip::BeginPlay() {
 Super::BeginPlay();
 if(HasAuthority()) {Expires=Now()+WhipSeconds;SetLifeSpan(WhipSeconds+PoisonTicks+1);}
 if(GetNetMode()!=NM_DedicatedServer) Flesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_VisceralOrgan")));
 if(GetNetMode()!=NM_DedicatedServer) Creature->SetSkinnedAssetAndUpdate(LoadObject<USkeletalMesh>(nullptr,TEXT("/Game/CultUlhu/Abilities/Dagon20261203/SK_LeviathanWhip.SK_LeviathanWhip")));
}
void ACultLeviathanWhip::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(ACultLeviathanWhip,Expires);DOREPLIFETIME(ACultLeviathanWhip,Started);
 DOREPLIFETIME(ACultLeviathanWhip,SideSwing);DOREPLIFETIME(ACultLeviathanWhip,SwingSign);DOREPLIFETIME(ACultLeviathanWhip,Aim);
}
FVector ACultLeviathanWhip::Origin() const {
 const auto* Pawn=CastChecked<ACultUlhuPlayerPawn>(GetOwner());
 return Pawn->FeetLocation()+FVector(0,0,Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*1.35f);
}
FVector ACultLeviathanWhip::Hand() const {
 auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner());if(!Pawn) return GetActorLocation();
 TArray<AActor*> Attached;Pawn->GetAttachedActors(Attached);
 // Dagon's authored label-L is the physical right arm (reviewed source contract).
 for(auto* Child:Attached) if(auto* Model=Cast<ACultCharacterModel>(Child)) {FVector Elbow,Palm;if(Model->StrikeLimb(0,Elbow,Palm)) return Palm;}
 return Origin()+Pawn->GetActorRightVector()*Pawn->GetSimpleCollisionRadius()*.7f;
}
FVector ACultLeviathanWhip::Tip(float Age) const {
 const auto* Pawn=CastChecked<ACultUlhuPlayerPawn>(GetOwner());
 const float T=FMath::Clamp((Age-(SideSwing?.32f:.18f))/(SideSwing?.48f:.14f),0.f,1.f);
 const FVector Direction=SideSwing?Aim.RotateAngleAxis(SwingSign*FMath::Lerp(-SideHalfAngle,SideHalfAngle,T),FVector::UpVector):Aim;
 return Origin()+Direction*WhipReach+(!SideSwing?FVector(0,0,0):FVector(0,0,FMath::Sin(T*PI)*Pawn->GetSimpleCollisionRadius()*.2f));
}
bool ACultLeviathanWhip::Strike(bool Lateral) {
 auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner());
 if(!HasAuthority()||!Active()||!Pawn||Pawn->IsIncapacitated()||Pawn->IsSwinging()||Now()<NextAttack) return false;
 if(auto* Match=ACultMatchDirector::Find(GetWorld());Match&&!Match->CanAct(Pawn)) return false;
 SideSwing=Lateral;SwingSign=-SwingSign;Started=Now();LastAge=-1;Cracked=false;Struck.Reset();
 Aim=(Pawn->CameraAim().ImpactPoint-Origin()).GetSafeNormal();if(Aim.IsNearlyZero()) Aim=Pawn->AimRotation().Vector();
 const float Recovery=Lateral?1.18f:.62f;NextAttack=Started+Recovery;
 Pawn->PlayAttackMotion(CultAttackMotion::EMove::Melee,Lateral?.56f:.18f,Recovery,uint8(1|(SwingSign>0?8:0)));
 Pawn->MarkCombat();ForceNetUpdate();return true;
}
void ACultLeviathanWhip::Contact(AActor* Target,FVector Point) {
 auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner());
 if(!Pawn||Struck.Contains(Target)||!ACultSkillAttack::Enemy(Pawn,Target)) return;
 if(auto* Hero=Cast<ACultUlhuPlayerPawn>(Target);Hero&&Hero->IsEvading()) {Hero->ConfirmEvade();return;}
 if(!ACultSkillAttack::Clear(GetWorld(),Origin(),Point,Pawn,Target)) return;
 Struck.Add(Target);const float Before=ACultSkillAttack::HealthOf(Target);
 float Damage=SideSwing?SideDamage:CrackDamage;
 const auto* Match=ACultMatchDirector::Find(GetWorld());
 if(auto* Hero=Cast<ACultUlhuPlayerPawn>(Target)) {if(!Match) Damage*=Hero->GetMaxHealth()/150.f;}
 else if(auto* Unit=Cast<ACultMatchUnit>(Target)) Damage*=Unit->IsStructure()?1.3f:2.f;
 else Damage*=5.f;
 if(Match) Damage*=Match->DamageMultiplier(Pawn);
 ACultSkillAttack::Hurt(Target,Damage,Pawn,Point);
 if(ACultSkillAttack::HealthOf(Target)>=Before) return;
 if(ACultSkillAttack::HealthOf(Target)<=0||Cast<ACultDestructible>(Target)) return;
 if(auto* Unit=Cast<ACultMatchUnit>(Target);Unit&&Unit->IsStructure()) return;
 auto& Effect=Poison.FindOrAdd(Target);
 Effect.Buildup+=SideSwing?1:BuildupHits;
 if(Effect.Buildup>=BuildupHits) {
  Effect.Buildup=0;if(Effect.Ticks==0) Effect.Next=Now()+1;Effect.Ticks=PoisonTicks;
 }
 const FVector Push=(Target->GetActorLocation()-Pawn->GetActorLocation()).GetSafeNormal2D();
 if(auto* Hero=Cast<ACultUlhuPlayerPawn>(Target)) {
  auto* Movement=Hero->GetCharacterMovement();Movement->RemoveRootMotionSource(TEXT("LeviathanKnockback"));
  auto Motion=MakeShared<FRootMotionSource_ConstantForce>();Motion->InstanceName=TEXT("LeviathanKnockback");Motion->Priority=600;
  Motion->AccumulateMode=ERootMotionAccumulateMode::Override;Motion->Force=Push*2200;Motion->Duration=.18f;
  Motion->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);
  Motion->FinishVelocityParams.Mode=ERootMotionFinishVelocityMode::ClampVelocity;Motion->FinishVelocityParams.ClampVelocity=Movement->MaxWalkSpeed;
  Movement->ApplyRootMotionSource(Motion);
 }
 else Target->AddActorWorldOffset(Push*220,true);
 PoisonSplash(Point,Push,SideSwing?220.f:CrackRadius);
}
void ACultLeviathanWhip::Tick(float Delta) {
 Super::Tick(Delta);auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner());
 if(!IsValid(Pawn)||Pawn->MatchDead()) {if(HasAuthority()) Destroy();return;}
 const float Age=Now()-Started;
 if(HasAuthority()) {
  if(Active()&&!Pawn->IsIncapacitated()&&Pawn->AttackPlayback().Move==CultAttackMotion::EMove::Melee&&Age>=0&&LastAge<(SideSwing?.81f:.34f)) {
   const float Windup=SideSwing?.32f:.18f;
   if(!SideSwing&&Age>=Windup&&!Cracked) {
    Cracked=true;FVector Center=Tip(Age);
    FHitResult Block;FCollisionQueryParams Query(SCENE_QUERY_STAT(LeviathanCrack),false,Pawn);Query.AddIgnoredActor(this);
    if(GetWorld()->LineTraceSingleByChannel(Block,Origin(),Center,ECC_Visibility,Query)) Center=Block.ImpactPoint+Block.ImpactNormal*4;
    PoisonSplash(Center,-Aim,CrackRadius);
    for(TActorIterator<AActor> It(GetWorld());It;++It) if(ACultSkillAttack::Enemy(Pawn,*It)) {
     FVector Point;if(ACultSkillAttack::AreaContact(ACultSkillAttack::EShape::Sphere,Center,Aim,CrackRadius,CrackRadius,180,*It,Point)) Contact(*It,Point);
    }
   } else if(SideSwing&&Age>=Windup) {
    const float From=FMath::Max(Windup,LastAge),To=FMath::Min(Age,.80f);
    const int Steps=FMath::Clamp(FMath::CeilToInt((To-From)/.015f),1,40);
    for(int Step=0;Step<=Steps;++Step) {
     const float T=FMath::Lerp(From,To,float(Step)/Steps);
     const FVector Direction=(Tip(T)-Origin()).GetSafeNormal();
     for(TActorIterator<AActor> It(GetWorld());It;++It) if(ACultSkillAttack::Enemy(Pawn,*It)&&!Struck.Contains(*It)) {
      FVector Point,Overall;if(ACultSkillAttack::AreaContact(ACultSkillAttack::EShape::Cone,Origin(),Aim,WhipReach,100,SideHalfAngle,*It,Overall)&&
       ACultSkillAttack::AreaContact(ACultSkillAttack::EShape::Cone,Origin(),Direction,WhipReach,100,6,*It,Point)) Contact(*It,Point);
     }
    }
   }
  }
  for(auto It=Poison.CreateIterator();It;++It) {
   auto* Target=It.Key().Get();if(!ACultSkillAttack::Enemy(Pawn,Target)) {It.RemoveCurrent();continue;}
   auto& Effect=It.Value();
   while(Effect.Ticks>0&&Now()>=Effect.Next) {Effect.Next+=1;--Effect.Ticks;ACultSkillAttack::Hurt(Target,PoisonDamage,Pawn,Target->GetActorLocation());}
  }
 }
 LastAge=Age;
 if(GetNetMode()!=NM_DedicatedServer) Present();
}
void ACultLeviathanWhip::Present() {
 if(!Active()) {Flesh->SetVisibility(false);Creature->SetVisibility(false);return;}
 const float Age=Now()-Started;const bool Attacking=Age>=0&&Age<(SideSwing?1.18f:.62f)&&CastChecked<ACultUlhuPlayerPawn>(GetOwner())->AttackPlayback().Move==CultAttackMotion::EMove::Melee;
 const FVector Start=Hand(),End=Attacking?Tip(Age):Start+CastChecked<ACultUlhuPlayerPawn>(GetOwner())->GetActorForwardVector()*850-FVector(0,0,450);
 if(const auto* Asset=Cast<USkeletalMesh>(Creature->GetSkinnedAsset())) {
  const auto& Ref=Asset->GetRefSkeleton();
  auto Rest=[&](FName Name) {
   const int Bone=Ref.FindBoneIndex(Name);FTransform Result=Bone>=0?Ref.GetRefBonePose()[Bone]:FTransform::Identity;
   if(Bone>=0) for(int Parent=Ref.GetParentIndex(Bone);Parent>=0;Parent=Ref.GetParentIndex(Parent)) Result=Result*Ref.GetRefBonePose()[Parent];
   return Result;
  };
  const auto First=Rest(TEXT("leviathan_00")),Last=Rest(TEXT("leviathan_15"));
  const FVector BindAxis=(Last.GetLocation()-First.GetLocation()).GetSafeNormal();
  const float Scale=FVector::Dist(Start,End)/FMath::Max(1.,FVector::Dist(First.GetLocation(),Last.GetLocation()));
  const FVector Along=(End-Start).GetSafeNormal(),Across=FVector::CrossProduct(Along,FVector::UpVector).GetSafeNormal();
  auto Center=[&](float T) {return FMath::Lerp(Start,End,T)+Across*(FMath::Sin(T*PI)*FMath::Sin(T*7-Age*11)*95)+FVector(0,0,FMath::Sin(T*PI)*(Attacking?130:-260));};
  Creature->SetWorldTransform(FTransform(FQuat::Identity,Start,FVector(Scale)));
  for(int Bone=0;Bone<16;++Bone) {
   const FName Name(*FString::Printf(TEXT("leviathan_%02d"),Bone));const float T=Bone/15.f;
   const FVector Tangent=(Center(FMath::Min(1.f,T+.01f))-Center(FMath::Max(0.f,T-.01f))).GetSafeNormal();
   const auto Bind=Rest(Name);const FQuat Turn=FQuat::FindBetweenNormals(BindAxis,Tangent);
   Creature->SetBoneTransformByName(Name,FTransform(Turn*Bind.GetRotation(),Center(T),FVector(Scale)),EBoneSpaces::WorldSpace);
   Creature->RefreshBoneTransforms();
  }
  const auto Jaw=Rest(TEXT("leviathan_jaw"));const FQuat Turn=FQuat::FindBetweenNormals(BindAxis,Along);
  const float Clench=Attacking?FMath::Sin(PI*FMath::Clamp(Age/(SideSwing?1.18f:.62f),0.f,1.f)):0;
  Creature->SetBoneTransformByName(TEXT("leviathan_jaw"),FTransform(FQuat(Across,-Clench*.42f)*Turn*Jaw.GetRotation(),Center(.9f),FVector(Scale)),EBoneSpaces::WorldSpace);
  Creature->RefreshBoneTransforms();Creature->SetBoundsScale(4.f);
  Creature->SetVisibility(true);Flesh->SetVisibility(false);return;
 }
 // Bounded original tubular anatomy:24segments,8sides; no downloaded assets.
 TArray<FVector> V,N;TArray<int32> I;TArray<FVector2D> UV;
 const FVector Axis=(End-Start).GetSafeNormal(),Across=FVector::CrossProduct(Axis,FVector::UpVector).GetSafeNormal(),Up=FVector::CrossProduct(Axis,Across).GetSafeNormal();
 for(int Ring=0;Ring<=24;++Ring) {
  const float T=Ring/24.f,Radius=FMath::Lerp(100.f,12.f,T)*(1+.16f*FMath::Sin(T*16*PI-Now()*6));
  const FVector Center=FMath::Lerp(Start,End,T)+Up*(FMath::Sin(T*PI)*(Attacking?130.f:-300.f))+Across*(FMath::Sin(T*PI)*FMath::Sin(T*8-Age*12)*95);
  for(int Side=0;Side<8;++Side) {
   const float Angle=Side*2*PI/8;const FVector Normal=Across*FMath::Cos(Angle)+Up*FMath::Sin(Angle);
   V.Add(GetActorTransform().InverseTransformPosition(Center+Normal*Radius));N.Add(GetActorQuat().UnrotateVector(Normal));UV.Add(FVector2D(Side/8.f,T*4));
   if(Ring<24) {const int A=Ring*8+Side,B=Ring*8+(Side+1)%8;I.Append({A,B,A+8,B,B+8,A+8});}
  }
 }
 Flesh->SetVisibility(true);
 if(Flesh->GetProcMeshSection(0)) Flesh->UpdateMeshSection_LinearColor(0,V,N,UV,{}, {},false);
 else Flesh->CreateMeshSection_LinearColor(0,V,I,N,UV,{}, {},false,false);
}
void ACultLeviathanWhip::PoisonSplash_Implementation(FVector Point,FVector Normal,float Size) {
 if(GetNetMode()==NM_DedicatedServer) return;
 if(!PoisonSurface) {
  PoisonSurface=UMaterialInstanceDynamic::Create(LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_DominationStone_v2")),this);
  PoisonSurface->SetVectorParameterValue(TEXT("Color"),FLinearColor(.24f,.045f,.32f));
  PoisonSurface->SetScalarParameterValue(TEXT("Masonry"),0);PoisonSurface->SetScalarParameterValue(TEXT("SurfaceStyle"),0);
 }
 auto* Splash=GetWorld()->SpawnActor<AActor>(Point,Normal.Rotation());Splash->SetLifeSpan(.7f);
 auto* Mesh=NewObject<UProceduralMeshComponent>(Splash);Splash->SetRootComponent(Mesh);Splash->AddInstanceComponent(Mesh);
 Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);Mesh->SetCanEverAffectNavigation(false);Mesh->SetCastShadow(false);Mesh->RegisterComponent();
 TArray<FVector> V,N;TArray<int32> I;TArray<FVector2D> UV;
 for(int Ray=0;Ray<16;++Ray) {
  const float A=Ray*2*PI/16,B=(Ray+1)*2*PI/16,R=Size*(Ray%3?.65f:1.f);
  const int Base=V.Num();V.Append({FVector::ZeroVector,FVector(0,FMath::Cos(A)*R,FMath::Sin(A)*R),FVector(0,FMath::Cos(B)*R*.7f,FMath::Sin(B)*R*.7f)});
  N.Append({FVector::ForwardVector,FVector::ForwardVector,FVector::ForwardVector});UV.Append({FVector2D(.5,.5),FVector2D(0,0),FVector2D(1,1)});
  I.Append({Base,Base+1,Base+2,Base,Base+2,Base+1});
 }
 Mesh->CreateMeshSection_LinearColor(0,V,I,N,UV,{}, {},false,false);Mesh->SetMaterial(0,PoisonSurface);
}
