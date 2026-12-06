#include "CultDominationFinish.h"
#include "CultStoneAssembly.h"
#include "CultDominationRoute.h"
#include "EngineUtils.h"
#include "Components/MeshComponent.h"
#include "HAL/IConsoleManager.h"
using namespace CultStoneAssembly;
namespace {
const FName FinishTag(TEXT("CultDominationRefinement"));
void Waymark(FSection& S,FVector C,int Home,float Scale,FRotator Facing=FRotator::ZeroRotator) {
 auto P=[&](float X,float Z) { return C+Facing.RotateVector(FVector(X*Scale,0,Z*Scale)); };
 // Two restrained broken marks, not door frames or team-coloured combat cues.
 // Identical beam budgets/envelopes; Home chooses architecture, never gameplay.
 if(Home<0) {
  S.Beam(P(-440,-220),P(-440,220),28,12);
  S.Beam(P(-440,220),P(440,220),28,12);
  S.Beam(P(-220,0),P(330,0),28,12);
  S.Beam(P(0,-220),P(220,-220),28,12);
 } else {
  S.Beam(P(-440,0),P(-80,220),28,12);
  S.Beam(P(80,220),P(440,0),28,12);
  S.Beam(P(440,-40),P(80,-220),28,12);
  S.Beam(P(-80,-220),P(-440,-40),28,12);
 }
}
void HeraldTriangle(FSection& S,FVector A,FVector B,FVector C,FVector Outward) {
 if(FVector::DotProduct(FVector::CrossProduct(B-A,C-A),Outward)<0) Swap(B,C);
 const FVector Normal=FVector::CrossProduct(B-A,C-A).GetSafeNormal();
 const int Base=S.V.Num();
 for(const FVector P:{A,B,C}) {
  S.V.Add(P);S.N.Add(Normal);S.UV.Add(FVector2D(P.X/880.,P.Z/460.));
  S.Tangents.Add(FProcMeshTangent((B-A).GetSafeNormal(),false));
 }
 S.I.Append({Base,Base+1,Base+2});
}
void UpperHeraldry(FAssembly& A,FVector Keep,int Home,int Side) {
 const TArray<FVector2D> Crown={
#define CULT_CROWN_POINT(X,Z) FVector2D(X,Z),
#define CULT_EYE_POINT(OX,OZ,IX,IZ)
#include "CultDrownedCrown.inl"
#undef CULT_CROWN_POINT
#undef CULT_EYE_POINT
 };
 TArray<FVector2D> Outer,Inner;
#define CULT_CROWN_POINT(X,Z)
#define CULT_EYE_POINT(OX,OZ,IX,IZ) Outer.Add(FVector2D(OX,OZ));Inner.Add(FVector2D(IX,IZ));
#include "CultDrownedCrown.inl"
#undef CULT_CROWN_POINT
#undef CULT_EYE_POINT
 // Actual opaque crenels: Keep.X +/-3900, Y=Side*16000, half(650,500,600).
 // Outer faces are visible on the ramp approach, not buried below the roof.
 // 76cm of relief is embedded; the visible lip is only8cm, inside the stock
 // 12cm spring-arm sweep guard. X/Z stay130/310cm inside existing solid faces.
 const float FaceY=Keep.Y+Side*4000;
 for(int E:{-1,1}) {
  const FVector Center(Keep.X+E*3900,FaceY,6600),Normal(0,Side,0);
  A.Parts[0].Box(Center-FVector(0,Side*12,0),FVector(520,14,290),FRotator::ZeroRotator,.92f);
  auto P=[&](FVector2D V,float Depth) {return Center+FVector(V.X,Side*Depth,V.Y);};
  auto Quad=[&](FSection& S,FVector U,FVector V,FVector Q,FVector R,FVector N) {
   HeraldTriangle(S,U,V,Q,N);HeraldTriangle(S,U,Q,R,N);
  };
  if(Home<0) {
   // Two independent fractured pentagonal blocks leave a diagonal central cleft.
   for(int Half:{-1,1}) {
    auto C=[&](int I,float Depth) {return P(FVector2D(Crown[I].X*Half,Crown[I].Y),Depth);};
    const int Faces[][3]={{0,1,3},{1,2,3},{0,3,4}};
    for(const auto& T:Faces) {
     HeraldTriangle(A.Parts[1],C(T[0],8),C(T[1],8),C(T[2],8),Normal);
     HeraldTriangle(A.Parts[2],C(T[0],-76),C(T[1],-76),C(T[2],-76),-Normal);
    }
    for(int I=0;I<5;++I) {
     const int J=(I+1)%5;const FVector D=C(J,0)-C(I,0);
     Quad(A.Parts[2],C(I,8),C(J,8),C(J,-76),C(I,-76),FVector(D.Z,0,-D.X)*Half);
    }
   }
  } else {
   // Hollow lozenge: its open centre exposes existing stone, never a glowing pupil.
   for(int I=0;I<4;++I) {
    const int J=(I+1)%4;const FVector D=P(Outer[J],0)-P(Outer[I],0);
    const FVector Outside(D.Z,0,-D.X);
    Quad(A.Parts[1],P(Outer[I],8),P(Outer[J],8),P(Inner[J],8),P(Inner[I],8),Normal);
    Quad(A.Parts[2],P(Outer[I],-76),P(Outer[J],-76),P(Inner[J],-76),P(Inner[I],-76),-Normal);
    Quad(A.Parts[2],P(Outer[I],8),P(Outer[J],8),P(Outer[J],-76),P(Outer[I],-76),Outside);
    Quad(A.Parts[2],P(Inner[I],8),P(Inner[J],8),P(Inner[J],-76),P(Inner[I],-76),-Outside);
   }
  }
 }
}
void WeatheredFace(FAssembly& A,FVector Face,int Home,int Outward,bool Keep) {
 auto Patch=[&](int Part,float X,float Z,float HalfX,float HalfZ,float Chip) {
  A.Parts[Part].Box(Face+FVector(Home*X,Outward*(Part?9:0),Z),FVector(HalfX,5,HalfZ),FRotator::ZeroRotator,Chip);
 };
 // Existing masonry/trim slots provide rough dark wash versus worn cut edges.
 // No shader or new material slot. Repeated pointed arches are deliberately gone.
 if(Keep) {
#define CULT_KEEP_PATCH(Part,X,Z,W,H,Chip) Patch(Part,X,Z,W,H,Chip);
#define CULT_SEAL_PATCH(Part,X,Z,W,H,Chip)
#include "CultFacadeDetail.inl"
#undef CULT_KEEP_PATCH
#undef CULT_SEAL_PATCH
 } else {
#define CULT_KEEP_PATCH(Part,X,Z,W,H,Chip)
#define CULT_SEAL_PATCH(Part,X,Z,W,H,Chip) Patch(Part,X,Z,W,H,Chip);
#include "CultFacadeDetail.inl"
#undef CULT_KEEP_PATCH
#undef CULT_SEAL_PATCH
 }
 Waymark(A.Parts[2],Face+FVector(Keep?Home*2500:0,Outward*18,Keep?2380:1780),Home,Keep?.85f:.9f,FRotator(0,Outward>0?0:180,0));
}
void Present(UWorld* W,bool Refined) {
 for(TActorIterator<AActor> It(W);It;++It) {
  if(It->ActorHasTag(FinishTag)) It->SetActorHiddenInGame(!Refined);
  if(It->ActorHasTag(TEXT("CultDominationKeepSkin"))) It->SetActorHiddenInGame(Refined);
 }
}
}
void CultDominationFinish::Build(UWorld* W) {
 if(!W) return;
 for(TActorIterator<AActor> It(W);It;++It) if(It->ActorHasTag(FinishTag)) return;
 FAssembly A; A.Tag=FinishTag; A.Metal=true;
 for(int Side:{-1,1}) for(int Home:{-1,1}) {
  const FVector Keep(Home*10500,Side*12500,0);
  for(int Edge:{-1,1}) {
   const float Y=Keep.Y+Edge*4020;
   // Closed, raised stone panels: these never pretend to be open passages.
   A.Parts[1].Box(FVector(Keep.X,Y,300),FVector(4950,45,110));
   A.Parts[1].Box(FVector(Keep.X,Y,4720),FVector(4950,45,90));
   for(int E:{-1,1}) A.Parts[0].Box(FVector(Keep.X+E*4300,Y,2480),FVector(130,45,2100),FRotator::ZeroRotator,.7f);
   WeatheredFace(A,FVector(Keep.X,Keep.Y+Edge*4008,0),Home,Edge,true);
  }
  // The real crypt mouth stays open. Carved header ribs remain on the slab.
  for(int End:{-1,1}) {
   const float X=Keep.X+End*5015;
   for(int E:{-1,1}) {
    A.Parts[1].Beam(FVector(X,Keep.Y+E*2350,5160),FVector(X,Keep.Y+E*1200,5540),110,45);
    A.Parts[1].Beam(FVector(X,Keep.Y+E*1200,5540),FVector(X,Keep.Y,5900),110,45);
   }
   A.Parts[2].Box(FVector(X+End*20,Keep.Y,5640),FVector(25,110,240),FRotator::ZeroRotator,.55f);
   // These small threshold stamps sit entirely ON the solid 5000..6000 header,
   // never in the real opening below. Preserve every existing header rib.
   for(int E:{-1,1}) A.Parts[0].Box(FVector(X+End*8,Keep.Y+E*2700,5500),FVector(7,240,180),FRotator::ZeroRotator,.82f);
   Waymark(A.Parts[2],FVector(X+End*14,Keep.Y+Home*950,5500),Home,.65f,FRotator(0,End*90,0));
  }
  const FVector Wall(Home*4300,Side*5830,0);
  A.Parts[1].Box(Wall+FVector(0,0,180),FVector(1660,30,90));
  A.Parts[1].Box(Wall+FVector(0,0,3400),FVector(1660,30,90));
  for(int E:{-1,1}) A.Parts[0].Box(Wall+FVector(E*1450,0,1740),FVector(140,40,1400),FRotator::ZeroRotator,.5f);
  WeatheredFace(A,FVector(Wall.X,Side*5832,0),Home,-Side,false);
  UpperHeraldry(A,Keep,Home,Side);
  const FVector Perch=FCultDominationRoute::Perch(Home,Side);
  A.Parts[1].Box(Perch+FVector(0,-Side*850,8),FVector(1160,45,8));
  A.Parts[2].Box(Perch+FVector(0,-Side*805,12),FVector(1050,12,6));
  const FVector Start=FCultDominationRoute::PerchRamp(Home,Side),End(Home*4500,Side*5000,900),D=(End-Start).GetSafeNormal();
  const FVector N=FVector(-D.Z*D.X,0,D.SizeSquared2D()).GetSafeNormal();
  for(float T:{.24f,.55f}) {
   const FVector C=FMath::Lerp(Start,End,T)+N*15,Across=FVector::RightVector;
   A.Parts[2].Beam(C-D*180-Across*320,C+D*180,12,40);
   A.Parts[2].Beam(C+D*180,C-D*180+Across*320,12,40);
  }
 }
 // Calm, non-emissive central inlay; the rectangular border remains the rule.
 for(float R:{1750.f,2700.f}) for(int K=0;K<48;++K) {
  const float T=K*2*PI/48,U=(K+1)*2*PI/48;
  A.Parts[2].Beam(FVector(FMath::Cos(T)*R,FMath::Sin(T)*R,14),FVector(FMath::Cos(U)*R,FMath::Sin(U)*R,14),8,70);
 }
 for(int K=0;K<8;++K) {
  const float T=K*PI/4; const FVector D(FMath::Cos(T),FMath::Sin(T),0),S(-D.Y,D.X,0),C=D*2150+FVector(0,0,14);
  A.Parts[2].Beam(C-D*200-S*160,C+D*200,8,45); A.Parts[2].Beam(C+D*200,C-D*200+S*160,8,45);
 }
 auto* Actor=A.Finish(W,FVector::ZeroVector,FLinearColor(.115f,.155f,.17f),false,FinishTag);
 auto* Detail=Actor->FindComponentByClass<UProceduralMeshComponent>();
 Detail->SetCastShadow(false);Detail->SetCanEverAffectNavigation(false);Detail->SetGenerateOverlapEvents(false);
 Detail->SetCollisionEnabled(ECollisionEnabled::NoCollision);Detail->SetCollisionResponseToAllChannels(ECR_Ignore);Detail->bUseAsOccluder=false;
 Present(W,CultMatchSurfaces::RefinedDomination());
}
#if WITH_EDITOR
int CultDominationFinish::Compare(UWorld* W,bool Refined) {
 IConsoleManager::Get().FindConsoleVariable(TEXT("cult.Domination.Refinement"))->Set(Refined?1:0,ECVF_SetByCode);
 const int Count=CultMatchSurfaces::Apply(W,true,true);
 for(TActorIterator<AActor> It(W);It;++It) if(It->ActorHasTag(TEXT("CultDominationArt"))||It->ActorHasTag(FinishTag)) {
  TInlineComponentArray<UMeshComponent*> Meshes(*It);
  for(auto* Mesh:Meshes) for(int Slot=0;Slot<(It->ActorHasTag(FinishTag)?3:2);++Slot) if(auto* Old=Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Slot))) {
   auto* Mat=UMaterialInstanceDynamic::Create(CultMatchSurfaces::StoneMaterial(true),*It);
   Mat->SetVectorParameterValue(TEXT("Color"),Old->K2_GetVectorParameterValue(TEXT("Color"))); Mat->SetScalarParameterValue(TEXT("Masonry"),Slot==0?1.f:0.f); Mat->SetScalarParameterValue(TEXT("SurfaceStyle"),float(Slot)); Mesh->SetMaterial(Slot,Mat);
  }
 }
 Present(W,Refined); return Count;
}
#endif
