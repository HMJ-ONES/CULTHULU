#include "CultSkillAttack.h"
#include "CultHasturPolicy.h"
#include "CultCthulhuPolicy.h"
#include "CultGhatanPolicy.h"
#include "CultYogPolicy.h"
#include "CultNodensPolicy.h"
#include "CultShubPolicy.h"
#include "CultDagonCrest.h"
#include "CultUlhuPlayerPawn.h"
#include "CultMatchDirector.h"
#include "CultCharacterModel.h"
#include "CultPrimaryProfile.h"
#include "CultAbilityFilaments.h"
#include "CultMatchUnit.h"
#include "CultPopulation.h"
#include "Components/StaticMeshComponent.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/PlayerController.h"

namespace {
// A low-sided tube is visible from every angle and remains depth tested.
struct FSignalLines {
 TArray<FVector> Vertices,Normals; TArray<int32> Indices; TArray<FVector2D> UV;
 TArray<FLinearColor> Colors; TArray<FProcMeshTangent> Tangents;
 void Line(FVector A,FVector B,float Width) {
  const FVector Axis=(B-A).GetSafeNormal(); if(Axis.IsNearlyZero()) return;
  FVector Right=FVector::CrossProduct(Axis,FVector::UpVector).GetSafeNormal();
  if(Right.IsNearlyZero()) Right=FVector::RightVector;
  const FVector Up=FVector::CrossProduct(Axis,Right).GetSafeNormal();
  const int Base=Vertices.Num();
  for(int End=0;End<2;++End) for(int I=0;I<4;++I) {
   const float Angle=I*PI*.5f; const FVector Normal=Right*FMath::Cos(Angle)+Up*FMath::Sin(Angle);
   Vertices.Add((End?B:A)+Normal*Width); Normals.Add(Normal); UV.Add(FVector2D(I/4.f,End)); Colors.Add(FLinearColor::White); Tangents.Add(FProcMeshTangent(Axis,false));
  }
  for(int I=0;I<4;++I) { const int A0=Base+I,A1=Base+(I+1)%4,B0=A0+4,B1=A1+4; Indices.Append({A0,B0,A1,A1,B0,B1}); }
 }
 void Arc(FVector Center,FVector X,FVector Y,float R,float From,float To,float Width,int N=40) {
  FVector Last=Center+(X*FMath::Cos(From)+Y*FMath::Sin(From))*R;
  for(int I=1;I<=N;++I) { const float A=FMath::Lerp(From,To,I/float(N)); const FVector Next=Center+(X*FMath::Cos(A)+Y*FMath::Sin(A))*R; Line(Last,Next,Width); Last=Next; }
 }
 void Apply(UProceduralMeshComponent* Mesh) {
  const auto* Existing=Mesh->GetProcMeshSection(0);
  // Moving trails keep a stable topology. Update their buffer rather than
  // rebuilding the render proxy and collision data every projectile frame.
  if(Existing&&Existing->ProcVertexBuffer.Num()==Vertices.Num()&&Existing->ProcIndexBuffer.Num()==Indices.Num()) Mesh->UpdateMeshSection_LinearColor(0,Vertices,Normals,UV,Colors,Tangents);
  else Mesh->CreateMeshSection_LinearColor(0,Vertices,Indices,Normals,UV,Colors,Tangents,false);
 }
};
}

void ACultSkillAttack::BuildPresentation() {
 auto* Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_AttackSignal"));
 if(!Base) Base=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_Glow_Eye"));
 SignalMaterial=UMaterialInstanceDynamic::Create(Base,this);
 auto* PC=GetWorld()->GetFirstPlayerController(); auto* Local=PC?Cast<ACultUlhuPlayerPawn>(PC->GetPawn()):nullptr;
 int Team=-1; if(auto* P=Cast<ACultUlhuPlayerPawn>(GetOwner())) Team=P->GetFaction();
 if(auto* U=Cast<ACultMatchUnit>(GetOwner())) Team=U->Team;
 if(auto* U=Cast<ACultPopulation>(GetOwner())) Team=U->GetFaction();
 const bool Friendly=Team>=0&&Team==(Local?Local->GetFaction():0);
 SignalMaterial->SetVectorParameterValue(TEXT("Color"),Friendly?FLinearColor(.08f,.62f,.76f):FLinearColor(1.f,.22f,.07f));
 Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere")));
 Visual->SetMaterial(0,SignalMaterial); Visual->SetWorldScale3D(FVector(Radius/50));
 if(bTideCrest) Visual->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube")));
 if(AbilityLook&&Shape==EShape::Bolt&&RockExtents.X<=0) {
  auto* Core=UMaterialInstanceDynamic::Create(Base,this);
  Core->SetVectorParameterValue(TEXT("Color"),CultAbilityFX::Palette(CultAbilityFX::ELook(AbilityLook)).Tip);
  Core->SetScalarParameterValue(TEXT("Intensity"),1.65f);
  Visual->SetMaterial(0,Core);
 }
 if(Shape==EShape::Bolt&&!WardLocked&&RockExtents.X<=0) {
  const auto* Hero=Cast<ACultUlhuPlayerPawn>(GetOwner());const FString Id=Hero?Hero->GetCharacterId():FString();
  const bool Organic=Id==TEXT("bokrug")||Id==TEXT("mother_hydra")||Id==TEXT("shub_niggurath")||Id==TEXT("mi_go");
  if(Organic) {
   const TCHAR* Path=Id==TEXT("mi_go")?TEXT("/Game/CultUlhu/Projectiles/Visceral20261127/SM_ChitinDart"):TEXT("/Game/CultUlhu/Projectiles/Visceral20261127/SM_AcidGlob");
   if(auto* Mesh=LoadObject<UStaticMesh>(nullptr,Path)) Visual->SetStaticMesh(Mesh);
   if(auto* Wet=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_VisceralGlob"))) {
    auto* Surface=UMaterialInstanceDynamic::Create(Wet,this);
    Surface->SetVectorParameterValue(TEXT("Color"),Id==TEXT("mother_hydra")||Id==TEXT("bokrug")?FLinearColor(.035f,.24f,.13f):FLinearColor(.26f,.32f,.014f));Visual->SetMaterial(0,Surface);
   }
  }
 }
 Visual->SetVisibility(Shape==EShape::Bolt||Shape==EShape::Beam);
 Telegraph=NewObject<UProceduralMeshComponent>(this,TEXT("CommittedAttackSignal"));
 Telegraph->SetupAttachment(RootComponent); Telegraph->SetAbsolute(true,true,true);
 Telegraph->SetCollisionEnabled(ECollisionEnabled::NoCollision); Telegraph->SetCastShadow(false);
 Telegraph->bUseAsyncCooking=false; Telegraph->SetMaterial(0,SignalMaterial); Telegraph->RegisterComponent();
 Telegraph->SetWorldLocation(Origin);
 ApplySignalStyle();
 BuildWarningGeometry(); UpdatePresentation();
}

void ACultSkillAttack::OnRep_Style() { if(SignalMaterial) ApplySignalStyle(); }

void ACultSkillAttack::ApplySignalStyle() {
 using Signal=CultPrimary::ESignal;
 static_assert(CultYog::GateRimSignal>uint8(Signal::Stone),"Gate rim signal must stay distinct from primary styles");
 const auto Style=Signal(SignalStyle);
 if(Style==Signal::Stone) {
  auto* Rock=LoadObject<UStaticMesh>(nullptr,TEXT("/Game/CultUlhu/World/cave-wall-rock/StaticMeshes/cave-wall-rock"));
  if(Rock) {
   Visual->SetStaticMesh(Rock);
   Visual->SetMaterial(0,Rock->GetMaterial(0));
   const FVector Extent=Rock->GetBounds().BoxExtent.ComponentMax(FVector(1));
   Visual->SetRelativeScale3D(RockExtents/Extent);
   Visual->SetRelativeLocation(-Rock->GetBounds().Origin*(RockExtents/Extent));
  }
  Telegraph->SetVisibility(false);
  return;
 }
 FLinearColor Color;
 switch(Style) {
  case Signal::Brine: Color=FLinearColor(.06f,.84f,.58f); break;
  case Signal::Acid: Color=FLinearColor(.68f,1.f,.09f); break;
  case Signal::Gold: Color=FLinearColor(1.f,.69f,.08f); break;
  case Signal::Violet: Color=FLinearColor(.61f,.29f,1.f); break;
  case Signal::Ember: Color=FLinearColor(1.f,.16f,.045f); break;
  default: return;
 }
 SignalMaterial->SetVectorParameterValue(TEXT("Color"),Color);
}

void ACultSkillAttack::BuildWarningGeometry(bool Trail) {
 if(!Telegraph||bLimbStrike) return;
 FSignalLines Lines; const float Width=FMath::Clamp(Reach*.004f,8.f,24.f);
 const FVector D=Direction.GetSafeNormal(); FVector Right=FVector::CrossProduct(D,FVector::UpVector).GetSafeNormal();
 if(Right.IsNearlyZero()) Right=FVector::RightVector;
 const FVector Up=FVector::CrossProduct(Right,D).GetSafeNormal();
 if(Shape==EShape::GroundDisk) {
  Lines.Arc(FVector(0,0,12),FVector::ForwardVector,FVector::RightVector,Reach,0,2*PI,Width);
  if(SignalStyle==CultYog::GateRimSignal&&Reach>=CultYog::Lip) Lines.Arc(FVector(0,0,12),FVector::ForwardVector,FVector::RightVector,CultYog::Lip,0,2*PI,FMath::Clamp(Width*.45f,4.f,8.f),24);
  if(SignalStyle==CultShub::BroodSignal) {
   for(int I=0;I<3;++I) {
    const float A=CultShub::RootAngle(I);
    const FVector Root(FMath::Cos(A),FMath::Sin(A),0);
    const FVector Fork=FVector::CrossProduct(FVector::UpVector,Root);
    const FVector Base(0,0,14);
    const FVector Joint=Base+Root*(Reach*.42f);
    Lines.Line(Base+Root*(Reach*.15f),Joint,Width);
    for(int Sign:{-1,1}) Lines.Line(Joint,Joint+(Root+Fork*(Sign*.65f))*(Reach*.22f),Width);
   }
  }
  if(SignalStyle==CultNodens::WakeSignal) {
   for(int Side:{-1,1}) {
    const float A=Side*PI*.5f;
    Lines.Arc(FVector(0,0,14),FVector::ForwardVector,FVector::RightVector,Reach*.48f,A-1.1f,A+1.1f,Width,12);
   }
  }
  if(SignalStyle==CultCthulhu::NightmareSignal) {
   // Lid and iris share the depth-tested team tint of the outer danger rim.
   const FVector Lift(0,0,14);
   Lines.Arc(Lift,FVector::ForwardVector,FVector::RightVector,Reach*.14f,0,2*PI,Width,12);
   for(int Side:{-1,1}) {
    const FVector Crown=Lift+FVector(0,Side*Reach*.31f,0);
    for(int End:{-1,1}) Lines.Line(Crown,Lift+FVector(End*Reach*.64f,0,0),Width*1.35f);
   }
  }
  if(SignalStyle==CultYog::RiftSignal)
   Lines.Arc(FVector(0,0,14),FVector::ForwardVector,FVector::RightVector,Reach*CultYog::RiftPeak,0,2*PI,Width*2.f,32);
  for(int I=0;I<8;++I) { const float A=I*PI*.25f; const FVector Axis(FMath::Cos(A),FMath::Sin(A),0); Lines.Line(Axis*(Reach-Width*6)+FVector(0,0,12),Axis*(Reach+Width*2)+FVector(0,0,12),Width); }
 } else if(Shape==EShape::Sphere) {
  Lines.Arc(FVector::ZeroVector,FVector::ForwardVector,FVector::RightVector,Reach,0,2*PI,Width);
  Lines.Arc(FVector::ZeroVector,FVector::ForwardVector,FVector::UpVector,Reach,0,2*PI,Width);
  Lines.Arc(FVector::ZeroVector,FVector::RightVector,FVector::UpVector,Reach,0,2*PI,Width);
 } else if(Shape==EShape::Cone) {
  const float A=FMath::DegreesToRadians(FMath::Abs(HalfAngle)); const FVector Center=D*Reach*FMath::Cos(A); const float R=Reach*FMath::Sin(A);
  Lines.Arc(Center,Right,Up,R,0,2*PI,Width);
  for(int I=0;I<4;++I) { const float B=I*PI*.5f; Lines.Line(FVector::ZeroVector,Center+(Right*FMath::Cos(B)+Up*FMath::Sin(B))*R,Width); }
 } else if(Shape==EShape::Beam) {
  if(bReportContactLane) {
   // Warm center rails inside finer fringe edges: open geometry, no filled
   // screen wash. Same physical radius/reach, also present on remote clients.
   for(int Sign:{-1,1}) {
    const FVector Inner=Right*(Radius*CultHastur::InnerFraction*Sign),Outer=Right*(Radius*Sign);
    Lines.Line(Inner,Inner+D*Reach,FMath::Max(2.f,Radius*.045f));
    Lines.Line(Outer,Outer+D*Reach,FMath::Max(1.f,Radius*.015f));
   }
  }
  for(int I=0;I<16;++I) Lines.Line(D*Reach*(I/16.f),D*Reach*((I+.55f)/16.f),FMath::Max(3.f,Radius*.2f));
  Lines.Arc(D*Reach,Right,Up,Radius,0,2*PI,FMath::Max(3.f,Radius*.08f),16);
 } else if(Shape==EShape::Sweep) {
  const float Span=FMath::DegreesToRadians(FMath::Abs(HalfAngle));
  if(!Trail) {
   FVector X=D.GetSafeNormal2D(); if(X.IsNearlyZero()) X=FVector::ForwardVector;
   const FVector Y=FVector::CrossProduct(FVector::UpVector,X);
   // Rotation around world up preserves the committed pitch. A downward
   // swing is a sloped fan, not a flat floor sector with the full 3D radius.
   Lines.Arc(FVector(0,0,D.Z*Reach),X,Y,Reach*D.Size2D(),-Span,Span,Width);
   for(int Sign:{-1,1}) Lines.Line(FVector::ZeroVector,D.RotateAngleAxis(Sign*FMath::Abs(HalfAngle),FVector::UpVector)*Reach,Width*.65f);
  } else {
   const float T=FMath::Clamp((Age-Windup)/FMath::Max(.001f,Duration),0.f,1.f);
   FVector Last=D.RotateAngleAxis(FMath::Lerp(-HalfAngle,HalfAngle,FMath::Max(0.f,T-.24f)),FVector::UpVector)*Reach;
   const bool Claws=ACultCharacterModel::UsesMeleeStep(Cast<ACultUlhuPlayerPawn>(GetOwner()));
   for(int I=1;I<=16;++I) { const float Sample=FMath::Lerp(FMath::Max(0.f,T-.24f),T,I/16.f); const FVector Tip=D.RotateAngleAxis(FMath::Lerp(-HalfAngle,HalfAngle,Sample),FVector::UpVector)*Reach;
    if(Claws) for(int Claw=-1;Claw<=1;++Claw) { const FVector Offset=Up*(Claw*Radius*.5f); Lines.Line(Last+Offset,Tip+Offset,FMath::Max(3.f,Radius*.14f)*I/16.f); }
    else Lines.Line(Last,Tip,FMath::Max(4.f,Radius*.25f)*I/16.f);
    Last=Tip;
   }
  }
 } else if(Shape==EShape::Bolt) {
  if(Trail) {
   const FVector Head=Previous-Origin;
   Lines.Line(Head-D*FMath::Min(Travel,Speed*.065f),Head,FMath::Max(3.f,Radius*.28f));
  } else if(SignalStyle==CultGhatan::GazeSignal) {
   // Obsidian eye faces down the committed lane. Retain the team tint.
   const float Stroke=FMath::Max(3.f,Radius*.14f);
   Lines.Arc(FVector::ZeroVector,Right,Up,Radius*.97f,0,2*PI,Stroke,16);
   for(int Side:{-1,1}) {
    const FVector Lid=Up*(Side*Radius*1.65f);
    for(int End:{-1,1}) Lines.Line(Right*(End*Radius*2.9f),Lid,Stroke);
   }
  } else {
   // Charge rings identify the muzzle; they do not promise a guaranteed impact.
   Lines.Arc(FVector::ZeroVector,Right,Up,Radius*2.5f,0,2*PI,FMath::Max(3.f,Radius*.18f),20);
  }
 }
 Lines.Apply(Telegraph);
}

void ACultSkillAttack::UpdatePresentation() {
 if(!Telegraph||!SignalMaterial) return;
 if(bLimbStrike) {
  using namespace CultAbilityFX;
  Visual->SetVisibility(false);
  Telegraph->SetWorldLocation(GetActorLocation());
  SignalMaterial->SetScalarParameterValue(TEXT("Intensity"),2.8f);
  FFilaments Lines;
  for(const auto& Trail:HandTrails) for(int Index=1;Index<Trail.Num();++Index) {
   const float Strength=Index/float(Trail.Num()-1);
   const FVector From=Trail[Index-1]-GetActorLocation(),To=Trail[Index]-GetActorLocation();
   const float Width=Radius*FMath::Lerp(.035f,.45f,Strength);
   Lines.Ribbon(From,To,Width*.45f,Width,FLinearColor::White,FLinearColor::White);
   const FVector Offset(0,0,Width*.75f);
   Lines.Ribbon(From+Offset,To+Offset,Width*.16f,Width*.28f,FLinearColor::White,FLinearColor::White);
  }
  Lines.Apply(Telegraph);
  return;
 }
 UpdateAbilityFilaments();
 if(SignalStyle==uint8(CultPrimary::ESignal::Stone)) return;
 // A late destruction packet must not leave a released disk glowing.
 if(Shape==EShape::GroundDisk&&WarningServerStart>=0.f&&Age>=Windup+Duration) {
  Telegraph->SetVisibility(false);
  return;
 }
 const bool Charging=Age<Windup; const float Progress=WindupProgress();
 SignalMaterial->SetScalarParameterValue(TEXT("Intensity"),Charging?.35f+.85f*Progress:1.7f);
 Telegraph->SetWorldLocation(Origin);
 if(Shape==EShape::Bolt) {
  const float Visibility=FMath::Lerp(.35f,1.f,FlightVisibility());
  const float Size=Radius/50*(Charging?.45f+.55f*Progress:Visibility);
  if(!Charging) {
   SignalMaterial->SetScalarParameterValue(TEXT("Intensity"),1.7f*Visibility);
   if(auto* Core=Cast<UMaterialInstanceDynamic>(Visual->GetMaterial(0));Core&&Core!=SignalMaterial)
    Core->SetScalarParameterValue(TEXT("Intensity"),1.65f*Visibility);
  }
  FVector Proportions(1);
  if(AbilityLook&&!Charging) {
   using namespace CultAbilityFX;
   const auto Form=Palette(ELook(AbilityLook)).Form;
   if(Form==EForm::Lance) Proportions=FVector(2.7,.49,.49);
   else if(Form==EForm::Arc) Proportions=FVector(1.55,.68,.68);
   else if(Form==EForm::Crack) Proportions=FVector(1.38,.87,.87);
   Visual->SetWorldRotation(Direction.Rotation());
  }
  if(const auto* Match=ACultMatchDirector::Find(GetWorld());Match&&Match->Mode()==ECultPlayMode::Domination) {
   const auto* Hero=Cast<ACultUlhuPlayerPawn>(GetOwner());
   if(Hero&&Hero->GetCharacterId()==TEXT("dagon")) {
    Proportions=Charging?FVector(.75f,.65f,.42f):FVector(2.f,.65f,.42f);
    Visual->SetWorldRotation(Direction.Rotation());
   } else if(Hero&&Hero->GetCharacterId()==TEXT("mother_hydra")) {
    Proportions*=FVector(Charging?1-.14f*Progress:1.12f,Charging?1+.10f*Progress:1.f,Charging?1+.10f*Progress:1.f);
   }
  }
  Visual->SetWorldScale3D(Proportions*Size);
  if(bTideCrest) {
   // Existing tide material, one mesh/section, exact physical envelope at release.
   Visual->SetWorldRotation(CultDagon::Rotation(Direction));
   Visual->SetWorldScale3D(CultDagon::Extents()/50*(Charging?.45f+.55f*Progress:Visibility));
  }
  if(!Charging) BuildWarningGeometry(true);
 } else if(Shape==EShape::Beam) {
  const bool Resolved=!Charging&&!BeamOffset.IsNearlyZero();
  Visual->SetVisibility(Resolved);
  if(Resolved) ShowSegment(Origin,Origin+BeamOffset,Radius);
  Telegraph->SetVisibility(Charging);
 } else if(Shape==EShape::Sweep) {
  if(!Charging) BuildWarningGeometry(true);
 }
}
