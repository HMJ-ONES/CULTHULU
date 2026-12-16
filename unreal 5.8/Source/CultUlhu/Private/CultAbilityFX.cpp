#include "CultAbilityFX.h"
#include "CultShoggPolicy.h"
#include "CultYigPolicy.h"
#include "CultHydraPolicy.h"
#include "CultYogPolicy.h"
#include "CultNodensPolicy.h"
#include "CultShubPolicy.h"
#include "CultCombatAudio.h"

#include "CultAbilityFilaments.h"
#include "CultUlhuPlayerPawn.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace CultAbilityFX {
namespace {
using L=ELook;
struct FKitLooks { const TCHAR* Id; ELook Look[4]; };
constexpr FKitLooks Looks[]={
 {TEXT("bokrug"),          {L::Tide,L::Stone,L::Dread,L::Tide}},
 {TEXT("cthulhu_avatar"),  {L::Abyss,L::Tendrils,L::Dread,L::Brood}},
 {TEXT("dagon"),           {L::Abyss,L::Tendrils,L::Tide,L::Brood}},
 {TEXT("ghatanothoa"),     {L::Ember,L::Stasis,L::Obsidian,L::Ember}},
 {TEXT("hastur"),          {L::Dread,L::Sigil,L::Dread,L::Sigil}},
 {TEXT("mi_go"),           {L::Spore,L::Nerve,L::Stasis,L::Spore}},
 {TEXT("mother_hydra"),    {L::Tide,L::Brood,L::Mend,L::Tide}},
 {TEXT("nodens"),          {L::Abyss,L::Blade,L::Tide,L::Gate}},
 {TEXT("nug_and_yeb"),     {L::Ember,L::Venom,L::Chitin,L::Ember}},
 {TEXT("nyarlathotep"),    {L::Blade,L::Tendrils,L::Sigil,L::Dread}},
 {TEXT("rhan_tegoth"),     {L::Stone,L::Chitin,L::Chitin,L::Dread}},
 {TEXT("sghllor"),         {L::Prism,L::Prism,L::Spore,L::Prism}},
 {TEXT("shoggoths"),       {L::Tendrils,L::Stone,L::Mend,L::Dread}},
 {TEXT("shub_niggurath"),  {L::Spore,L::Brood,L::Spore,L::Brood}},
 {TEXT("yig"),             {L::Venom,L::Blade,L::Mend,L::Sigil}},
 {TEXT("yog_sothoth"),     {L::Gate,L::Gate,L::Gate,L::Abyss}},
};

struct FBurst {
 FFilaments Mesh;
 FLinearColor Body,Tip;
 float Radius,Time,Opacity;
 int32 Count;
 FVector Facing,Right;
 const FVector Up=FVector::UpVector;

 FVector Radial(float Angle) const { return Facing*FMath::Cos(Angle)+Right*FMath::Sin(Angle); }

 void Sparks(float Spread,float Lift,int32 Number) {
  for(int32 Index=0;Index<Number;++Index) {
   const float Angle=Index*2.3999632f+.22f;
   const float Gain=.54f+.46f*FMath::Frac(Index*.618f);
   const FVector D=Radial(Angle);
   const FVector Point=D*(Radius*Spread*Gain)+Up*(Radius*Lift*Gain*FMath::Sin(Time*PI));
   const FVector Tail=Point-D*(Radius*.19f*Gain)-Up*(Radius*.09f);
   Mesh.Ribbon(Tail,Point,Radius*.015f,Radius*.007f,Alpha(Body,0),Alpha(Tip,Opacity*.88f));
  }
 }

 void Splatter() {
  const float Expansion=FMath::SmoothStep(0.f,.55f,Time);
  for(int32 Index=0;Index<9;++Index) {
   const FVector D=Radial(Index*2.399963f);
   const float Gain=.45f+.5f*FMath::Frac(Index*.618f);
   const FVector Landing=D*Radius*Gain*Expansion+Up*Radius*.025f;
   const FVector Droplet=Landing+Up*(Radius*.45f*Gain*FMath::Sin(Time*PI));
   Mesh.Ribbon(Landing,Droplet,Radius*.014f,Radius*.028f,Alpha(Body,Opacity*.12f),Alpha(Tip,Opacity*.8f));
   Mesh.Arc(Landing,Facing,Right,Radius*.09f*Gain,0,2*PI,Radius*.016f,Alpha(Body,Opacity*.7f),Alpha(Body,Opacity*.35f),6);
  }
 }

 void Curl(bool Tide) {
  const int32 Arms=Tide?3:Count;
  for(int32 Index=0;Index<Arms;++Index) {
   const float Heading=Tide?(Index-1)*.53f:2*PI*Index/Arms;
   const FVector Along=Radial(Heading),Across=Radial(Heading+PI*.5f);
   const float Stride=Tide?1.f:.76f+.27f*FMath::Frac(Index*.618f+.16f);
   const float Twist=Index%2?1.f:-1.f;
   FVector A=Along*Radius*.08f;
   for(int32 Segment=1;Segment<=12;++Segment) {
    const float T=Segment/12.f;
    const float Curl=FMath::Sin(T*5.4f+Time*2.1f)*T*T;
    const FVector B=Along*(Radius*Stride*FMath::Sin(T*1.94f))
     +Across*(Radius*(Tide?.21f:.43f)*Curl*Twist)
     +Up*(Radius*(Tide?.30f:.77f)*Stride*FMath::Sin(T*PI*.86f));
    const float Bulk=Radius*FMath::Lerp(.088f,.008f,T);
    Mesh.Ribbon(A,B,Bulk*1.17f,Bulk,Alpha(Body,Opacity*(1-T*.60f)),
     Alpha(FMath::Lerp(Body,Tip,T*.76f),Opacity*(.92f-T*.52f)));
    A=B;
   }
  }
 }

 void Rune() {
  const float Spin=Time*.77f;
  for(int32 Index=0;Index<8;++Index) {
   const float Angle=Spin+Index*PI*.25f;
   Mesh.Arc(Up*6,Facing,Right,Radius,Angle,Angle+.56f,Radius*.014f,
    Alpha(Body,Opacity*.65f),Alpha(Tip,Opacity),4);
   const FVector D=Radial(Angle+.28f);
   const FVector R=Radial(Angle+.28f+PI*.5f);
   const FVector Root=D*(Radius*.69f)+Up*8;
   const FVector Point=D*(Radius*.89f)+Up*8;
   Mesh.Ribbon(Root+R*Radius*.08f,Point,Radius*.014f,Radius*.008f,Alpha(Body,Opacity*.7f),Alpha(Tip,Opacity));
   Mesh.Ribbon(Point,Root-R*Radius*.08f,Radius*.008f,Radius*.012f,Alpha(Tip,Opacity),Alpha(Body,Opacity*.56f));
  }
 }

 void Crack() {
  for(int32 Index=0;Index<Count;++Index) {
   const float Heading=Index*2*PI/Count+.26f*FMath::Sin(Index*2.3f);
   const FVector Along=Radial(Heading),Across=Radial(Heading+PI*.5f);
   const FVector A=Along*(Radius*.13f)+Up*8;
   const FVector B=Along*(Radius*.54f)+Across*(Radius*.12f)+Up*10;
   const FVector C=Along*(Radius*.92f)+Up*12;
   Mesh.Ribbon(A,B,Radius*.033f,Radius*.024f,Alpha(Tip,Opacity),Alpha(Body,Opacity));
   Mesh.Ribbon(B,C,Radius*.025f,Radius*.004f,Alpha(Body,Opacity),Alpha(Body,0));
   const float Heat=.32f+.40f*FMath::Frac(Index*.618f);
   const FVector Top=B+Up*(Radius*Heat*(.65f+.58f*FMath::Sin(Time*PI)))+Across*Radius*.10f;
   Mesh.Ribbon(B,Top,Radius*.16f,Radius*.012f,Alpha(Body,Opacity*.22f),Alpha(Body,0));
   Mesh.Ribbon(B,Top,Radius*.063f,Radius*.003f,Alpha(Tip,Opacity*.95f),Alpha(Body,0));
  }
 }

 void Bloom() {
  for(int32 Index=0;Index<6;++Index) {
   const FVector Along=Radial(Index*PI/3+Time*.8f);
   const FVector Across=FVector::CrossProduct(Up,Along);
   for(int32 Side:{-1,1}) {
    FVector A=Along*Radius*.13f;
    for(int32 Segment=1;Segment<=7;++Segment) {
     const float T=Segment/7.f;
     const float Open=FMath::Sin(T*PI);
     const FVector B=Radius*(Along*(.13f+.72f*Open)+Up*(.78f*T)+Across*(Side*.14f*Open));
     const float Petal=Radius*(.014f+.05f*Open);
     Mesh.Ribbon(A,B,Petal,Petal*.87f,
      Alpha(Body,Opacity*.62f),Alpha(Tip,Opacity*(.82f-.34f*T)));
     A=B;
    }
   }
  }
  Sparks(.92f,.83f,Count+3);
 }

 void Spiral() {
  constexpr float Pitch=.63f;
  for(int32 Band=0;Band<3;++Band) {
   const float Angle=Band*2*PI/3-Time*2.3f;
   const FVector Tilt=(Right+Up*(Band==1?-.77f:.60f)).GetSafeNormal();
   const FVector Base=Up*Radius*Pitch*(.27f+.33f*Band);
   Mesh.Arc(Base,Facing,Tilt,Radius*(.69f+.10f*Band),Angle,Angle+3.9f,Radius*.043f,
    Alpha(Body,Opacity*.29f),Alpha(Tip,Opacity*.86f),20);
  }
  const FVector Center=Up*(Radius*.65f);
  Mesh.Arc(Center,Right*.76f,Up,Radius*.72f,Time,Time+2*PI,Radius*.067f,
   Alpha(Body,Opacity*.58f),Alpha(Tip,Opacity*.21f),24);
  Sparks(.92f,.42f,Count+3);
 }

 void Shell() {
  for(int32 Index=0;Index<6;++Index) {
   const float Angle=Index*PI/3;
   const FVector Left=Radial(Angle-.46f),RightEdge=Radial(Angle+.46f),Top=Radial(Angle);
   const FVector A=Radius*(Left*.88f+Up*.14f);
   const FVector B=Radius*(Left*.94f+Up*.54f);
   const FVector C=Radius*(Top*.71f+Up*.84f);
   const FVector D=Radius*(RightEdge*.94f+Up*.54f);
   const FVector E=Radius*(RightEdge*.88f+Up*.14f);
   Mesh.Ribbon(A,B,Radius*.015f,Radius*.024f,Alpha(Body,Opacity*.19f),Alpha(Tip,Opacity*.80f));
   Mesh.Ribbon(B,C,Radius*.024f,Radius*.017f,Alpha(Tip,Opacity*.80f),Alpha(Body,Opacity*.67f));
   Mesh.Ribbon(C,D,Radius*.017f,Radius*.024f,Alpha(Body,Opacity*.67f),Alpha(Tip,Opacity*.80f));
   Mesh.Ribbon(D,E,Radius*.024f,Radius*.015f,Alpha(Tip,Opacity*.80f),Alpha(Body,Opacity*.19f));
  }
 }

 void ArcFan(bool Lance) {
  for(int32 Index=0;Index<Count;++Index) {
   const float Side=Index%2?-1.f:1.f;
   const float Spread=Index/float(Count);
   const FVector End=Facing*Radius*(.73f+Spread*.24f)
    +Right*(Side*Radius*Spread*(Lance?.18f:.68f))+Up*Radius*(.10f+Spread*.32f);
   const FVector Bend=End*.52+Right*Side*Radius*.065f+Up*Radius*.07f;
   Mesh.Ribbon(FVector::ZeroVector,Bend,Radius*.021f,Radius*.014f,Alpha(Body,Opacity*.42f),Alpha(Tip,Opacity*.92f));
   Mesh.Ribbon(Bend,End,Radius*.014f,Radius*.002f,Alpha(Tip,Opacity*.92f),Alpha(Body,0));
  }
 }
};
}

ELook ForSlot(const FString& Id,int32 Slot) {
 if(Slot<-1||Slot>2) return ELook::None;
 for(const auto& Kit:Looks) if(Id==Kit.Id) return Kit.Look[Slot+1];
 return ELook::None;
}

const FPalette& Palette(ELook Look) {
 using F=EForm;
 static const FPalette Colors[]={
  {{.22f,.7f,.8f},{.67f,.95f,1},F::Arc},          // none/fallback
  {{.045f,.63f,.54f},{.58f,1,.76f},F::Spiral},   // abyss
  {{.03f,.61f,.29f},{.49f,1,.67f},F::Curl},      // tendrils
  {{.37f,.07f,.82f},{.94f,.36f,.83f},F::Rune},   // dread
  {{.04f,.49f,.98f},{.64f,1,1},F::Curl},         // tide
  {{1,.12f,.015f},{1,.79f,.24f},F::Crack},       // ember
  {{.52f,.12f,.79f},{1,.51f,.92f},F::Crack},     // obsidian
  {{1,.49f,.034f},{1,.93f,.41f},F::Rune},        // sigil
  {{.54f,.93f,.06f},{.91f,1,.57f},F::Lance},     // nerve
  {{.14f,.55f,1},{.72f,.88f,1},F::Rune},        // stasis
  {{.37f,.94f,.038f},{.92f,1,.34f},F::Bloom},    // spore
  {{.10f,.83f,.48f},{1,.98f,.57f},F::Bloom},     // mend
  {{.14f,.76f,.99f},{.78f,.99f,1},F::Lance},     // blade
  {{.28f,.89f,.095f},{.80f,1,.26f},F::Arc},      // venom
  {{.57f,.19f,1},{.46f,1,1},F::Arc},            // prism
  {{.31f,.26f,1},{.91f,.49f,1},F::Spiral},      // gate
  {{.78f,.065f,.29f},{1,.38f,.54f},F::Bloom},    // brood
  {{.92f,.38f,.061f},{1,.82f,.32f},F::Shell},    // chitin
  {{.58f,.37f,.15f},{1,.80f,.43f},F::Crack},     // stone
 };
 static_assert(UE_ARRAY_COUNT(Colors)==int(ELook::Count));
 const int32 Index=int32(Look);
 return Colors[Index>=0&&Index<UE_ARRAY_COUNT(Colors)?Index:0];
}

UMaterialInterface* FilamentMaterial() {
 static TWeakObjectPtr<UMaterialInterface> Cached;
 if(Cached.IsValid()) return Cached.Get();
 auto* Asset=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_AbilityFilament"));
 if(!Asset) Asset=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/CultUlhu/Materials/M_AttackSignal"));
 Cached=Asset;
 return Asset;
}

void CastCue(ACultUlhuPlayerPawn* Pawn,const FString& Id,uint8 Move,float Windup,float Age) {
 using M=CultAttackMotion::EMove;
 ELook Look=ELook::None;
 const auto Motion=M(Move);
 if(Motion==M::Primary&&Id==TEXT("yog_sothoth")) Look=ELook::Gate;
 else if(Motion==M::Heavy) Look=ForSlot(Id,-1);
 else if(Motion>=M::Q&&Motion<=M::R) Look=ForSlot(Id,int(Motion)-int(M::Q));
 else if(Motion==M::RockLift||Motion==M::RockThrow) Look=ELook::Abyss;
 else if(Motion==M::Wave||Motion==M::WaveHold||Motion==M::WaveThrow) Look=ELook::Dread;
 else if(Motion==M::MinionLift||Motion==M::MinionThrow) Look=ELook::Tendrils;
 if(Look==ELook::None) return;
 const float Radius=FMath::Clamp(Pawn->GetSimpleCollisionRadius()*.72f,85.f,440.f);
 ACultAbilityFX::Spawn(Pawn->GetWorld(),Look,EEvent::Release,Pawn->GetActorLocation(),
  Pawn->AimRotation().Vector(),Radius,Pawn,Windup,Age,CultAttackMotion::IsSurge(Id,Motion));
}
}

ACultAbilityFX::ACultAbilityFX() {
 PrimaryActorTick.bCanEverTick=true;
 PrimaryActorTick.TickInterval=.033f;
 Filaments=CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("AbilityFilaments"));
 RootComponent=Filaments;
 Filaments->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 Filaments->SetGenerateOverlapEvents(false);
 Filaments->SetCanEverAffectNavigation(false);
 Filaments->SetCastShadow(false);
}

namespace CultAbilityFX {
// Evaluate before allocating a burst or playing its onset on a late packet.
static float BurstLife(EEvent Stage,bool Attached,float Windup,ECultCombatCue& Cue) {
 Cue=ECultCombatCue::Count;
 switch(Stage) {
  case EEvent::NeedleTurn: Cue=ECultCombatCue::NeedleTurn; return .18f;
  case EEvent::BroodSurge: Cue=ECultCombatCue::BroodSurge; return .48f;
  case EEvent::Wake: Cue=ECultCombatCue::Wake; return .44f;
  case EEvent::Brine: Cue=ECultCombatCue::Brine; return .61f;
  case EEvent::Undertow: return .38f;
  case EEvent::Block: return .23f;
  case EEvent::Shatter: return .42f;
  case EEvent::Remedy: Cue=ECultCombatCue::Remedy; return .61f;
  case EEvent::Renewal: Cue=ECultCombatCue::Renewal; return CultShogg::RenewalDuration;
  case EEvent::Fold: Cue=ECultCombatCue::Rift; return .43f;
  case EEvent::Nightmare: Cue=ECultCombatCue::Nightmare; return .56f;
  default: return Windup+(Attached?.38f:Stage==EEvent::Arrival?.88f:Stage==EEvent::Recovery?.76f:.68f);
 }
}

// Leave two places for windups and two more for hero-specific bursts.
// Recount each spawn so a completed windup immediately gives up its priority.
struct FBurstBudget {
 int Total=0,Released=0,Ordinary=0;

 static bool Signature(EEvent Stage) {
  return Stage>=EEvent::Fold&&Stage!=EEvent::Block;
 }

 void Observe(EEvent Stage,bool Charging) {
  ++Total;
  if(Charging) return;
  ++Released;
  if(!Signature(Stage)) ++Ordinary;
 }

 bool Allows(EEvent Stage,bool Charging) const {
  if(Total>=24) return false;
  if(Charging) return true;
  return Released<22&&(Signature(Stage)||Ordinary<20);
 }
};
}

ACultAbilityFX* ACultAbilityFX::Spawn(UWorld* World,CultAbilityFX::ELook Style,CultAbilityFX::EEvent Stage,
 FVector Point,FVector Direction,float Size,ACultUlhuPlayerPawn* Anchor,float Charge,float InitialAge,bool TrailCaster) {
 using namespace CultAbilityFX;
 if(!World||World->GetNetMode()==NM_DedicatedServer||Style==ELook::None||Style>=ELook::Count||Stage>=EEvent::Count||
    Point.ContainsNaN()||Direction.ContainsNaN()||!FMath::IsFinite(Size)||!FMath::IsFinite(Charge)||
    !FMath::IsFinite(InitialAge)) return nullptr;
 ECultCombatCue Cue;
 const float ChargeTime=FMath::Clamp(Charge,0.f,2.f);
 const float Lifetime=BurstLife(Stage,Anchor!=nullptr,ChargeTime,Cue);
 const float Elapsed=FMath::Max(0.f,InitialAge);
 if(Elapsed>=Lifetime) return nullptr;
 if(auto* PC=World->GetFirstPlayerController()) {
  FVector Eye; FRotator View;
  PC->GetPlayerViewPoint(Eye,View);
  const float CullDistance=FMath::Max(15500.f,Size*13.f);
  const double DistanceSquared=FVector::DistSquared(Eye,Point);
  if(DistanceSquared>FMath::Square(CullDistance)) return nullptr;
  // Audible casts have their own per-world limit, even when filaments are full.
  if(Cue!=ECultCombatCue::Count) {
   const float Range=Stage==EEvent::NeedleTurn?3600.f:8500.f;
   const float Gain=1.f-float(FMath::Sqrt(DistanceSquared))/Range;
   if(Gain>0) PlayCultCombatCue(World,Cue,.21f*Gain*Gain);
  }
 }
 FBurstBudget Budget;
 for(TActorIterator<ACultAbilityFX> It(World);It;++It) {
  Budget.Observe(It->Event,It->Age<It->Windup);
  if(!Budget.Allows(Stage,Elapsed<ChargeTime)) return nullptr;
 }

 auto* Base=FilamentMaterial();
 if(!Base) return nullptr;
 auto* FX=World->SpawnActor<ACultAbilityFX>(Point,FRotator::ZeroRotator);
 if(!FX) return nullptr;
 FX->Look=Style;
 FX->Event=Stage;
 FX->Scale=FMath::Clamp(Size,35.f,2600.f);
 FX->Axis=Direction.GetSafeNormal2D();
 if(FX->Axis.IsNearlyZero()) FX->Axis=FVector::ForwardVector;
 FX->Follow=Anchor;
 FX->bFollowsCaster=Anchor!=nullptr;
 FX->bMuzzleCharge=Anchor&&Anchor->AttackPlayback().Move==CultAttackMotion::EMove::Primary;
 FX->bTrailCaster=TrailCaster;
 FX->Windup=ChargeTime;
 FX->Age=Elapsed;
 FX->Life=Lifetime;
 if(Stage==EEvent::NeedleTurn||Stage==EEvent::Block||Stage==EEvent::Shatter)
  FX->TurnDirection=Direction.GetSafeNormal();
 if(Stage==EEvent::Renewal) {
  FX->Scale=165.f;
  if(Size>0&&Size<=6000.f) FX->StitchSource=Direction.GetSafeNormal()*Size;
 }
 FX->Material=UMaterialInstanceDynamic::Create(Base,FX);
 FX->Filaments->SetMaterial(0,FX->Material);
 FX->SetLifeSpan(FMath::Max(.03f,FX->Life-FX->Age+.06f));
 FX->Draw();
 return FX;
}

void ACultAbilityFX::CancelMuzzleCharge(ACultUlhuPlayerPawn* Caster) {
 // Simulated proxies receive the dash cue but do not run the dash input timer.
 // Only Gate Collapse currently has a caster-attached primary charge.
 if(!Caster||Caster->GetCharacterId()!=TEXT("yog_sothoth")) return;
 for(TActorIterator<ACultAbilityFX> It(Caster->GetWorld());It;++It) {
  if(It->bMuzzleCharge&&It->Follow.Get()==Caster&&It->Age<It->Windup) It->Destroy();
 }
}

void ACultAbilityFX::Tick(float DeltaSeconds) {
 Super::Tick(DeltaSeconds);
 // Check the old phase too. A single 33 ms update can cross release after
 // the server has cancelled a tracked primary during dash or control.
 if(bMuzzleCharge&&Age<Windup) {
  const auto* Caster=Follow.Get();
  if(!Caster||Caster->IsDashing()||Caster->IsIncapacitated()) { Destroy(); return; }
 }
 Age+=DeltaSeconds;
 if(Age>=Life) { Destroy(); return; }
 Draw();
}

void ACultAbilityFX::Draw() {
 using namespace CultAbilityFX;
 const bool Charging=Age<Windup;
 if(bFollowsCaster) {
  auto* Caster=Follow.Get();
  if(!Caster||Caster->MatchDead()||(Charging&&(Caster->IsIncapacitated()||(bMuzzleCharge&&Caster->IsDashing())))) { Destroy(); return; }
  const FVector Chest=Caster->GetActorLocation()+FVector(0,0,Caster->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()*.29f);
  SetActorLocation(Chest+Axis*Caster->GetSimpleCollisionRadius()*.69f);
 }
 const auto& Colors=Palette(Look);
 const float Phase=Charging?FMath::Clamp(Age/FMath::Max(.01f,Windup),0.f,1.f):
  FMath::Clamp((Age-Windup)/FMath::Max(.01f,Life-Windup),0.f,1.f);
 const float Ease=1-FMath::Pow(1-Phase,2.5f);
 const float Opacity=Charging?FMath::Lerp(.38f,.91f,Phase):FMath::Pow(1-Phase,1.48f);
 const float Radius=Scale*(Charging?FMath::Lerp(.95f,.38f,Phase):FMath::Lerp(.28f,1.f,Ease));
 const FVector Right=FVector::CrossProduct(FVector::UpVector,Axis);
 FBurst Burst{{},Colors.Body,Colors.Tip,Radius,Phase,Opacity,bFollowsCaster?5:8,Axis,Right};
 if(Charging) {
  // The caster gets a small focusing seal. The physical warning is still
  // drawn at the actual target, so the seal cannot be mistaken for its area.
  const FVector Up=FVector::UpVector;
  Burst.Mesh.Arc(FVector::ZeroVector,Right,Up,Radius,Phase*2,Phase*2+5.4f,Radius*.026f,
   Alpha(Colors.Body,Opacity*.52f),Alpha(Colors.Tip,Opacity),19);
  Burst.Mesh.Arc(FVector::ZeroVector,Right,(Up+Axis*.5).GetSafeNormal(),Radius*.67f,-Phase*3,3.9f-Phase*3,Radius*.019f,
   Alpha(Colors.Tip,Opacity*.7f),Alpha(Colors.Body,Opacity*.35f),13);
 } else if(Event==EEvent::Block||Event==EEvent::Shatter) {
  // The impact normal can point straight up on a shell roof.
  const FVector Normal=TurnDirection.IsNearlyZero()?Axis:TurnDirection;
  FVector U,V;
  Normal.FindBestAxisVectors(U,V);
  const bool Broken=Event==EEvent::Shatter;
  const FVector Bias=Normal*6.f;
  for(int32 I=0;I<4;++I) {
   const float Angle=I*.5f*PI;
   const FVector Out=U*FMath::Cos(Angle)+V*FMath::Sin(Angle);
   const FVector Center=Broken?Out*(Scale*.58f*Ease)-FVector::UpVector*(Scale*.34f*Phase*Phase):Bias;
   const float Span=Broken?.58f*(1.f-.75f*Phase):.72f;
   Burst.Mesh.Arc(Center,U,V,Broken?Scale*.38f:Radius,Angle-Span,Angle+Span,Scale*.024f,
    Alpha(Colors.Tip,Opacity),Alpha(Colors.Body,Opacity*.8f),6);
   if(!Broken) Burst.Mesh.Ribbon(Bias+Out*(Radius*.8f),Bias+Out*(Radius*.47f),
    Scale*.03f,Scale*.008f,Alpha(Colors.Tip,Opacity),Alpha(Colors.Body,Opacity*.45f));
  }
 } else if(Event==EEvent::NeedleTurn) {
  // A short fork opens at the wall along the actual outgoing 3D heading.
  // It marks the turn only, with no contact ring or predicted target.
  const FVector Tip=TurnDirection*Scale*(.62f+.38f*Ease);
  const FVector Wing=FVector::CrossProduct(TurnDirection,Right);
  for(int Sign:{-1,1}) {
   const FVector Joint=Tip*.42+Wing*(Sign*Scale*(.12f+.26f*Ease));
   Burst.Mesh.Ribbon(FVector::ZeroVector,Joint,3.f,2.f,
    Alpha(Colors.Tip,Opacity),Alpha(Colors.Body,Opacity));
   Burst.Mesh.Ribbon(Joint,Tip,2.f,.55f,
    Alpha(Colors.Body,Opacity),Alpha(Colors.Tip,Opacity*.65f));
  }
 } else if(Event==EEvent::BroodSurge) {
  // Three roots share one strike. Keep the air above the low forks clear.
  const FVector Base(0,0,14);
  const float Rise=CultShub::Rise(Phase);
  const FLinearColor Sap(.83f,.92f,.29f,Opacity);
  for(int I=0;I<3;++I) {
   const float A=CultShub::RootAngle(I);
   const FVector Root(FMath::Cos(A),FMath::Sin(A),0);
   const FVector Fork=FVector::CrossProduct(FVector::UpVector,Root);
   const FVector Joint=Base+(Root*.42f+FVector::UpVector*(.18f*Rise))*Scale;
   Burst.Mesh.Ribbon(Base+Root*(Scale*.15f),Joint,Scale*.038f,Scale*.022f,Alpha(Colors.Body,Opacity),Sap);
   for(int Sign:{-1,1}) {
    const FVector Tip=Joint+(Root+Fork*(Sign*.65f))*Scale*(.22f+.14f*Ease);
    Burst.Mesh.Ribbon(Joint,Tip,Scale*.021f,Scale*.004f,Sap,Alpha(Colors.Tip,Opacity*.54f));
    Burst.Mesh.Arc(Base,FVector::ForwardVector,FVector::RightVector,Scale*(.22f+.72f*Ease),
     A+Sign*.24f,A+Sign*.9f,Scale*.009f,Alpha(Colors.Body,Opacity),Sap,8);
   }
  }
 } else if(Event==EEvent::Wake) {
  const float Crest=CultNodens::Crest(Phase)*Scale;
  const FVector Lift=FVector::UpVector*(12.f+Scale*.08f*FMath::Sin(PI*Phase));
  const FLinearColor Foam(.58f,.94f,1.f,Opacity);
  for(int Sign:{-1,1}) {
   const float A=Sign*PI*.5f;
   Burst.Mesh.Arc(Lift,FVector::ForwardVector,FVector::RightVector,Crest,A-1.1f,A+1.1f,Scale*.014f,
    Alpha(Colors.Body,Opacity),Foam,16);
   for(int I=-2;I<=2;++I) {
    const float Angle=A+I*.45f;
    const FVector Out(FMath::Cos(Angle),FMath::Sin(Angle),0);
    Burst.Mesh.Ribbon(Out*Crest+Lift,Out*(Crest*.87f)+Lift*1.8f,Scale*.012f,Scale*.002f,
     Foam,Alpha(Colors.Tip,0));
   }
  }
 } else if(Event==EEvent::Brine||Event==EEvent::Undertow) {
  // One audible tide at the patient. Only actual returned HP draws a
  // smaller, silent inward current at the caster.
  const bool Returning=Event==EEvent::Undertow;
  const float Wave=Scale*CultHydra::TideRadius(Phase,Returning);
  const FLinearColor Foam(.52f,1.f,.94f,Opacity);
  const FLinearColor Deep(.04f,.55f,.82f,Opacity*.6f);
  for(int I=0;I<3;++I) {
   const float A=2*PI*I/3+(Returning?-Ease:Ease);
   const FVector Lift=FVector::UpVector*Scale*(.32f*Ease-.28f);
   Burst.Mesh.Arc(Lift,Axis,Right,Wave,A,A+1.65f,Scale*.036f,Deep,Foam,10);
   const FVector Fin=(Axis*FMath::Cos(A)+Right*FMath::Sin(A))*Wave;
   Burst.Mesh.Ribbon(Lift+Fin,Lift+Fin*.85+FVector::UpVector*Scale*.28f,
    Scale*.048f,Scale*.006f,Foam,Alpha(Colors.Tip,Opacity*.25f));
  }
 } else if(Event==EEvent::Remedy) {
  // Opposed, rising coils leave the center of the target clear.
  const FLinearColor Jade(.17f,.96f,.45f,Opacity);
  for(int Sign:{-1,1}) {
   FVector Previous=FVector::ZeroVector;
   for(int I=0;I<=20;++I) {
    const float U=I/20.f;
    const auto Pose=CultYig::Remedy(Phase,U);
    const FVector Radial=Axis*FMath::Cos(Pose.Angle)+Right*FMath::Sin(Pose.Angle);
    const FVector Next=(Radial*(Sign*Pose.Radius)+FVector::UpVector*Pose.Height)*Scale;
    if(I>0) Burst.Mesh.Ribbon(Previous,Next,Scale*(.012f+.026f*U),Scale*.016f,
     Jade,Alpha(Colors.Tip,Opacity*(.25f+.75f*U)));
    Previous=Next;
   }
  }
 } else if(Event==EEvent::Renewal) {
  // A knot at the patient from frame zero. Paired strands cinch inward
  // during the hand spread and vanish before the recovery finishes.
  const float Spread=CultShogg::Smooth(Age/CultShogg::SpreadTime);
  for(int Sign:{-1,1}) {
   const float Start=Sign*Phase*PI;
   Burst.Mesh.Arc(FVector::UpVector*(Sign*35.f*Spread),Axis,Right,
    Scale*(1.f-.45f*Spread),Start,Start+1.7f*PI,6.f*Opacity,
    Alpha(Colors.Body,Opacity*.32f),Alpha(Colors.Tip,Opacity),16);
   if(StitchSource.IsNearlyZero()||Age>=.36f) continue;
   FVector Previous=StitchSource;
   const float Fade=1.f-Age/.36f;
   for(int I=1;I<=12;++I) {
    const float U=I/12.f;
    const float Twist=2*PI*(U+Spread);
    const FVector Curl=Right*FMath::Cos(Twist)+FVector::UpVector*FMath::Sin(Twist);
    const FVector Next=StitchSource*(1.f-U)+Curl*(Sign*54.f*CultShogg::StitchWidth(U)*Fade);
    Burst.Mesh.Ribbon(Previous,Next,5.f*Fade,5.f*Fade,
     Alpha(Colors.Body,Fade*.6f),Alpha(Colors.Tip,Fade*.78f));
    Previous=Next;
   }
  }
 } else if(Event==EEvent::Nightmare) {
  // The iris pinches closed while the outer wake breaks into eight low curls.
  const FVector Lift(0,0,16);
  const float Iris=Scale*(.14f-.13f*Ease);
  Burst.Mesh.Arc(Lift,Axis,Right,Iris,0,2*PI,Scale*.009f,
   Alpha(Colors.Tip,Opacity),Alpha(Colors.Body,Opacity),16);
  for(int Side:{-1,1}) {
   const FVector Crown=Lift+Right*(Side*Scale*.31f*(1.f-Ease));
   for(int End:{-1,1}) Burst.Mesh.Ribbon(Crown,Lift+Axis*(End*Scale*.64f),
    Scale*.014f,Scale*.003f,Alpha(Colors.Tip,Opacity),Alpha(Colors.Body,Opacity*.55f));
  }
  for(int I=0;I<8;++I) {
   const float Start=I*PI*.25f+Phase*.36f;
   Burst.Mesh.Arc(Lift+FVector(0,0,Scale*.09f*FMath::Sin(PI*Phase)),Axis,Right,
    Scale*(.98f-.24f*Ease),Start,Start+.56f,Scale*.008f,
    Alpha(Colors.Body,Opacity*.28f),Alpha(Colors.Tip,Opacity*.83f),5);
  }
 } else if(Event==EEvent::Fold) {
  // One contact ring splits inward and outward. Keep the high part sparse.
  const FVector Lift(0,0,18);
  const float Peak=Scale*CultYog::RiftPeak;
  Burst.Mesh.Arc(Lift,Axis,Right,FMath::Lerp(Peak,Scale,Ease),0,2*PI,Scale*.012f,
   Alpha(Colors.Tip,Opacity),Alpha(Colors.Body,Opacity*.65f),32);
  Burst.Mesh.Arc(Lift,Axis,Right,Peak*(1.f-.96f*Ease),0,2*PI,Scale*.009f,
   Alpha(Colors.Body,Opacity*.64f),Alpha(Colors.Tip,Opacity),24);
  for(int I=0;I<8;++I) {
   const float Angle=I*PI*.25f+Phase*.48f;
   const FVector Ray=Axis*FMath::Cos(Angle)+Right*FMath::Sin(Angle);
   const FVector Root=Lift+Ray*Peak*(1.f-.36f*Ease);
   const float Height=Scale*(.025f+.13f*FMath::Sin(PI*Phase));
   Burst.Mesh.Ribbon(Root,Root-Ray*Scale*.08f+FVector(0,0,Height),Scale*.013f,Scale*.002f,
    Alpha(Colors.Tip,Opacity),Alpha(Colors.Body,Opacity*.18f));
  }
 } else {
  switch(Colors.Form) {
   case EForm::Curl: Burst.Curl(Look==ELook::Tide); break;
   case EForm::Rune: Burst.Rune(); break;
   case EForm::Crack: Burst.Crack(); break;
   case EForm::Bloom: Burst.Bloom(); break;
   case EForm::Spiral: Burst.Spiral(); break;
   case EForm::Arc: Burst.ArcFan(false); break;
   case EForm::Lance: Burst.ArcFan(true); break;
   case EForm::Shell: Burst.Shell(); break;
  }
  if(Colors.Form!=EForm::Bloom&&Colors.Form!=EForm::Spiral) Burst.Sparks(.93f,.58f,Burst.Count);
  if(!bFollowsCaster&&Event==EEvent::Contact) {
   if(Look==ELook::Venom||Look==ELook::Spore||Look==ELook::Tide||Look==ELook::Brood) Burst.Splatter();
   const FVector Lift=FVector::UpVector*Radius*.07;
   Burst.Mesh.Arc(Lift,Axis,Right,Radius*.91f,0,2*PI,Radius*.028f,
    Alpha(Colors.Tip,Opacity*.73f),Alpha(Colors.Body,Opacity*.32f),24);
  }
  if(bTrailCaster&&bFollowsCaster) {
   const FVector Now=GetActorLocation();
   if(MotionWake.IsEmpty()||!MotionWake.Last().Equals(Now,5.f)) MotionWake.Add(Now);
   if(MotionWake.Num()>6) MotionWake.RemoveAt(0,MotionWake.Num()-6,EAllowShrinking::No);
   for(int32 Index=1;Index<MotionWake.Num();++Index) {
    const float Weight=Index/float(MotionWake.Num()-1);
    for(int32 Side:{-1,1}) {
     const FVector Offset=Right*Side*Scale*.18;
     Burst.Mesh.Ribbon(MotionWake[Index-1]-Now+Offset,MotionWake[Index]-Now+Offset,Scale*.085f,Scale*.039f,
      Alpha(Colors.Body,Opacity*Weight*.5f),Alpha(Colors.Tip,Opacity*Weight*.86f));
    }
   }
  }
 }
 Burst.Mesh.Apply(Filaments);
 if(Material) {
  Material->SetVectorParameterValue(TEXT("Color"),Colors.Body);
  Material->SetScalarParameterValue(TEXT("Intensity"),Charging?2.2f:2.6f*Opacity);
 }
}
