#include "CultPlayHUD.h"
#include "CultUlhuPlayerPawn.h"
#include "CultSkillAttack.h"
#include "CultCthulhuPolicy.h"
#include "CultYogPolicy.h"
#include "CultGhatanPolicy.h"
#include "CultCanvasLabel.h"
#include "Components/CapsuleComponent.h"
#include "CultHUDProjection.h"
#include "CultThreatLabels.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "CultWardWarning.h"
#include "CultMatchDirector.h"
#include "UI/CultUIStyle.h"

void DrawCultCombatFeel(ACultPlayHUD* HUD,ACultUlhuPlayerPawn* P,UCanvas* C)
{
 auto* PC=HUD->GetOwningPlayerController(); if(!PC) return;
 const float S=FMath::Clamp(FMath::Min(C->SizeX/1600.f,C->SizeY/900.f),.55f,2.f);
 const float X=C->SizeX*.5f,Y=C->SizeY*.5f;
 const FLinearColor Coral(1.f,.3f,.18f),Gold(1.f,.75f,.3f),Blue(.15f,.85f,1.f);
 const auto* Match=ACultMatchDirector::Find(P->GetWorld());
 if(!Match) CultWardWarning::Draw(HUD,P,C);
 const float Hurt=P->HurtFeedbackTime()/.32f;
 if(Hurt>0) {
  const FLinearColor Edge(1.f,.1f,.08f,Hurt*.38f);
  HUD->DrawRect(Edge,0,0,C->SizeX,7*S); HUD->DrawRect(Edge,0,C->SizeY-7*S,C->SizeX,7*S);
  HUD->DrawRect(Edge,0,0,7*S,C->SizeY); HUD->DrawRect(Edge,C->SizeX-7*S,0,7*S,C->SizeY);
  if(P->HasIncomingDirection()) {
   const FVector To=(P->IncomingOrigin()-P->GetActorLocation()).GetSafeNormal2D();
   const FVector Local=To.RotateAngleAxis(-P->AimRotation().Yaw,FVector::UpVector);
   const FVector2D D(Local.Y,-Local.X),Side(-D.Y,D.X),Tip=FVector2D(X,Y)+D*96*S;
   for(int Sign:{-1,1}) { const FVector2D End=Tip-D*14*S+Side*Sign*8*S; HUD->DrawLine(Tip.X,Tip.Y,End.X,End.Y,Coral,3*S); }
  }
 }
 for(const auto& R:P->ImpactTexts()) {
  FVector2D V; if(!CultHUDProjection::Project(C,R.Point,V)||V.X<20||V.X>C->SizeX-90||V.Y<30||V.Y>C->SizeY-100) continue;
  const float Fade=FMath::Clamp((.85f-R.Age)/.25f,0.f,1.f);
  auto Color=R.Killed?Gold:FLinearColor::White; Color.A=Fade;
  const float TextY=V.Y-28*S-R.Age*48*S;
  if(TextY+24*S>HUD->CombatContentTop()-8*S) continue;
  CultCanvasLabel(C,R.Amount>=1?FString::Printf(TEXT("%.0f"),R.Amount):TEXT("<1"),Color,V.X+12*S,TextY,(R.Killed?20.f:16.f)*S);
 }
 if(P->KillConfirmTime()>0) CultCanvasLabel(C,TEXT("ELIMINATED"),Gold,X-55*S,Y+32*S,14*S);
 if(P->EvadeConfirmTime()>0) CultCanvasLabel(C,TEXT("DODGED"),Blue,X-34*S,Y+56*S,14*S);
 // Cyan means aim/commit, never a confirmed hit. Gold hit markers still come
 // exclusively from the existing authoritative impact confirmation path.
 if(Match&&Match->Mode()==ECultPlayMode::Domination&&!HUD->Presentation().Expanded&&!P->MatchDead()) {
  const auto& Motion=P->AttackPlayback();
  const float Age=P->GetWorld()->GetTimeSeconds()-Motion.Began;
  if(Motion.Move>=CultAttackMotion::EMove::Primary&&Motion.Move<=CultAttackMotion::EMove::R&&Age>=0&&Age<Motion.Contact&&Motion.Contact>0) {
   const float Progress=FMath::Clamp(Age/Motion.Contact,0.f,1.f);
   HUD->DrawRect(FLinearColor(.01f,.03f,.04f,.8f),X-24*S,Y+26*S,48*S,2*S);
   HUD->DrawRect(Blue,X-24*S,Y+26*S,48*S*Progress,2*S);
  }
 }
 const float Remaining=P->MeleeRecovery();
 if(Remaining>0&&!P->MatchDead()) {
  const float Duration=FMath::Max(.01f,P->PrimaryRecoveryDuration());
  const float Progress=1.f-FMath::Clamp(Remaining/Duration,0.f,1.f);
  const float Left=X-45*S,Top=C->SizeY-104*S,Width=90*S;
  const float Window=ACultUlhuPlayerPawn::MeleeBufferWindow;
  const bool Melee=!PC->bShowMouseCursor&&P->MeleePrimary()&&!P->IsIncapacitated()&&!P->ControlState().Stop&&!P->IsRmbHeld();
  HUD->DrawRect(FLinearColor(.02f,.05f,.09f,.8f),Left,Top,Width,3*S);
  HUD->DrawRect(Melee&&Remaining<=Window?Blue:FLinearColor(.55f,.65f,.7f),Left,Top,Width*Progress,3*S);
  if(Melee) HUD->DrawRect(Blue,Left+Width*(1.f-Window/Duration),Top-S,S,5*S);
 }

 // World geometry shows the real volume. Keep only two small timed labels here.
 using CultThreatLabels::FAnchor;
 struct FThreat { ACultSkillAttack* Attack; FAnchor Anchor; int Priority; bool Inside; FVector Contact; };
 const bool Domination=Match&&Match->Mode()==ECultPlayMode::Domination&&!P->MatchDead()&&!HUD->Presentation().Expanded;
 TArray<FThreat,TInlineAllocator<8>> Threats;
 const float Top=100*S,Bottom=FMath::Min(C->SizeY-180*S,HUD->CombatContentTop()-12*S);
 for(TActorIterator<ACultSkillAttack> It(P->GetWorld());It;++It) {
  if(!It->IsWindingUp()||!ACultSkillAttack::Alive(It->GetOwner())) continue;
  const bool Gaze=It->SignalStyle==CultGhatan::GazeSignal&&It->Shape==ACultSkillAttack::EShape::Bolt;
  if((It->Shape==ACultSkillAttack::EShape::Bolt&&!Gaze)||It->Shape==ACultSkillAttack::EShape::Beam) continue;
  const bool Enemy=ACultSkillAttack::Enemy(P,It->GetOwner());
  if(Gaze) {
   const auto* Body=P->CombatCapsule();
   if(!Body||P->MatchDead()) continue;
   const float Radius=Body->GetScaledCapsuleRadius();
   const FVector Spine=Body->GetUpVector()*(Body->GetScaledCapsuleHalfHeight()-Radius);
   const FVector Centre=Body->GetComponentLocation(),Start=It->GetActorLocation();
   FVector RayPoint,BodyPoint;
   FMath::SegmentDistToSegmentSafe(Start,Start+It->Direction*It->Reach,Centre-Spine,Centre+Spine,RayPoint,BodyPoint);
   if(!CultGhatan::Warn(Enemy,FVector::Dist(RayPoint,BodyPoint),Radius,It->Radius,It->Direction.X,It->Direction.Y)) continue;
   // This is a local instruction only. The server still checks fresh facing
   // at impact, so turning back before contact can restore the full stun.
   const FVector Facing=PC->GetControlRotation().Vector();
   if(CultGhatan::Averted(Facing.X,Facing.Y,It->Direction.X,It->Direction.Y)||!It->GazeReaches(P)) continue;
  }
  if(It->Shape==ACultSkillAttack::EShape::Sweep&&!Enemy) continue;
  const float Edge=FVector::Dist2D(It->GetActorLocation(),P->GetActorLocation())-It->Reach-P->GetSimpleCollisionRadius();
  if(Edge>4000) continue;
  FVector Contact=FVector::ZeroVector;
  const bool Inside=Domination&&Enemy&&It->Shape==ACultSkillAttack::EShape::GroundDisk&&
   ACultSkillAttack::AreaContact(It->Shape,It->GetActorLocation(),It->Direction,It->Reach,It->Radius,It->HalfAngle,P,Contact);
  FVector2D Screen=FVector2D::ZeroVector;
  const bool Visible=CultHUDProjection::Project(C,It->GetActorLocation()+FVector(0,0,120),Screen)&&
   Screen.X>=70*S&&Screen.X<=C->SizeX-120*S;
  FAnchor Label{float(Screen.X),float(Screen.Y)};
  if(!CultThreatLabels::AnchorDisk(Label,Visible,Inside,X,Y,S,Top,Bottom)) continue;
  Threats.Add(FThreat{*It,Label,CultThreatLabels::Priority(Enemy,Edge<500,Inside||(Domination&&Gaze)),Inside,Contact});
 }
 Threats.Sort([](const FThreat& A,const FThreat& B){
  if(A.Priority!=B.Priority) return A.Priority<B.Priority;
  return A.Attack->TimeUntilActive()<B.Attack->TimeUntilActive();
 });
 int Drawn=0;
 FAnchor First{};
 for(const auto& Threat:Threats) {
  if(Drawn==2) break;
  auto Label=Threat.Anchor;
  if(!CultThreatLabels::Place(Label,Drawn?&First:nullptr,S,Top,Bottom)) continue;
  auto* A=Threat.Attack;
  if(Threat.Inside) {
   // Use the same cover ray as Area(), even when the third-person camera
   // can see around a corner. This warning says the body is exposed now.
   if(!ACultSkillAttack::Clear(P->GetWorld(),A->GetActorLocation()+FVector(0,0,40),Threat.Contact,A->GetOwner(),P)) continue;
  } else if(!ACultSkillAttack::Clear(P->GetWorld(),PC->PlayerCameraManager->GetCameraLocation(),A->GetActorLocation(),P,A->GetOwner())) continue;
  if(!Drawn) First=Label;
  ++Drawn;
  const bool Enemy=Threat.Priority<2;
  const float Progress=A->WindupProgress(); auto Color=Enemy?Coral:Blue; Color.A=.55f+Progress*.45f;
  const TCHAR* Kind=A->SignalStyle==CultYog::RiftSignal?TEXT("RIFT"):
   A->SignalStyle==CultCthulhu::NightmareSignal?TEXT("FEAR"):A->Shape==ACultSkillAttack::EShape::Sweep?TEXT("SWING"):A->Shape==ACultSkillAttack::EShape::Sphere?TEXT("AURA"):A->Shape==ACultSkillAttack::EShape::Cone?TEXT("CONE"):TEXT("IMPACT");
  const FString Prompt=A->SignalStyle==CultGhatan::GazeSignal?FString(TEXT("LOOK AWAY")):
   FString::Printf(TEXT("%s  %.1fs"),Kind,FMath::Max(.1f,A->TimeUntilActive()));
  CultCanvasLabel(C,Prompt,Color,Label.X-45*S,Label.Y-18*S,12*S);
  HUD->DrawRect(FLinearColor(.015f,.025f,.035f,.85f),Label.X-45*S,Label.Y,90*S,3*S);
  HUD->DrawRect(Color,Label.X-45*S,Label.Y,90*S*Progress,3*S);
 }
}
