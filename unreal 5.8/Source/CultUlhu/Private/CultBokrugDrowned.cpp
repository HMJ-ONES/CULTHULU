#include "CultBokrugDrowned.h"
#include "CultBokrugPolicy.h"
#include "CultUlhuPlayerPawn.h"
#include "CultUlhuGameInstance.h"
#include "CultCharacterModel.h"
#include "CultMatchDirector.h"
#include "CultSkillAttack.h"
#include "CultAbilityFilaments.h"
#include "GameFramework/PlayerController.h"
#include "CultCanonicalKit.h"
#include "CultCombatTuning.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#include "Engine/OverlapResult.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/GameStateBase.h"
#include "Net/UnrealNetwork.h"
namespace {
float Now(UWorld* W) {const auto* S=W->GetGameState();return S?float(S->GetServerWorldTimeSeconds()):W->GetTimeSeconds();}
}
ACultBokrugDrowned::ACultBokrugDrowned() {
 bReplicates=true;bNetUseOwnerRelevancy=true;SetReplicateMovement(true);SetNetUpdateFrequency(10);
 PrimaryActorTick.bCanEverTick=true;RootComponent=CreateDefaultSubobject<USceneComponent>(TEXT("DrownedOrigin"));
}
bool ACultBokrugDrowned::Enabled(const ACultUlhuPlayerPawn* P) {
 const auto* G=P?Cast<UCultUlhuGameInstance>(P->GetGameInstance()):nullptr;
 return P&&!P->MatchDead()&&P->GetCharacterId()==TEXT("bokrug")&&G&&G->SelectedMode==ECultPlayMode::Domination&&!P->GetWorld()->GetName().Contains(TEXT("L_MainMenu"));
}
ACultBokrugDrowned* ACultBokrugDrowned::Get(ACultUlhuPlayerPawn* P,bool Create) {
 if(!Enabled(P))return nullptr;
 TArray<AActor*> Attached;P->GetAttachedActors(Attached);
 for(auto* A:Attached) if(auto* D=Cast<ACultBokrugDrowned>(A);D&&!D->IsActorBeingDestroyed())return D;
 if(!Create||!P->HasAuthority())return nullptr;
 FActorSpawnParameters Params;Params.Owner=P;
 auto* D=P->GetWorld()->SpawnActor<ACultBokrugDrowned>(P->GetActorLocation(),FRotator::ZeroRotator,Params);
 if(D)D->AttachToActor(P,FAttachmentTransformRules::KeepWorldTransform);return D;
}
void ACultBokrugDrowned::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);DOREPLIFETIME(ACultBokrugDrowned,Pending);DOREPLIFETIME(ACultBokrugDrowned,Point);DOREPLIFETIME(ACultBokrugDrowned,Deadline);DOREPLIFETIME(ACultBokrugDrowned,FloorNormal);
}
bool ACultBokrugDrowned::HasView(ACultUlhuPlayerPawn* P) {const auto* D=Get(P);return D&&D->ViewMuzzle!=nullptr;}
void ACultBokrugDrowned::Land(ACultUlhuPlayerPawn* P,const FHitResult& H,bool BodyContact) {
 if(!Enabled(P)||!P->HasAuthority())return;
 const auto* C=H.GetComponent();
 const bool Body=BodyContact||ACultSkillAttack::Alive(H.GetActor())||(H.GetActor()&&H.GetActor()->IsA<APawn>());
 if(!CultBokrug::Floor(H.bBlockingHit,H.bStartPenetrating,Body,C&&C->GetCollisionObjectType()==ECC_WorldStatic,H.ImpactNormal.Z))return;
 auto* D=Get(P,true);if(!D||D->Pending)return;
 if(!D->Match.IsValid())D->Match=ACultMatchDirector::Find(P->GetWorld());
 const auto* F=D->Match.IsValid()?D->Match->Fighter(P):nullptr;
 if(!F||!D->Match->CanAct(P))return;
 D->Floor=H.GetComponent();D->SourceLife=F->Deaths;D->Point=H.ImpactPoint;D->Deadline=Now(P->GetWorld())+CultBokrug::Delay;D->FloorNormal=H.ImpactNormal;D->Pending=true;D->ForceNetUpdate();
}
void ACultBokrugDrowned::Resolve(ACultUlhuPlayerPawn* P) {
 Pending=false; // consume BEFORE callbacks, never a repeating hazard
 if(!Floor.IsValid()||Floor->GetCollisionEnabled()==ECollisionEnabled::NoCollision)return;
 FHitResult H;FCollisionQueryParams Q(SCENE_QUERY_STAT(DrownedFloor),false,P);
 if(!GetWorld()->LineTraceSingleByObjectType(H,Point+FVector(0,0,30),Point-FVector(0,0,60),FCollisionObjectQueryParams(ECC_WorldStatic),Q)||H.GetComponent()!=Floor.Get()||FMath::Abs(H.ImpactPoint.Z-Point.Z)>10||H.ImpactNormal.Z<.8f)return;
 // This signals a valid floor release, including a whiff. Damage and
 // hit confirmation still require a separate unobstructed enemy contact.
 P->EmitAbilityBurst(uint8(CultAbilityFX::ELook::Tide),uint8(CultAbilityFX::EEvent::Release),
  Point,FVector::UpVector,CultBokrug::Radius);
 TArray<FOverlapResult> Hits;
 GetWorld()->OverlapMultiByObjectType(Hits,Point,FQuat::Identity,FCollisionObjectQueryParams::AllDynamicObjects,FCollisionShape::MakeSphere(CultBokrug::Radius),Q);
 TSet<AActor*> Checked;
 cultulhu::SpellDef Spell;Spell.id="sarnath_stone_ripple";Spell.name="Drowned ripple";Spell.effectKind="projectile";Spell.effectPower=CultBokrug::Damage/(.12f*CultCombatTuning::PlayerProjectileDamage);
 for(const auto& Hit:Hits) {
  if(!Enabled(P)||!Match.IsValid()||!Match->CanAct(P))break;
  auto* A=Hit.GetActor();if(Checked.Num()>=32)break;
  if(!A||Checked.Contains(A)||!ACultSkillAttack::Enemy(P,A))continue;Checked.Add(A);
  auto* Hero=Cast<ACultUlhuPlayerPawn>(A);if(Hero&&Hero->IsEvading())continue;
  const FVector Feet=Hero?Hero->FeetLocation():FVector(A->GetActorLocation().X,A->GetActorLocation().Y,A->GetComponentsBoundingBox(true).Min.Z);
  if(!CultBokrug::Height(Feet.Z,Point.Z)||FVector::Dist2D(Feet,Point)>CultBokrug::Radius)continue;
  FHitResult Block;FCollisionQueryParams Cover(SCENE_QUERY_STAT(DrownedCover),false,P);Cover.AddIgnoredActor(A);
  if(GetWorld()->LineTraceSingleByChannel(Block,Point+FVector(0,0,16),Feet+FVector(0,0,35),ECC_Visibility,Cover))continue;
  P->ResolveSkillHit(Spell,A,Point,-1);
 }
}
void ACultBokrugDrowned::BuildView(ACultUlhuPlayerPawn* P) {
 ViewAttempted=true;auto* Camera=P->FindComponentByClass<UCameraComponent>();if(!Camera)return;
 TArray<FVector> V,N;TArray<int32> T;TArray<FVector2D> UV;UMaterialInterface* Material=nullptr;
 float Largest=0;
 for(auto Part:Model->Parts()) if(auto* S=Cast<UStaticMeshComponent>(Part);S&&S->GetStaticMesh()) Largest=FMath::Max(Largest,float(S->GetStaticMesh()->GetBoundingBox().GetSize().GetMax()));
 // Optional native static-mesh crop. Never assume CPU buffers exist in a cook.
 for(auto Part:Model->Parts()) if(auto* S=Cast<UStaticMeshComponent>(Part)) {
  auto* Mesh=S->GetStaticMesh().Get();const auto* R=Mesh?Mesh->GetRenderData():nullptr;if(!R||R->LODResources.IsEmpty())continue;
  if(Mesh->GetBoundingBox().GetSize().GetMax()<Largest*.5f)continue; // avoid isolated eye parts
  const auto& L=R->LODResources[0];const auto& B=L.VertexBuffers;
  if(!B.PositionVertexBuffer.GetAllowCPUAccess()||!B.StaticMeshVertexBuffer.GetAllowCPUAccess()||B.StaticMeshVertexBuffer.GetNumTexCoords()==0||!L.IndexBuffer.GetAllowCPUAccess())continue;
  const auto I=L.IndexBuffer.GetArrayView();const auto Transform=S->GetRelativeTransform();const auto Box=Mesh->GetBoundingBox().TransformBy(Transform);const auto Size=Box.GetSize();
  for(int K=0;K+2<I.Num()&&K<36000&&T.Num()<1536;K+=3) {
   FVector A[3];bool Keep=true;
   for(int J=0;J<3;++J) {A[J]=Transform.TransformPosition(FVector(B.PositionVertexBuffer.VertexPosition(I[K+J])));Keep&=A[J].X>Box.Max.X-Size.X*.35&&A[J].Z>Box.Min.Z+Size.Z*.25&&A[J].Z<Box.Min.Z+Size.Z*.78;}
   if(!Keep)continue;
   const FVector Normal=FVector::CrossProduct(A[1]-A[0],A[2]-A[0]).GetSafeNormal();
   for(int J=0;J<3;++J) {T.Add(V.Num());V.Add(A[J]);N.Add(Normal);UV.Add(FVector2D(B.StaticMeshVertexBuffer.GetVertexUV(I[K+J],0)));}
  }
  if(!V.IsEmpty()){Material=S->GetMaterial(0);break;}
 }
 if(V.IsEmpty()) {
  // Deliberately authored low jaw shelf when CPU data is unavailable. This is
  // a sustainable near-body surrogate, not a claim of extracted jaw anatomy.
  for(int I=0;I<=24;++I) {
   const float A=PI*(I/24.f);for(int J=0;J<2;++J) {V.Add(FVector(12*FMath::Sin(A),FMath::Cos(A)*(J?22.f:15.f),J?-3.f:1.f));N.Add(FVector::UpVector);UV.Add(FVector2D(I/24.f,J));}
   if(I<24)T.Append({I*2,I*2+1,I*2+2,I*2+1,I*2+3,I*2+2});
  }
  if(Model->Parts().Num())Material=Model->Parts()[0]->GetMaterial(0);
 } else {
  FBox Box(ForceInit);for(auto A:V)Box+=A;const FVector Center=Box.GetCenter();const float Scale=44.f/FMath::Max(1.f,float(Box.GetSize().GetMax()));
  for(auto& A:V)A=(A-Center)*Scale;
 }
 ViewMuzzle=NewObject<UProceduralMeshComponent>(this);ViewMuzzle->SetupAttachment(Camera);
 ViewMuzzle->SetCollisionEnabled(ECollisionEnabled::NoCollision);ViewMuzzle->SetGenerateOverlapEvents(false);ViewMuzzle->SetCanEverAffectNavigation(false);ViewMuzzle->SetCastShadow(false);ViewMuzzle->SetOnlyOwnerSee(true);ViewMuzzle->SetMaterial(0,Material);
 ViewMuzzle->CreateMeshSection(0,V,T,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);ViewMuzzle->RegisterComponent();
 ViewMuzzle->SetRelativeLocation(FVector(68,0,-39));ViewMuzzle->SetWorldScale3D(FVector(1));
}
void ACultBokrugDrowned::DrawRipple(ACultUlhuPlayerPawn* P,float Time) {
 if(GetNetMode()==NM_DedicatedServer) return;
 const float Left=CultBokrug::Countdown(Time,Deadline);
 if(!Pending||Left<=0) {
  if(Signal&&Signal->IsVisible()) Signal->SetVisibility(false);
  return;
 }
 if(Signal&&Signal->IsVisible()&&Time<NextDraw) return;
 if(!Signal) {
  auto* Material=CultAbilityFX::FilamentMaterial();
  if(!Material) return;
  Signal=NewObject<UProceduralMeshComponent>(this);
  Signal->SetupAttachment(RootComponent);
  Signal->SetAbsolute(true,true,true);
  Signal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Signal->SetGenerateOverlapEvents(false);
  Signal->SetCanEverAffectNavigation(false);
  Signal->SetCastShadow(false);
  Signal->SetMaterial(0,Material);
  Signal->RegisterComponent();
 }
 NextDraw=Time+.033f;
 Signal->SetWorldLocation(Point+FVector(0,0,10));
 const auto* PC=GetWorld()->GetFirstPlayerController();
 const auto* Local=PC?Cast<ACultUlhuPlayerPawn>(PC->GetPawn()):nullptr;
 const bool Friendly=Local&&Local->GetFaction()==P->GetFaction();
 const FLinearColor Edge=Friendly?FLinearColor(.08f,.72f,.88f,.96f):FLinearColor(1.f,.22f,.07f,.96f);
 const FLinearColor Foam(.46f,.95f,.86f,.78f);
 CultAbilityFX::FFilaments Lines;
 FVector Last=FVector::ZeroVector;
 for(int I=0;I<=32;++I) {
  const float Angle=2*PI*I/32.f;
  const float X=FMath::Cos(Angle),Y=FMath::Sin(Angle);
  const float Slope=-float(X*FloorNormal.X+Y*FloorNormal.Y)/FMath::Max(.79f,float(FloorNormal.Z));
  const FVector Rim=FVector(X,Y,Slope)*CultBokrug::Limit(Slope);
  if(I>0) {
   Lines.Ribbon(Last,Rim,7,7,Edge,Edge);
   Lines.Ribbon(Last*Left,Rim*Left,4,4,Foam,Foam);
  }
  Last=Rim;
 }
 Lines.Apply(Signal);
}

void ACultBokrugDrowned::Tick(float Dt) {
 Super::Tick(Dt);auto* P=Cast<ACultUlhuPlayerPawn>(GetOwner());if(!P)return;
 if(!Enabled(P)) {if(HasAuthority())Destroy();else SetActorHiddenInGame(true);return;}
 if(!Match.IsValid())Match=ACultMatchDirector::Find(GetWorld());
 if(Match.IsValid()&&Match->IsOver()){if(HasAuthority())Destroy();else SetActorHiddenInGame(true);return;}
 if(!HasAuthority()&&IsHidden()) SetActorHiddenInGame(false);
 const float Time=Now(GetWorld());
 if(HasAuthority()&&Pending) {
  const auto* F=Match.IsValid()?Match->Fighter(P):nullptr;
  if(!F||F->Deaths!=SourceLife||!Match->CanAct(P))Pending=false;
  else if(CultBokrug::Due(Pending,Time,Deadline,true,true,true))Resolve(P);
  if(!Pending) ForceNetUpdate();
 }
 DrawRipple(P,Time);
 if(!Model.IsValid()) {TArray<AActor*> Attached;P->GetAttachedActors(Attached);for(auto* A:Attached)if(auto* M=Cast<ACultCharacterModel>(A))Model=M;}
 if(!Model.IsValid())return;
 if(Rest.IsEmpty()) {for(auto Part:Model->Parts())Rest.Add(Part->GetRelativeTransform());AddTickPrerequisiteActor(Model.Get());}
 const auto& A=P->AttackPlayback();const bool Rock=A.Move==CultAttackMotion::EMove::Heavy;
 const auto G=CultBokrug::Pose(Rock?GetWorld()->GetTimeSeconds()-A.Began:-1,A.Contact,A.Duration,P->IsAimingSecondary());
 // Static selected body/eyes move together. Existing skeletal branch is left
 // to its own linked clips; never offset eyes independently or move capsule.
 for(int I=0;I<Model->Parts().Num()&&I<Rest.Num();++I) if(Cast<UStaticMeshComponent>(Model->Parts()[I])) {
  Model->Parts()[I]->SetRelativeLocation(Rest[I].GetLocation()+FVector(-3*G.Lower-5*G.Recoil,0,-3*G.Lower));
 }
 if(P->IsLocallyControlled()&&!ViewAttempted)BuildView(P);
 if(ViewMuzzle) {ViewMuzzle->SetVisibility(P->IsLocallyControlled()&&!P->IsThirdPerson()&&!P->IsIncapacitated()&&!P->IsHidden());ViewMuzzle->SetRelativeLocation(FVector(68-3*G.Lower-4*G.Recoil,0,-39-2*G.Lower));}
}
void ACultBokrugDrowned::EndPlay(const EEndPlayReason::Type Reason) {
 if(Model.IsValid())for(int I=0;I<Model->Parts().Num()&&I<Rest.Num();++I)if(Cast<UStaticMeshComponent>(Model->Parts()[I]))Model->Parts()[I]->SetRelativeLocation(Rest[I].GetLocation());
 Super::EndPlay(Reason);
}
