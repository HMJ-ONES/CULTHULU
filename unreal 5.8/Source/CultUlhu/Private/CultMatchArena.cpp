#include "CultMatchDirector.h"
#include "CultBattlefieldLayout.h"
#include "CultSceneLighting.h"
#include "CultMatchSurfaces.h"
#include "CultMatchBackdrop.h"
#include "CultJungleCliffs.h"
#include "CultMobaRoute.h"
#include "CultMobaJungle.h"
#include "CultDominationRoute.h"
#include "CultDominationArt.h"
#include "CultDominationFinish.h"
#include "CultDominationSanctuary.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/TextRenderComponent.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Components/SkyLightComponent.h"
#include "Components/LightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/ExponentialHeightFog.h"
#include "Components/ExponentialHeightFogComponent.h"

void ACultMatchDirector::BuildArena(UWorld* W,ECultPlayMode Mode) {
 const bool Moba=Mode==ECultPlayMode::Dotgoo;
 // A stable exposure keeps dark stone dark instead of lifting every courtyard
 // to white. Scope this presentation to matches, preserving the authored level.
 auto* Grade=W->SpawnActor<APostProcessVolume>(); Grade->bUnbound=true; Grade->Priority=100;
 auto& Settings=Grade->Settings;
 Settings.bOverride_AutoExposureMethod=true; Settings.AutoExposureMethod=AEM_Manual;
 Settings.bOverride_AutoExposureApplyPhysicalCameraExposure=true; Settings.AutoExposureApplyPhysicalCameraExposure=false;
 Settings.bOverride_AutoExposureBias=true; Settings.AutoExposureBias=Moba?.75f:.40f;
 Settings.bOverride_BloomIntensity=true; Settings.BloomIntensity=.25f;
 Settings.bOverride_VignetteIntensity=true; Settings.VignetteIntensity=.18f;
 bool Moon=false;
 for(TActorIterator<ADirectionalLight> It(W);It;++It) {
  auto* Light=It->GetLightComponent(); Light->SetMobility(EComponentMobility::Movable); Light->SetIntensity(Moon?0.f:(Moba?2.5f:2.f));
  Light->SetLightColor(Moba?FLinearColor(.65f,.78f,.85f):FLinearColor(.57f,.71f,.91f)); Moon=true;
 }
 CultSceneLighting::Ambient(W,Moba?.6f:.36f,Moba?FLinearColor(.72f,.82f,1.f):FLinearColor(.52f,.66f,.85f));
 if(!Moba) for(int Side:{-1,1}) {
  // Two bounded, shadow-free approach fills lift silhouettes, not exposure.
  auto* Fill=W->SpawnActor<APointLight>(FVector(Side*12000,0,3200),FRotator::ZeroRotator);
  auto* Light=Fill->PointLightComponent.Get();Light->SetMobility(EComponentMobility::Movable);
  Light->SetIntensity(18000);Light->SetAttenuationRadius(9000);Light->SetLightColor(FLinearColor(.42f,.58f,.64f));Light->SetCastShadows(false);
  Fill->Tags.Append({TEXT("MatchArena"),TEXT("CultDominationApproachFill")});
  auto* Spawn=W->SpawnActor<APointLight>(FVector(Side*23000,0,2400),FRotator::ZeroRotator);
  auto* Guide=Spawn->PointLightComponent.Get();Guide->SetMobility(EComponentMobility::Movable);
  Guide->SetIntensity(14000);Guide->SetAttenuationRadius(6500);Guide->SetLightColor(FLinearColor(.32f,.46f,.61f));Guide->SetCastShadows(false);
  Spawn->Tags.Append({TEXT("MatchArena"),TEXT("CultDominationSpawnFill")});
 }
 for(TActorIterator<ASkyAtmosphere> It(W);It;++It) It->GetComponent()->SetVisibility(false);
 bool Fog=false;
 auto SetFog=[](UExponentialHeightFogComponent* C) {
  C->SetFogDensity(.004f); C->SetFogHeightFalloff(.04f); C->SetStartDistance(14000);
  C->SetFogInscatteringColor(FLinearColor(.022f,.038f,.043f));
 };
 for(TActorIterator<AExponentialHeightFog> It(W);It;++It) { SetFog(It->GetComponent()); Fog=true; }
 if(!Fog) SetFog(W->SpawnActor<AExponentialHeightFog>()->GetComponent());
 auto Mesh=[&](const TCHAR* Shape,FVector Position,FVector Scale,FLinearColor Color,bool Collision) {
  auto* A=W->SpawnActor<AStaticMeshActor>(Position,FRotator::ZeroRotator); auto* C=A->GetStaticMeshComponent(); C->SetMobility(EComponentMobility::Movable);
  C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Shape)); C->SetWorldScale3D(Scale);
  auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_ArenaSurface"));
  if(!Base) Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial"));
  auto* Material=UMaterialInstanceDynamic::Create(Base,A); Material->SetVectorParameterValue(TEXT("Color"),Color); C->SetMaterial(0,Material);
  // Arena meshes are spawned during InitGame, before standalone registration
  // finishes. Persist the intended profile: BlockAll otherwise restores collision
  // on decorative lane paint/base discs and embeds every spawning creep.
  C->SetCollisionProfileName(Collision?TEXT("BlockAll"):TEXT("NoCollision"));
  C->SetCollisionEnabled(Collision?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
  A->SetActorEnableCollision(Collision);
  if(Collision) A->Tags.Add(TEXT("CultMatchStoneSurface")); A->Tags.Add(TEXT("MatchArena")); return A;
 };
 // Domination's two entrances are actual holes, rather than ramps buried
 // beneath a single collision plane. Shared tile edges avoid cracks.
 auto FloorTile=[&](FVector Center,FVector Size) {
  auto* A=Mesh(TEXT("/Engine/BasicShapes/Cube"),Center,Size/100,FLinearColor(.055f,.085f,.10f),true);
  A->Tags.Add(TEXT("CultMatchFloor")); A->Tags.Add(TEXT("CultTerrain")); return A;
 };
 if(Moba) FloorTile(FVector(0,0,-150),FVector(120000,69000,300))->Tags.Add(TEXT("CultMatchRockSurface"));
 else {
  const float Xs[]={-48000,-14000,-3500,3500,14000,48000},Ys[]={-45000,-24000,-15500,-14000,-9500,9500,14000,15500,24000,45000};
  for(int X=0;X<UE_ARRAY_COUNT(Xs)-1;++X) for(int Y=0;Y<UE_ARRAY_COUNT(Ys)-1;++Y) {
   const float AX=FMath::Abs((Xs[X]+Xs[X+1])*.5f),AY=FMath::Abs((Ys[Y]+Ys[Y+1])*.5f);
   const bool EndEntrance=AX<3500&&AY>14000&&AY<24000;
   const bool KeepEntrance=AX>3500&&AX<14000&&AY>9500&&AY<15500;
   if(EndEntrance||KeepEntrance) continue;
   FloorTile(FVector((Xs[X]+Xs[X+1])*.5f,(Ys[Y]+Ys[Y+1])*.5f,-150),FVector(Xs[X+1]-Xs[X],Ys[Y+1]-Ys[Y],300));
  }
  FloorTile(FVector(0,0,-5150),FVector(7000,28000,300));
 }

 for(int Team=0;Team<2;++Team) {
  float X=(Team==0?-1:1)*(Moba?30000:23000); FLinearColor Color=Team?FLinearColor(.55f,.13f,.055f):FLinearColor(.04f,.26f,.4f);
  Mesh(TEXT("/Engine/BasicShapes/Cylinder"),FVector(X,0,4),FVector(68,68,.08f),Color,false);
  // Temple silhouettes frame the spawn without blocking exits.
  for(int I:{-1,1}) { Mesh(TEXT("/Engine/BasicShapes/Cylinder"),FVector(X,I*4500,2200),FVector(8,8,44),Color,true); Mesh(TEXT("/Engine/BasicShapes/Cone"),FVector(X,I*4500,4700),FVector(14,14,12),Color,false); }
 }
 if(Moba) {
  for(int Lane=0;Lane<3;++Lane) for(int I=0;I<FCultMobaRoute::Segments;++I) {
   const FVector A=FCultMobaRoute::Knot(Lane,I),B=FCultMobaRoute::Knot(Lane,I+1),D=B-A;
   auto* Road=Mesh(TEXT("/Engine/BasicShapes/Cube"),(A+B)*.5f+FVector(0,0,4),FVector((D.Size()+80)/100,32,.08f),FLinearColor(.11f,.17f,.18f),false);
   Road->SetActorRotation(D.Rotation()); Road->Tags.Add(TEXT("CultMobaRoad")); Road->Tags.Add(TEXT("CultMatchStoneSurface"));
   // Overlapping round shoulders hide segment seams without affecting collision.
   Mesh(TEXT("/Engine/BasicShapes/Cylinder"),A+FVector(0,0,4),FVector(32,32,.08f),FLinearColor(.11f,.17f,.18f),false)->Tags.Add(TEXT("CultMatchStoneSurface"));
  }
  // Lane roads stay flat; their intervening jungle is a set of true cliffs.
  // Enter by broad ramps from mid or the outer lane instead of walking through scenery.
  for(int Camp=0;Camp<FCultMobaJungle::Camps;++Camp) {
   const auto Ground=FCultMobaJungle::Ground(Camp);
   CultJungleCliffs::Build(W,Camp);
   for(bool Outer:{false,true}) {
    const auto Start=FCultMobaJungle::Entry(Camp,Outer),End=FCultMobaJungle::Crest(Camp,Outer),D=End-Start;
    auto* Ramp=Mesh(TEXT("/Engine/BasicShapes/Cube"),(Start+End)*.5f-FVector(0,0,150),FVector(D.Size()/100,28,3),FLinearColor(.12f,.17f,.14f),true);
    Ramp->SetActorRotation(D.Rotation()); Ramp->Tags.Add(TEXT("CultMatchWalkSurface")); Ramp->Tags.Add(TEXT("CultMobaJungleRamp"));
   }
   for(int XSide:{-1,1}) for(int YSide:{-1,1}) {
    auto* Rock=Mesh(TEXT("/Engine/BasicShapes/Sphere"),Ground+FVector(XSide*2600,YSide*1200,1000),FVector(10,13,20),FLinearColor(.09f,.13f,.14f),true);
    Rock->Tags.Add(TEXT("CultMobaGeology")); Rock->GetStaticMeshComponent()->SetVisibility(false);
   }
  }
 } else {
  const FLinearColor Stone(.085f,.115f,.135f),Trim(.24f,.32f,.33f),Seal(.58f,.48f,.25f);
  auto Box=[&](FVector Center,FVector Size,FLinearColor Color,bool Solid=true) { return Mesh(TEXT("/Engine/BasicShapes/Cube"),Center,Size/100,Color,Solid); };
  auto WalkSurface=[&](FVector Center,FVector Size) { auto* A=Box(Center,Size,Stone); A->Tags.Add(TEXT("CultMatchWalkSurface")); return A; };
  // Objective paint is exactly the scoring rectangle, including its corners.
  const auto E=CaptureHalfExtent();
  Box(FVector(0,0,4),FVector(E.X*2,E.Y*2,8),FLinearColor(.14f,.20f,.22f),false)->Tags.Add(TEXT("CultMatchStoneSurface"));
  for(int Side:{-1,1}) {
   Box(FVector(Side*E.X,0,16),FVector(65,E.Y*2,24),Seal,false);
   Box(FVector(0,Side*E.Y,16),FVector(E.X*2,65,24),Seal,false);
  }
  // One objective on two levels. The open southern approach still reaches the
  // ground seal, while short rock jumps at either end reach the upper altar.
  const auto Top=CapturePlatformTop();
  const auto Upper=CapturePlatformHalfExtent();
  auto* Altar=WalkSurface(Top-FVector(0,0,240),FVector(Upper.X*2,Upper.Y*2,480));
  Altar->Tags.Add(TEXT("CultDominationCapturePlatform"));
  for(int Side:{-1,1}) {
   Box(Top+FVector(0,Side*(Upper.Y-55),10),FVector(Upper.X*2,80,20),Seal,false);
   Box(Top+FVector(Side*(Upper.X-60),0,10),FVector(80,Upper.Y*2,20),Seal,false);
   Box(FVector(Side*3100,Top.Y+940,Top.Z*.5f),FVector(420,320,Top.Z),Stone);
   for(int Step=0;Step<CaptureRockCount;++Step) {
    const FVector Crest=CaptureRockTop(Side,Step);
    const float Height=Crest.Z;
    auto* Rock=WalkSurface(Crest-FVector(0,0,Height*.5f),FVector(1180,1950-100*Step,Height));
    Rock->Tags.Append({TEXT("CultDominationCaptureStep"),TEXT("CultMatchRockSurface")});
    Rock->GetStaticMeshComponent()->CanCharacterStepUpOn=ECB_No;
    Rock->SetActorRotation(FRotator(0,Side*(Step%2?5.f:-6.f),0));
    auto* Scree=Mesh(TEXT("/Engine/BasicShapes/Sphere"),Crest+FVector(0,930,-Height*.55f),
       FVector(6.f,4.f,Height*.004f),FLinearColor(.071f,.095f,.107f),false);
    Scree->Tags.Append({TEXT("CultMatchStoneSurface"),TEXT("CultMatchRockSurface")});
   }
  }
  // Broken nave walls split the exposed direct approach from two wide flanks.
  // Gaps are scaled for the largest 30m entity, rather than human-sized doors.
  for(int Side:{-1,1}) {
   for(int End:{-1,1}) Box(FVector(Side*10500,End*2400,2300),FVector(1000,2200,4600),Stone);
   for(int End:{-1,1}) Box(FVector(Side*4300,End*6500,1800),FVector(3400,1300,3600),Stone);
  }
  // Four ramped keeps. The roof is a fighting deck; the spacious crypt beneath
  // is a covered through-route, open at both X ends. No invisible blocking art.
  for(int Team:{-1,1}) for(int Side:{-1,1}) {
   FVector Center(Team*10500,Side*12500,5500);
   auto* Deck=WalkSurface(Center,FVector(10000,8000,1000)); Deck->Tags.Add(TEXT("CultDominationDeck"));
   for(int Edge:{-1,1}) {
    Box(FVector(Center.X,Center.Y+Edge*3500,2500),FVector(10000,1000,5000),Stone);
    // Low crenellations provide cover without hiding the central landmark.
    for(int C=0;C<4;++C) if(Edge!=Side||C==0||C==3) Box(FVector(Center.X-3900+C*2600,Center.Y+Edge*3500,6600),FVector(1300,1000,1200),Trim);
   }
   // Outer ramp climbs 60m over 100m: reachable with normal walking, no jump.
   const FVector Start(Center.X,Side*26500,0),End(Center.X,Side*16500,6000);
   const FVector Along=End-Start; const float Length=Along.Size();
   auto* Ramp=WalkSurface((Start+End)*.5f-FVector(0,0,250),FVector(Length,6000,500));
   Ramp->SetActorRotation(Along.Rotation()); Ramp->Tags.Add(TEXT("CultDominationRamp"));
   // Overpass joins the pair of keeps across the outer flank. 50m headroom
   // makes a real sheltered route underneath for even the tallest roster hero.
  }
  for(int Side:{-1,1}) {
   auto* Bridge=WalkSurface(FVector(0,Side*12500,5500),FVector(11000,5000,1000)); Bridge->Tags.Add(TEXT("CultDominationOverpass"));
   // Connected forward balconies provide crossing/drop routes above the seal.
   // Original ranged kits use the lower perches, not this 60m elevation.
   auto* Overlook=WalkSurface(FVector(0,Side*8500,5500),FVector(6000,4000,1000)); Overlook->Tags.Add(TEXT("CultDominationOverlook"));
   for(int Edge:{-1,1}) Box(FVector(Edge*2800,Side*8400,6650),FVector(600,1800,1300),Trim);
   for(int End:{-1,1}) Box(FVector(End*3500,Side*15500,2500),FVector(1000,1000,5000),Stone);
  }
  // Low side perches respect the original 16-25m weapons. The centre gap
  // remains open, and both teams can reach or counter these via ground ramps.
  for(int Side:{-1,1}) for(int Home:{-1,1}) {
   const FVector Perch=FCultDominationRoute::Perch(Home,Side),Start=FCultDominationRoute::PerchRamp(Home,Side),End(Home*4500,Side*5000,900),D=End-Start;
   auto* Ledge=WalkSurface(Perch-FVector(0,0,450),FVector(2400,1800,900)); Ledge->Tags.Add(TEXT("CultDominationFiringPerch"));
   const FVector Normal=FVector(-D.Z*D.X,0,D.SizeSquared2D()).GetSafeNormal();
   auto* Ramp=WalkSurface((Start+End)*.5f-Normal*100,FVector(D.Size(),1800,200)); Ramp->SetActorRotation(D.Rotation()); Ramp->Tags.Add(TEXT("CultDominationPerchRamp"));
  }
  // The catacomb has 47m clear height under the surface slab. Both ends
  // rise at 26.6 degrees, allowing the entire roster to walk out normally.
  for(int Side:{-1,1}) {
   const FVector Start(0,Side*24000,0),End(0,Side*14000,-5000),Along=End-Start;
   const FVector Normal=FVector(-Along.Z*Along.X,-Along.Z*Along.Y,Along.SizeSquared2D()).GetSafeNormal();
   auto* Ramp=WalkSurface((Start+End)*.5f-Normal*150,FVector(Along.Size(),7000,300));
   Ramp->SetActorRotation(Along.Rotation()); Ramp->Tags.Add(TEXT("CultDominationTunnelRamp"));
   for(const FVector2D Span:{FVector2D(-24000,-15500),FVector2D(-9500,9500),FVector2D(15500,24000)})
    Box(FVector(Side*3900,(Span.X+Span.Y)*.5f,-2650),FVector(800,Span.Y-Span.X,4700),Stone);
   // Edge guides identify the descent from the outer courtyard.
   for(int Edge:{-1,1}) Box(FVector(Edge*3300,Side*24000,80),FVector(90,1600,160),Seal,false);
  }
  for(int Side:{-1,1}) for(int End:{-1,1}) {
   const float Y=Side*FCultDominationRoute::BranchY;
   const FVector Start(End*FCultDominationRoute::JunctionX,Y,FCultDominationRoute::Depth),Finish(End*FCultDominationRoute::CrestX,Y,0),D=Finish-Start;
   const FVector Normal=FVector(-D.Z*D.X,0,D.SizeSquared2D()).GetSafeNormal();
   const auto Color=End<0?FLinearColor(.07f,.24f,.3f):FLinearColor(.32f,.16f,.09f);
   auto* Ramp=WalkSurface((Start+Finish)*.5f-Normal*150,FVector(D.Size(),6000,300));
   Ramp->SetActorRotation(D.Rotation()); Ramp->Tags.Add(TEXT("CultDominationCryptRamp"));
   FloorTile(FVector(End*4000,Y,-5150),FVector(1000,6000,300));
   for(int Edge:{-1,1}) {
    Box(FVector(End*8750,Y+Edge*3400,-2650),FVector(10500,800,4700),Stone);
    auto* Guide=Box((Start+Finish)*.5f+FVector(0,Edge*2700,12),FVector(D.Size(),70,14),Color,false);
    Guide->SetActorRotation(D.Rotation());
   }
   // Distinctive portal framing, without shrinking the 60m clear opening.
   Box(FVector(End*14300,Y,4300),FVector(500,6000,400),Trim);
   for(int Edge:{-1,1}) {
    auto* Pillar=Box(FVector(End*14300,Y+Edge*2750,2100),FVector(500,500,4200),Trim);
    // Retained column art supplies the surface; the matching proxy supplies collision.
    Pillar->GetStaticMeshComponent()->SetVisibility(false);
   }
  }
  // Recessed side buttresses interrupt long views without blocking the main walk.
  for(int Side:{-1,1}) {
   auto* Buttress=Box(FVector(Side*2850,Side*5500,-3000),FVector(900,900,4000),Trim);
   Buttress->GetStaticMeshComponent()->SetVisibility(false);
  }
  for(int Y=-12000;Y<=12000;Y+=6000) {
   // Recessed cool lights keep enemies readable below the opaque roof.
   auto* Light=W->SpawnActor<APointLight>(FVector(0,Y,-1200),FRotator::ZeroRotator);
   auto* C=Light->PointLightComponent.Get(); C->SetMobility(EComponentMobility::Movable);
   C->SetIntensity(18000); C->SetAttenuationRadius(8500); C->SetLightColor(FLinearColor(.2f,.65f,.72f)); C->SetCastShadows(false);
   Light->Tags.Add(TEXT("MatchArena"));
   for(int Side:{-1,1}) Box(FVector(Side*3420,Y,-2600),FVector(60,1200,90),FLinearColor(.3f,.7f,.75f),false);
  }
  // Solid perimeter keeps the player on the arena; safety relocation is a fallback.
  for(int Side:{-1,1}) {
   Box(FVector(Side*48000,0,8000),FVector(1600,90000,16000),Stone);
   Box(FVector(0,Side*45000,8000),FVector(96000,1600,16000),Stone);
  }
 }
 auto Art=[&](const FString& Name,FVector Ground,FVector Dimensions,float Yaw) {
  FString Path=TEXT("/Game/CultUlhu/World/")+Name+TEXT("/StaticMeshes/")+Name;
  auto* Asset=LoadObject<UStaticMesh>(nullptr,*Path); if(!Asset) return;
  FVector Size=Asset->GetBoundingBox().GetSize(); FVector Scale(Dimensions.X/FMath::Max(1.,Size.X),Dimensions.Y/FMath::Max(1.,Size.Y),Dimensions.Z/FMath::Max(1.,Size.Z));
  Ground.Z-=Asset->GetBoundingBox().Min.Z*Scale.Z;
  auto* A=W->SpawnActor<AStaticMeshActor>(Ground,FRotator(0,Yaw,0)); auto* C=A->GetStaticMeshComponent(); C->SetMobility(EComponentMobility::Movable); C->SetForceDisableNanite(true); C->SetStaticMesh(Asset); C->SetWorldScale3D(Scale); C->SetCollisionEnabled(ECollisionEnabled::NoCollision); A->Tags.Add(TEXT("MatchArena"));
 };
 if(!Moba) {
  for(int Side:{-1,1}) for(int End:{-1,1}) for(int Edge:{-1,1})
   Art(TEXT("ruined-column-b"),FVector(End*14300,Side*12500+Edge*2750,0),FVector(500,500,4200),0);
  for(int Side:{-1,1}) Art(TEXT("ruined-column-b"),FVector(Side*2850,Side*5500,-5000),FVector(900,900,4000),0);
 }
 if(Moba) for(int Camp=0;Camp<FCultMobaJungle::Camps;++Camp) for(int XSide:{-1,1}) for(int YSide:{-1,1}) {
  Art(TEXT("cave-rock-tall-a"),FCultMobaJungle::Ground(Camp)+FVector(XSide*2600,YSide*1200,0),FVector(1000,1300,2200),XSide*35+YSide*15);
 }
 for(int Team=0;Team<2;++Team) {
  float X=(Team?1:-1)*(Moba?36000:29000); Art(TEXT("arch-dungeon"),FVector(X,0,0),FVector(2000,7800,6500),90);
  for(int Side:{-1,1}) { Art(TEXT("tower-square-mid"),FVector(X,Side*6500,0),FVector(2300,2300,10000),0); Art(TEXT("crypt-ruined"),FVector(X,Side*10000,0),FVector(5000,5000,6000),Team?180:0); }
 }
 for(float X:{-14000.f,14000.f}) for(int Side:{-1,1}) Art(TEXT("ruined-column-b"),FVector(X,Side*19500,0),FVector(900,900,6500),0);
 CultBattlefieldLayout::Build(W,Moba);
 CultMatchBackdrop::Build(W,Moba);
 CultMatchSurfaces::Apply(W,CultMatchSurfaces::Enabled(),!Moba);
 if(!Moba) { CultDominationArt::Build(W); CultDominationFinish::Build(W); CultDominationSanctuary::Build(W); }
}

