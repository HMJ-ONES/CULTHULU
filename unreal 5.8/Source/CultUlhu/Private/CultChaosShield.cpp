#include "CultChaosShield.h"
#include "CultCombatCredit.h"
#include "TimerManager.h"
#include "CultRhanPolicy.h"
#include "CultDagonPolicy.h"
#include "CultAbilityFilaments.h"
#include "CultMatchDirector.h"
#include "CultAbilityFX.h"
#include "CultMatchUnit.h"
#include "CultPopulation.h"
#include "CultUlhuPlayerPawn.h"
#include "Components/BoxComponent.h"
#include "Materials/MaterialInterface.h"
#include "Net/UnrealNetwork.h"
#include "ProceduralMeshComponent.h"
#include "KismetProceduralMeshLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace {
int ProjectileFaction(const AActor* Source) {
 if(auto* Pawn=Cast<ACultUlhuPlayerPawn>(Source)) return Pawn->GetFaction();
 if(auto* Unit=Cast<ACultMatchUnit>(Source)) return Unit->Team;
 if(auto* Follower=Cast<ACultPopulation>(Source)) return Follower->GetFaction();
 return INDEX_NONE;
}
}

ACultChaosShield::ACultChaosShield() {
 bReplicates=true;
 SetNetCullDistanceSquared(FMath::Square(100000.f));
 Collision=CreateDefaultSubobject<UBoxComponent>(TEXT("ProjectileSurface"));
 SetRootComponent(Collision);
 Collision->SetBoxExtent(FVector(45,HalfWidth,Height*.5f));
 Collision->SetCollisionObjectType(ECC_GameTraceChannel1);
 Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
 Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
 Collision->SetGenerateOverlapEvents(false);
 Collision->SetCanEverAffectNavigation(false);
 Surface=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("Veil"));
 Surface->SetupAttachment(Collision);
 Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Surface->SetCastShadow(false);
 Surface->SetCanEverAffectNavigation(false);
}

void ACultChaosShield::Initialize(int InFaction,float Integrity) {
 Faction=InFaction;
 Remaining=Capacity=Integrity;
}
void ACultChaosShield::ConfigureFossilVeil(FVector Ground) {
 const auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner());
 const auto* Match=ACultMatchDirector::Find(GetWorld());
 if(!HasAuthority()||HasActorBegunPlay()||FossilVariant||SolidShell||Ground.ContainsNaN()||!Pawn||Pawn->GetCharacterId()!=TEXT("rhan_tegoth")||!Match||Match->Mode()!=ECultPlayMode::Domination||!Match->CanAct(Pawn))return;
 const FVector Feet=Pawn->FeetLocation();
 FossilVariant=uint8(CultRhan::Variant(FVector::Dist2D(Feet,Ground),Ground.Z-Feet.Z));
}
void ACultChaosShield::MakeShell(float InHeight) {
 SolidShell=true;ShellHeight=InHeight;
 Collision->SetBoxExtent(FVector(70,HalfWidth,ShellHeight*.5f));
 Collision->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
 Collision->SetCollisionResponseToAllChannels(ECR_Block);
}

void ACultChaosShield::BeginPlay() {
 Super::BeginPlay();
 if(HasAuthority()) {
  const float Seconds=CultRhan::Seconds(Lifetime,FossilVariant);
  SetLifeSpan(Seconds);
  if(FossilVariant&&!SolidShell) {
   // Two one-shot callbacks share the lifespan clock. Weak delegates cannot
   // advance a broken or replaced veil. Guests receive the current stage.
   FTimerHandle Warning,Final;
   GetWorldTimerManager().SetTimer(Warning,FTimerDelegate::CreateWeakLambda(this,[this](){AdvanceErosion(1);}),
    Seconds-CultRhan::WarningLead,false);
   GetWorldTimerManager().SetTimer(Final,FTimerDelegate::CreateWeakLambda(this,[this](){AdvanceErosion(2);}),
    Seconds-CultRhan::FinalLead,false);
  }
 }
 if(GetNetMode()!=NM_DedicatedServer) {
  auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_AbilityFilament"));
  if(Material&&!SolidShell) Surface->SetMaterial(0,Material);
  UpdateAppearance();
 }
}

void ACultChaosShield::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const {
 Super::GetLifetimeReplicatedProps(OutLifetimeProps);
 DOREPLIFETIME_CONDITION(ACultChaosShield,Faction,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultChaosShield,Capacity,COND_InitialOnly);
 DOREPLIFETIME_CONDITION(ACultChaosShield,FossilVariant,COND_InitialOnly);
 DOREPLIFETIME(ACultChaosShield,ErosionStage);
 DOREPLIFETIME(ACultChaosShield,Remaining);
 DOREPLIFETIME(ACultChaosShield,SolidShell);DOREPLIFETIME(ACultChaosShield,ShellHeight);
}

void ACultChaosShield::AdvanceErosion(uint8 Stage) {
 if(!HasAuthority()||IsActorBeingDestroyed()||Remaining<=0||Stage<=ErosionStage) return;
 ErosionStage=Stage;
 if(GetNetMode()!=NM_DedicatedServer) UpdateAppearance();
 ForceNetUpdate();
}

void ACultChaosShield::Absorb(float Amount,AActor* Source,const FHitResult* Contact) {
 if(!HasAuthority()||Remaining<=0||Amount<=0) return;
 Remaining=FMath::Max(0.f,Remaining-Amount);
 if(Source) CultCombatCredit::BarrierContact(Source,GetOwner(),Remaining<=0);
 if(auto* Pawn=Cast<ACultUlhuPlayerPawn>(GetOwner())) {
  using namespace CultAbilityFX;
  const uint8 Style=uint8(SolidShell?ELook::Tide:FossilVariant?ELook::Chitin:ELook::Dread);
  if(Remaining<=0) {
   Pawn->EmitAbilityBurst(Style,uint8(EEvent::Shatter),GetActorLocation(),GetActorForwardVector(),700.f);
  } else if(Contact&&Contact->GetActor()==this) {
   const FVector Normal=Contact->ImpactNormal.IsNearlyZero()?GetActorForwardVector():FVector(Contact->ImpactNormal);
   Pawn->EmitAbilityBurst(Style,uint8(EEvent::Block),Contact->ImpactPoint,Normal,170.f);
  }
 }
 if(Remaining<=0) {
  Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
  Destroy();
 } else {
  UpdateAppearance();
  ForceNetUpdate();
 }
}

bool ACultChaosShield::FirstHostile(UWorld* World,AActor* Source,FVector Start,FVector End,
 const FCollisionShape& Shape,FQuat Rotation,FHitResult& Hit) {
 FCollisionQueryParams Query(SCENE_QUERY_STAT(CultChaosShield),false,Source);
 const int Team=ProjectileFaction(Source);
 // Object sweeps stop at the first panel. Retrace past allied panels to
 // find the first hostile one along this same physical flight segment.
 while(World->SweepSingleByObjectType(Hit,Start,End,Rotation,
   FCollisionObjectQueryParams(ECC_GameTraceChannel1),Shape,Query)) {
  auto* Shield=Cast<ACultChaosShield>(Hit.GetActor());
  if(!Shield) return false;
  if(Shield->SolidShell||Team<0||Team!=Shield->Faction) return true;
  Query.AddIgnoredActor(Shield);
 }
 return false;
}

void ACultChaosShield::DrawShellIntegrity() {
 // Keep the stone in section zero (or ShellArt). The rim has no collision.
 if(!Surface->GetMaterial(1)) {
  auto* Filament=CultAbilityFX::FilamentMaterial();
  if(!Filament) return;
  Surface->SetMaterial(1,Filament);
 }
 CultAbilityFX::FFilaments Rim;
 const float Half=ShellHeight*.5f;
 const float Width=FMath::Min(12.f,Half*.025f);
 const FLinearColor Edge(.08f,.68f,.65f,.68f);
 for(int Face:{-1,1}) {
  const float X=Face*74.f;
  const float Top=Half-Width;
  Rim.Ribbon(FVector(X,-HalfWidth,Top),FVector(X,HalfWidth,Top),Width,Width,Edge,Edge);
  for(int Side:{-1,1}) {
   const float Y=Side*(HalfWidth-Width);
   Rim.Ribbon(FVector(X,Y,-Half),FVector(X,Y,Half),Width,Width,Edge,Edge);
   for(int Rib=0;Rib<4;++Rib) {
    const float Fill=CultDagon::ShellFill(Remaining,Capacity,Rib);
    const float Z=Half*(-.75f+.5f*Rib);
    const FVector Root(X,Y,Z);
    const FVector Span(0,-Side*HalfWidth*.15f,Half*.09f);
    const FLinearColor Dim(.06f,.33f,.37f,.32f);
    if(Fill<1) Rim.Ribbon(Root+Span*Fill,Root+Span,Width,Width*.45f,Dim,Dim);
    if(Fill>0) {
     const FLinearColor Pearl(.52f,1.f,.82f,.93f);
     Rim.Ribbon(Root,Root+Span*Fill,Width*1.6f,Width*.75f,Pearl,Edge);
    }
   }
  }
 }
 Surface->CreateMeshSection_LinearColor(1,Rim.Vertices,Rim.Indices,Rim.Normals,Rim.UVs,Rim.Colors,Rim.Tangents,false,false);
}

void ACultChaosShield::UpdateAppearance() {
 if(SolidShell) {
  // Durability replication changes only the ribs. Rebuild the physical
  // shell and fitted art only on initial placement or a height correction.
  if(BuiltShellHeight==ShellHeight) {
   if(GetNetMode()!=NM_DedicatedServer) DrawShellIntegrity();
   return;
  }
  MakeShell(ShellHeight);
  BuiltShellHeight=ShellHeight;
  if(GetNetMode()==NM_DedicatedServer) return;
  DrawShellIntegrity();
  if(auto* Asset=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/CultUlhu/Abilities/Dagon20261203/SM_AbyssalShell.SM_AbyssalShell"))) {
   if(!ShellArt) {ShellArt=NewObject<UStaticMeshComponent>(this);AddInstanceComponent(ShellArt);ShellArt->SetupAttachment(Collision);ShellArt->SetCollisionEnabled(ECollisionEnabled::NoCollision);ShellArt->SetCanEverAffectNavigation(false);ShellArt->SetCastShadow(false);ShellArt->RegisterComponent();}
   ShellArt->SetStaticMesh(Asset);const auto Bounds=Asset->GetBoundingBox();const auto Size=Bounds.GetSize();
   const int Thin=Size.X<Size.Y?(Size.X<Size.Z?0:2):(Size.Y<Size.Z?1:2);
   const FRotator Rotation=Thin==0?FRotator::ZeroRotator:Thin==1?FRotator(0,-90,0):FRotator(90,0,0);
   const FVector Target=Thin==0?FVector(140,HalfWidth*2,ShellHeight):Thin==1?FVector(HalfWidth*2,140,ShellHeight):FVector(ShellHeight,HalfWidth*2,140);
   const FVector Scale=Target/Size;ShellArt->SetRelativeTransform(FTransform(Rotation,-Rotation.RotateVector(Bounds.GetCenter()*Scale),Scale));
   Surface->ClearMeshSection(0);return;
  }
  // Match the fallback silhouette to the full blocking box.
  TArray<FVector> V,N;TArray<int32> I;TArray<FVector2D> UV;TArray<FProcMeshTangent> Tangents;
  UKismetProceduralMeshLibrary::GenerateBoxMesh(FVector(70,HalfWidth,ShellHeight*.5f),V,I,N,UV,Tangents);
  UKismetProceduralMeshLibrary::CalculateTangentsForMesh(V,I,UV,N,Tangents);
  Surface->CreateMeshSection_LinearColor(0,V,I,N,UV,{},Tangents,false,false);
  auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_DominationStone_v2"));
  auto* Material=Base?UMaterialInstanceDynamic::Create(Base,this):nullptr;
  if(!Material) return;
  Material->SetVectorParameterValue(TEXT("Color"),FLinearColor(.28f,.34f,.29f));
  Material->SetScalarParameterValue(TEXT("Masonry"),0);Surface->SetMaterial(0,Material);return;
 }
 if(GetNetMode()==NM_DedicatedServer) return;
 TArray<FVector> Points,Normals;
 TArray<int32> Indices;
 TArray<FVector2D> UV;
 TArray<FLinearColor> Colors;
 const float Strength=FMath::Clamp(Remaining/FMath::Max(1.f,Capacity),0.f,1.f);
 const FLinearColor Violet=FossilVariant==1?FLinearColor(.43f,.29f,.73f,1.f):FossilVariant==2?FLinearColor(.53f,.24f,.75f,1.f):FLinearColor(.48f,.25f,.78f,1.f);
 auto Strip=[&](FVector A,FVector B,FVector Across,float Alpha) {
  const int32 Index=Points.Num();
  Points.Append({A-Across,A+Across,B+Across,B-Across});
  Indices.Append({Index,Index+1,Index+2,Index,Index+2,Index+3});
  UV.Append({{.12f,0},{.88f,0},{.88f,1},{.12f,1}});
  for(int I=0;I<4;++I) { Normals.Add(FVector::ForwardVector); Colors.Add(FLinearColor(Violet.R,Violet.G,Violet.B,Alpha)); }
 };
 const float HalfHeight=Height*.5f;
 Strip(FVector(0,-HalfWidth,0),FVector(0,HalfWidth,0),FVector(0,0,HalfHeight),.16f+.12f*Strength);
 // Keep the blocking boundary legible through the last point of integrity.
 const float EdgeAlpha=.32f+.23f*Strength;
 const float GlyphAlpha=.22f+.23f*Strength;
 for(int Side:{-1,1}) {
  Strip(FVector(0,Side*(HalfWidth-23),-HalfHeight),FVector(0,Side*(HalfWidth-23),HalfHeight),FVector(0,23,0),EdgeAlpha);
  Strip(FVector(0,-HalfWidth,Side*(HalfHeight-23)),FVector(0,HalfWidth,Side*(HalfHeight-23)),FVector(0,0,23),EdgeAlpha);
  const int Extent=CultRhan::MarkRadius(FossilVariant,ErosionStage);
  for(int Mark=-Extent;Mark<=Extent;++Mark) {
   const float Y=Mark*725.f,Z=Side*560.f;
   if(FossilVariant==1) {
    // Two parallel fossil bars vs reaching chevrons; same strips/triangles.
    Strip(FVector(0,Y-175,Z),FVector(0,Y+175,Z),FVector(0,0,17),GlyphAlpha);
    Strip(FVector(0,Y-175,Z+Side*105),FVector(0,Y+175,Z+Side*105),FVector(0,0,17),GlyphAlpha);
   } else {
    Strip(FVector(0,Y-175,Z),FVector(0,Y,Z+Side*225),FVector(0,17,0),GlyphAlpha);
    Strip(FVector(0,Y,Z+Side*225),FVector(0,Y+175,Z),FVector(0,17,0),GlyphAlpha);
   }
  }
 }
 Surface->CreateMeshSection_LinearColor(0,Points,Indices,Normals,UV,Colors,{},false,false);
}
