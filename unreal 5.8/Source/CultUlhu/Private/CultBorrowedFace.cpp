#include "CultBorrowedFace.h"
#include "CultNyarPolicy.h"
#include "CultUlhuPlayerPawn.h"
#include "CultCharacterModel.h"
#include "CultSkillAttack.h"
#include "CultMatchDirector.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Net/UnrealNetwork.h"
#include "EngineUtils.h"
ACultBorrowedFace::ACultBorrowedFace(){
 bReplicates=true;SetReplicateMovement(false);bNetUseOwnerRelevancy=true;
 PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickInterval=.033f;
 RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("FalsePosture"));SetActorEnableCollision(false);
}
void ACultBorrowedFace::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const{
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME_CONDITION(ACultBorrowedFace,Source,COND_InitialOnly);DOREPLIFETIME_CONDITION(ACultBorrowedFace,Attack,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultBorrowedFace,BeganAt,COND_InitialOnly);DOREPLIFETIME_CONDITION(ACultBorrowedFace,ContactAt,COND_InitialOnly);DOREPLIFETIME_CONDITION(ACultBorrowedFace,EndsAt,COND_InitialOnly);
}
void ACultBorrowedFace::Spawn(ACultUlhuPlayerPawn* Pawn,ACultSkillAttack* Parent,FVector Point,float Windup,float Life){
 if(!IsValid(Pawn)||!Pawn->HasAuthority()||Pawn->GetCharacterId()!=TEXT("nyarlathotep")||!IsValid(Parent))return;
 auto* World=Pawn->GetWorld();const auto* Match=ACultMatchDirector::Find(World);
 if(!Match||Match->Mode()!=ECultPlayMode::Domination||!Match->CanAct(Pawn))return;
 for(TActorIterator<ACultBorrowedFace> It(World);It;++It)if(It->Source==Pawn)It->Destroy();
 const FTransform Transform(FRotator(0,Pawn->AimRotation().Yaw,0),Point);
 auto* Face=World->SpawnActorDeferred<ACultBorrowedFace>(StaticClass(),Transform,Pawn,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);if(!Face)return;
 const auto* Clock=World->GetGameState();
 Face->Source=Pawn;Face->Attack=Parent;Face->BeganAt=Clock?Clock->GetServerWorldTimeSeconds():World->GetTimeSeconds();Face->ContactAt=Face->BeganAt+Windup;Face->EndsAt=Face->ContactAt+Life;
 Face->FinishSpawning(Transform);Face->SetLifeSpan(Windup+Life+.1f);
}
void ACultBorrowedFace::CopyLikeness(){
 TArray<AActor*> Models;Source->GetAttachedActors(Models);
 for(auto* Actor:Models)if(auto* Model=Cast<ACultCharacterModel>(Actor))for(UMeshComponent* Part:Model->Parts())if(auto* Skin=Cast<USkeletalMeshComponent>(Part)){
  auto* Mesh=Skin->GetSkeletalMeshAsset();
  if(!Mesh||!Mesh->GetPathName().Contains(TEXT("/nyarlathotep/ReviewedMotion_v005/")))continue;
  const auto* Render=Mesh->GetResourceForRendering();
  if(!Render||Render->LODRenderData.IsEmpty())return;
  // Missing replicated model or streaming data can recover during the
  // windup. Material validation and the actual pose copy run at most once.
  Attempted=true;
  auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_CompetitiveTeamRim"));
  const auto* Base=Material?Material->GetMaterial():nullptr;
  if(!Base||Base->bDisableDepthTest||Base->BlendMode!=BLEND_Additive||!Base->bUsedWithSkeletalMesh)return;
  const auto& Lod=Render->LODRenderData[0];
  if(Lod.GetNumVertices()>20000||Lod.GetTotalFaces()>30000||Lod.RenderSections.Num()>8)return;
  Likeness=NewObject<UPoseableMeshComponent>(this);Likeness->SetVisibility(false);Likeness->SetupAttachment(RootComponent);Likeness->SetSkinnedAssetAndUpdate(Mesh);
  Likeness->SetCollisionEnabled(ECollisionEnabled::NoCollision);Likeness->SetGenerateOverlapEvents(false);Likeness->SetCanEverAffectNavigation(false);Likeness->SetCastShadow(false);Likeness->SetRenderCustomDepth(false);
  Likeness->RegisterComponent();Likeness->CopyPoseFromSkeletalComponent(Skin);Likeness->SetComponentTickEnabled(false);
  const FVector Offset=Skin->GetComponentLocation()-Source->FeetLocation();
  FTransform Pose=Skin->GetComponentTransform();Pose.SetLocation(GetActorLocation()+Offset);Likeness->SetWorldTransform(Pose);OriginalScale=Pose.GetScale3D();
  Rim=UMaterialInstanceDynamic::Create(Material,this);
  if(!Rim){Likeness->DestroyComponent();Likeness=nullptr;return;}
  for(int Slot=0;Slot<Likeness->GetNumMaterials();++Slot)Likeness->SetMaterial(Slot,Rim);
  Likeness->SetVisibility(true);
  return;
 }
}
void ACultBorrowedFace::Tick(float DeltaSeconds){
 Super::Tick(DeltaSeconds);
 const auto* Clock=GetWorld()->GetGameState();
 if(!Clock) {
  if(Likeness) {Likeness->SetVisibility(false);SetActorTickEnabled(false);}
  return;
 }
 LastShown=CultNyar::Advance(LastShown,Clock->GetServerWorldTimeSeconds());
 const double Now=LastShown;
 const auto* Match=ACultMatchDirector::Find(GetWorld());
 const bool Valid=IsValid(Source)&&IsValid(Attack)&&!Attack->IsActorBeingDestroyed()&&Source->GetHealth()>0&&Source->GetCharacterId()==TEXT("nyarlathotep")&&!Source->MatchDead()&&Match&&Match->Mode()==ECultPlayMode::Domination&&!Match->IsOver();
 const bool Live=CultNyar::Live(Valid,Now,BeganAt,ContactAt,EndsAt);
 if(!Live) {
  if(Likeness) Likeness->SetVisibility(false);
  if(HasAuthority()) Destroy();
  else if(Attempted||!CultNyar::Fresh(Now,ContactAt)) SetActorTickEnabled(false);
  return;
 }
 if(GetNetMode()==NM_DedicatedServer)return;
 if(CultNyar::CanCopy(Attempted,Live,Now,ContactAt)) CopyLikeness();
 if(Likeness&&Rim){
  const float Weight=CultNyar::Weight(Now,BeganAt,ContactAt,EndsAt);
  Rim->SetVectorParameterValue(TEXT("TeamColor"),FLinearColor(.42f,.17f,.58f)*Weight);
  const float Scale=Now<ContactAt?.96f+.04f*Weight:1.f-.2f*(1-Weight/.8f);
  Likeness->SetWorldScale3D(OriginalScale*Scale);
 }
}
