#include "CultMatchDirector.h"
#include "CultCombatAudio.h"
#include "CultBattlefieldLayout.h"
#include "CultWardWarning.h"
#include "CultHUDSpace.h"
#include "CultMatchState.h"
#include "CultMobaRoute.h"
#include "CultJungleCamp.h"
#include "CultFeralBeast.h"
#include "CultPlayHUD.h"
#include "CultCanvasLabel.h"
#include "CultHeroPlates.h"
#include "CultHUDProjection.h"
#include "UI/CultUIStyle.h"
#include "CultUlhuPlayerPawn.h"
#include "CultMatchUnit.h"
#include "Engine/Canvas.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "Fonts/FontMeasure.h"
#include "CultBlackglassHUD.h"
#include "CultDominationMapCache.h"
#include "CultDominationArt.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/IConsoleManager.h"

namespace {
TAutoConsoleVariable<int32> PracticeTrialEnabled(TEXT("cult.Practice.Trial"),1,TEXT("Optional offline Domination drill; zero disables it. No saved progression."));
// Circle/self, square/ally, triangle/enemy; objective uses a larger hexagon.
// Bone outlines over an ink halo keep these readable without team hue.
void TacticalGlyph(ACultPlayHUD* HUD,FVector2D At,float R,float S,int Kind,FLinearColor Color) {
 TArray<FVector2D,TInlineAllocator<8>> Points;
 if(Kind==1) Points={FVector2D(-R,-R),FVector2D(R,-R),FVector2D(R,R),FVector2D(-R,R)};
 else if(Kind==2) Points={FVector2D(0,-R),FVector2D(R,R),FVector2D(-R,R)};
 else {const int Count=Kind==3?6:8;for(int I=0;I<Count;++I) {const float T=I*2*PI/Count;Points.Add(FVector2D(FMath::Cos(T)*R,FMath::Sin(T)*R));}}
 auto Stroke=[&](FLinearColor C,float Width) {for(int I=0;I<Points.Num();++I) {const auto A=At+Points[I],B=At+Points[(I+1)%Points.Num()];HUD->DrawLine(A.X,A.Y,B.X,B.Y,C,Width);}};
 Stroke(FLinearColor(.008f,.014f,.018f,1),FMath::Max(2.f,4*S));
 Stroke(CultUI::Bone,FMath::Max(1.f,2.2f*S));Stroke(Color,FMath::Max(.55f,S));
 if(Kind==0) HUD->DrawRect(CultUI::Bone,At.X-S,At.Y-S,2*S,2*S);
}
}

void ACultMatchDirector::Draw(ACultPlayHUD* HUD,UCanvas* C,ACultUlhuPlayerPawn* P) {
 if(!State_||!C||!P) return;
 const int Ally=P->GetFaction(),Enemy=1-Ally,LocalSlot=Slot(P);
 const float S=FMath::Clamp(FMath::Min(C->SizeX/1600.f,C->SizeY/900.f),.55f,2.f),W=C->SizeX,H=C->SizeY,M=W*.5f;
 const bool RallyActive=!IsOver()&&P->TeamRally_.Active(State_->Time);
 const bool Blackglass=State_->Capture!=nullptr&&State_->Moba==nullptr;
 const auto Position=Blackglass&&!P->MatchDead()?SealPosition(P->FeetLocation()):ESealPosition::Outside;
 const TCHAR* SealHint=Position==ESealPosition::Altar?TEXT("ON ALTAR"):
  Position==ESealPosition::Floor?TEXT("ON SEAL"):
  Position==ESealPosition::Below?TEXT("SEAL ABOVE"):
  Position==ESealPosition::Above?TEXT("SEAL BELOW"):nullptr;
 const FLinearColor Blue=P->TeamColorFor(Ally),Red=P->TeamColorFor(Enemy),White=CultUI::Bone,Gold=CultUI::Gold,Ink=CultUI::Panel,Muted=CultUI::Muted;
 auto Text=[&](const FString& T,float X,float Y,float Size,FLinearColor Col) { CultCanvasLabel(C,T,Col,X,Y,Size*S); };
 auto Panel=[&](float X,float Y,float A,float B) {
  HUD->DrawRect(Blackglass?FLinearColor(.012f,.022f,.027f,.94f):Ink,X,Y,A,B);
  if(Blackglass) {
   const auto Edge=White.CopyWithNewOpacity(.42f);const float Line=FMath::Max(.75f,.7f*S);
   HUD->DrawLine(X,Y,X+A,Y,Edge,Line);HUD->DrawLine(X,Y+B,X+A,Y+B,Edge,Line);
   HUD->DrawLine(X,Y,X,Y+B,Edge,Line);HUD->DrawLine(X+A,Y,X+A,Y+B,Edge,Line);
  }
 };
 const double RitualNow=GetWorld()->GetTimeSeconds();
 const bool RitualReady=HasAuthority()||(State_->RemoteReady&&State_->RitualSnapshotAt>=0&&RitualNow-State_->RitualSnapshotAt<=3);
 const auto PreviousBeat=State_->Ritual.Beat(RitualNow);
 State_->Ritual.Observe({Mode()==ECultPlayMode::Domination,RitualReady,Contested(),Overtime(),IsOver(),Elapsed(),Warmup()},RitualNow);
 const auto RitualBeat=State_->Ritual.Beat(RitualNow);
 // Use the same debounced transition as the banner. Repeated canvas
 // draws and reconnect snapshots must never replay the strike.
 if(RitualBeat!=PreviousBeat&&!IsPaused()&&!IsOver()) {
  if(RitualBeat==CultRitual::EBeat::Contested) PlayCultCombatCue(GetWorld(),ECultCombatCue::SealContest,.17f);
  else if(RitualBeat==CultRitual::EBeat::SuddenDeath) PlayCultCombatCue(GetWorld(),ECultCombatCue::SuddenDeath,.24f);
 }
 const float RitualAlpha=State_->Ritual.Opacity(RitualNow);
 const auto& View=HUD->Presentation();
 const auto Data=P->CombatHUD();
 const auto ThreatPanel=CultWardWarning::Panel(CultWardWarning::Observe(P),Data.DashCooldown,C,View.Expanded,Data.Stamina);
 const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
 auto Fit=[&](FString T,float Width,float Points) {
  const auto Font=CultUI::Font(Points*S); if(Measure->Measure(T,Font).X<=Width) return T;
  while(!T.IsEmpty()&&Measure->Measure(T+TEXT("..."),Font).X>Width) T.LeftChopInline(1);
  return T+TEXT("...");
 };
 auto Wrap=[&](const FString& T,float Width,float Points) {
  const auto Font=CultUI::Font(Points*S); TArray<FString> Words; T.ParseIntoArrayWS(Words); FString Result,Line;
  for(const auto& Word:Words) {
   const FString Candidate=Line.IsEmpty()?Word:Line+TEXT(" ")+Word;
   if(!Line.IsEmpty()&&Measure->Measure(Candidate,Font).X>Width) { Result+=Line+TEXT("\n"); Line=Fit(Word,Width,Points); }
   else Line=Fit(Candidate,Width,Points);
  }
  return Result+Line;
 };
 // Reserve the actual ability/RMB/notice bounds, including on small displays.
 const float Map=FMath::Clamp(HUD->CombatContentTop()-88*S-48*S,80*S,205*S),MX=W-Map-24*S,MY=88*S;
 const float FeedRow=Measure->Measure(TEXT("YOU > ENEMY"),CultUI::Font(12*S)).Y+12*S;
 const auto TabSize=Measure->Measure(TEXT("TAB  DETAILS"),CultUI::Font(9*S));
 const auto Tactical=CultBlackglass::Layout(W,H,S,HUD->CombatContentTop(),FeedRow,!State_->Eliminations.IsEmpty(),float(TabSize.X),float(TabSize.Y));
 if(!(View.Expanded&&ThreatPanel.Bounds.bIsValid)) {
 Panel(M-205*S,12*S,410*S,64*S);
 if(Blackglass) {TacticalGlyph(HUD,FVector2D(M-191*S,32*S),4*S,S,1,Blue);TacticalGlyph(HUD,FVector2D(M+185*S,32*S),4*S,S,2,Red);}
 using CaptureRules=cultulhu::CapturePointMode;
 const float Left=State_->Capture?CultRitual::Banked(Score(Ally)):CoreHealth(Ally);
 const float Right=State_->Capture?CultRitual::Banked(Score(Enemy)):CoreHealth(Enemy);
 Text(FString::Printf(TEXT("%.0f"),Left),M-175*S,18*S,27,Blue); Text(FString::Printf(TEXT("%.0f"),Right),M+110*S,18*S,27,Red);
 float Limit=State_->Capture?float(CaptureRules::TIME_LIMIT):1200; int Remaining=FMath::CeilToInt(FMath::Max(0.f,Limit-Elapsed()));
 Text(Overtime()?TEXT("OVERTIME"):FString::Printf(TEXT("%02d:%02d"),Remaining/60,Remaining%60),M-42*S,17*S,20,White);
 FString Status;
 if(!State_->Capture) {
  Status=FString::Printf(TEXT("TOWERS  %d : %d  |  WAVE IN %.0fs"),TowersAlive(Ally),TowersAlive(Enemy),FMath::CeilToFloat(State_->NextWave));
 } else {
  if(IsOver()) Status=TEXT("FINAL SCORE");
  else if(!RitualReady) Status=TEXT("SYNCING SEAL");
  else if(Warmup()>0) Status=TEXT("PREPARE TO CLAIM THE SEAL");
  else if(Contested()) Status=FString::Printf(TEXT("CONTESTED  |  KILLS +%d"),int(CaptureRules::KILL_POINTS));
  else if(Holder()==Ally||Holder()==Enemy)
   Status=FString::Printf(TEXT("%s SEAL  +%g / SECOND"),Holder()==Ally?TEXT("YOUR"):TEXT("ENEMY"),double(CaptureRules::HOLD_POINTS_PER_SEC));
  else Status=TEXT("CAPTURE THE CENTRAL SEAL");
  const int Lead=CultRitual::FractionalLead(Score(Ally),Score(Enemy));
  FString Goal=FString::Printf(TEXT("FIRST TO %d"),int(CaptureRules::TARGET_SCORE));
  if(IsOver()) Goal=Winner()<0?TEXT("DRAW"):Winner()==Ally?TEXT("VICTORY"):TEXT("DEFEAT");
  else if(Overtime()) Goal=TEXT("NEXT SCORE WINS");
  else if(Lead&&RitualReady&&Elapsed()>=Limit-30.f) Goal=Lead>0?TEXT("YOU LEAD"):TEXT("THEY LEAD");
  else if(SealHint&&RitualReady&&Warmup()<=0) Goal=SealHint;
  const float GoalX=M+174*S-Measure->Measure(Goal,CultUI::Font(12*S)).X;
  Text(Goal,GoalX,51*S,12,White);
  Status=Fit(Status,GoalX-(M-174*S)-8*S,12);
 }
 Text(Status,M-174*S,51*S,12,Contested()&&!IsOver()&&RitualReady?Gold:Muted);
 }
 const float CopyWidth=FMath::Min(740*S,MX-58*S),CopyX=34*S,Pad=8*S;
 float CopyBottom=88*S;
 if(View.ShowHint&&!ThreatPanel.Bounds.bIsValid) {
  const FString Help=Wrap(View.Hint,CopyWidth,12); const auto Size=Measure->Measure(Help,CultUI::Font(12*S));
  CopyBottom=94*S+Size.Y+Pad;
  HUD->DrawRect(Ink.CopyWithNewOpacity(Ink.A*View.HintOpacity),24*S,87*S,Size.X+20*S,CopyBottom-87*S);
  Text(Help,CopyX,94*S,12,Gold.CopyWithNewOpacity(View.HintOpacity));
 }
 if(auto* F=Fighter(P)) if(F->Respawn>0) { Panel(M-190*S,H*.45f,380*S,75*S); Text(TEXT("VESSEL DEFEATED"),M-125*S,H*.45f+10*S,22,Red); Text(FString::Printf(TEXT("Returning to your temple in %.0f"),FMath::CeilToFloat(F->Respawn)),M-150*S,H*.45f+42*S,16,White); }
 FBox2D ObjectiveAlert(ForceInit);
 // One Domination phase owner replaces only the matching legacy notices;
 // ownership/rally notices and all DOTGOO announcements retain their path.
 FString RitualTitle,RitualDetail;
 if(RitualBeat==CultRitual::EBeat::Intro) { RitualTitle=TEXT("THE SEAL WAKES");RitualDetail=TEXT("Beneath the ruins, the old rite stirs."); }
 else if(RitualBeat==CultRitual::EBeat::Contested) { RitualTitle=TEXT("THE SEAL IS CONTESTED");RitualDetail=TEXT("Clear the seal. Kills still score."); }
 else if(RitualBeat==CultRitual::EBeat::SuddenDeath) { RitualTitle=TEXT("SUDDEN DEATH");RitualDetail=TEXT("First score wins. Contest the seal."); }
 const FString LegacyNotice=Announcement();
 const bool RitualLegacy=Mode()==ECultPlayMode::Domination&&(LegacyNotice.StartsWith(TEXT("DOMINATION |"))||LegacyNotice==TEXT("The battle begins. Follow your objective marker.")||LegacyNotice.StartsWith(TEXT("SUDDEN DEATH |"))||LegacyNotice==TEXT("Match complete.")||LegacyNotice==TEXT("DRAW"));
 const bool RitualBanner=!RitualTitle.IsEmpty()&&!IsOver()&&!IsPaused()&&!P->StatsVisible();
 // A separate opt-in drill in the existing offline path, not a renaming of
 // RouteHint. It yields the same alert slot to rituals, notices and warnings.
 using namespace CultPracticeTrial;
 CultPracticeTrial::FInput TrialInput;
 const auto* GI=Cast<UCultUlhuGameInstance>(GetGameInstance());
 const auto* LocalFighter=Fighter(P);
 auto* LocalPC=HUD->GetOwningPlayerController();
 TrialInput.Domination=Mode()==ECultPlayMode::Domination;
 TrialInput.Standalone=GetNetMode()==NM_Standalone;
 TrialInput.OfflineChoice=GI&&GI->SelectedMode==ECultPlayMode::Domination&&GI->RoomAction==ECultRoomAction::None&&!GI->RoomHosting&&!GI->HostedRoomLobby&&P->IsLocallyControlled()&&!P->IsBot();
 TrialInput.Enabled=PracticeTrialEnabled.GetValueOnGameThread()!=0;
 TrialInput.Alive=LocalFighter&&LocalFighter->Respawn<=0&&!P->MatchDead();
 TrialInput.Blocked=View.Expanded||ThreatPanel.Bounds.bIsValid||RitualBeat!=CultRitual::EBeat::None||(!LegacyNotice.IsEmpty()&&!RitualLegacy)||!LocalPC||LocalPC->bShowMouseCursor;
 TrialInput.Over=IsOver();TrialInput.Team=Ally;TrialInput.Holder=Holder();TrialInput.Contested=Contested();
 TrialInput.Elapsed=Elapsed();TrialInput.Warmup=Warmup();
 const FVector TrialFeet=P->FeetLocation();
 TrialInput.X=TrialFeet.X;TrialInput.Y=TrialFeet.Y;TrialInput.Z=TrialFeet.Z;
 TrialInput.Inside=InsideCapture(TrialFeet);TrialInput.OnGround=P->GetCharacterMovement()->IsMovingOnGround();
 if(TrialInput.Eligible()) {
  const FString Route=CultDominationArt::RouteHint(TrialFeet);
  if(Route.Contains(TEXT("CATACOMB"))||Route.Contains(TEXT("CRYPT ENTRANCE"))) TrialInput.Route=ERoute::Crypt;
  else if(Route.Contains(TEXT("HIGH WALK"))||Route.Contains(TEXT("OVERLOOK"))||Route.Contains(TEXT("RAMP"))) TrialInput.Route=ERoute::High;
  else if(FMath::Abs(TrialFeet.Z)<150&&FMath::Abs(TrialFeet.Y)<=6500&&FMath::Abs(TrialFeet.X)>=6000&&FMath::Abs(TrialFeet.X)<=18000) TrialInput.Route=ERoute::Low;
 }
 State_->PracticeTrial.Observe(TrialInput,RitualNow,TrialInput.Eligible()&&!TrialInput.Blocked&&LocalPC&&LocalPC->WasInputKeyJustPressed(EKeys::K));
 const bool TrialBanner=TrialInput.Eligible()&&!TrialInput.Blocked&&TrialInput.Alive&&Warmup()<=0&&!IsOver()&&State_->PracticeTrial.Visible();
 FString TrialTitle,TrialDetail;
 if(TrialBanner) {
  switch(State_->PracticeTrial.Step()) {
   case EStep::Offer:TrialTitle=TEXT("TRIAL OF THE DEEP  [K] BEGIN");TrialDetail=TEXT("Optional offline drill: approach, pressure, regroup.");break;
   case EStep::Approach:TrialTitle=TEXT("1 / 3  CHOOSE AN APPROACH  [K] DISMISS");TrialDetail=TEXT("Move along your low approach, crypt flank or high walk.");break;
   case EStep::Influence:
    TrialTitle=TEXT("2 / 3  INFLUENCE THE SEAL  [K] DISMISS");
    TrialDetail=TrialFeet.Z<-800?TEXT("Below the seal. Resurface to hold or contest it."):TrialFeet.Z>4800?TEXT("Above the seal. Drop to its floor or upper altar."):TrialInput.Inside?TrialInput.Contested?TEXT("Contesting: stay briefly to stop enemy scoring."):TrialInput.Holder==Ally?TEXT("Your presence holds the seal. Stay briefly."):TEXT("Occupy the seal until your side controls or contests it."):TEXT("Enter the seal at floor or altar height; overlooks do not capture.");break;
   case EStep::Regroup: {
    TrialTitle=TEXT("3 / 3  REGROUP  [K] DISMISS");
    const float Home=Ally?1.f:-1.f;
    const float Distance=FMath::Min(FVector::Dist2D(TrialFeet,FVector(Home*9000,5000,0)),FVector::Dist2D(TrialFeet,FVector(Home*9000,-5000,0)))/100.f;
    TrialDetail=FMath::Abs(TrialFeet.Z)>=150?TEXT("Return to ground level, then your own low perch ramp."):FString::Printf(TEXT("Leave the seal. Your own low perch ramp: %.0fm. Either flank counts."),Distance);break;
   }
   case EStep::Complete:TrialTitle=TEXT("TRIAL COMPLETE  [K] RETRY");TrialDetail=TEXT("A real route, seal presence and withdrawal. No match reward added.");break;
   case EStep::Failed:TrialTitle=TEXT("TRIAL INTERRUPTED  [K] RETRY");TrialDetail=TEXT("No progress awarded. Respawn or retry when ready.");break;
   default:break;
  }
 }
 if((RitualBanner||TrialBanner||(!LegacyNotice.IsEmpty()&&!RitualLegacy))&&!View.Expanded&&!ThreatPanel.Bounds.bIsValid) {
  const float MaxWidth=FMath::Min(680*S,MX-48*S),AY=FMath::Max(155*S,CopyBottom+(H<500?Pad:2*Pad));
  FString Message=LegacyNotice;
  if(Message.StartsWith(TEXT("Blue "))) Message=FString(Ally==0?TEXT("Allied "):TEXT("Enemy "))+Message.RightChop(5);
  else if(Message.StartsWith(TEXT("Orange "))) Message=FString(Ally==1?TEXT("Allied "):TEXT("Enemy "))+Message.RightChop(7);
  const FString Alert=Wrap(RitualBanner?RitualDetail:TrialBanner?TrialDetail:Message,MaxWidth-2*Pad,12);
  const auto AlertSize=Measure->Measure(Alert,CultUI::Font(12*S));
  const FString Heading=RitualBanner||TrialBanner?Fit(RitualBanner?RitualTitle:TrialTitle,MaxWidth-2*Pad,18):FString();
  const auto HeadingSize=Measure->Measure(Heading,CultUI::Font(18*S));
  const float HeadingH=RitualBanner||TrialBanner?HeadingSize.Y+4*S:0;
  const float Width=FMath::Max(AlertSize.X,RitualBanner||TrialBanner?HeadingSize.X:0.)+2*Pad,Height=AlertSize.Y+HeadingH+2*Pad,AX=FMath::Clamp(M-Width*.5f,24*S,MX-24*S-Width);
  Panel(AX,AY,Width,Height);
  const float Alpha=RitualBanner?RitualAlpha:1.f;
  HUD->DrawRect(Gold.CopyWithNewOpacity(Alpha),AX,AY,2*S,Height);
  if(RitualBanner||TrialBanner) Text(Heading,AX+Pad,AY+Pad,18,Gold.CopyWithNewOpacity(Alpha));
  Text(Alert,AX+Pad,AY+Pad+HeadingH,12,White.CopyWithNewOpacity(Alpha));
  ObjectiveAlert=FBox2D(FVector2D(AX,AY),FVector2D(AX+Width,AY+Height));
 }
 // Always-visible tactical map. The same coordinates drive movement and objectives.
 Panel(MX-8*S,MY-8*S,Map+16*S,Map+52*S);
 const auto MapExtent=CultBattlefieldLayout::HalfExtent(State_->Moba!=nullptr);
 auto Point=[&](FVector V) { return FVector2D(MX+(V.X/(MapExtent.X*2)+.5f)*Map,MY+(.5f-V.Y/(MapExtent.Y*2))*Map); };
 // Draw the physical layout, not a separate painted approximation. Raised decks
 // and solid cover remain legible behind objective and team markers.
 if(Blackglass) {
  for(const auto& Piece:CultDominationMap::Bounds(GetWorld(),this)) {
   auto* Source=Piece.Source.Get();if(!Source||Source->GetCollisionEnabled()==ECollisionEnabled::NoCollision||Piece.Bounds.Max.Z<0) continue;
   const auto A=Point(Piece.Bounds.Min),B=Point(Piece.Bounds.Max);
   const float X=FMath::Clamp(float(A.X),MX,MX+Map),Y=FMath::Clamp(float(B.Y),MY,MY+Map);
   const float RightEdge=FMath::Clamp(float(B.X),MX,MX+Map),BottomEdge=FMath::Clamp(float(A.Y),MY,MY+Map);
   HUD->DrawRect(Piece.Walk?FLinearColor(.19f,.29f,.31f):FLinearColor(.10f,.16f,.18f),X,Y,RightEdge-X,BottomEdge-Y);
  }
 } else for(TActorIterator<AActor> It(GetWorld());It;++It) {
  if(!It->ActorHasTag(TEXT("MatchArena"))||It->ActorHasTag(TEXT("CultMatchFloor"))) continue;
  TInlineComponentArray<UPrimitiveComponent*,1> Pieces(*It);
  for(auto* Mesh:Pieces) { if(Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision) continue;
  const auto Bounds=Mesh->Bounds.GetBox(); if(Bounds.Max.Z<0) continue; auto A=Point(Bounds.Min),B=Point(Bounds.Max);
  const float X=FMath::Clamp(float(A.X),MX,MX+Map),Y=FMath::Clamp(float(B.Y),MY,MY+Map);
  const float MapRight=FMath::Clamp(float(B.X),MX,MX+Map),MapBottom=FMath::Clamp(float(A.Y),MY,MY+Map);
  HUD->DrawRect(It->ActorHasTag(TEXT("CultMatchWalkSurface"))?FLinearColor(.19f,.29f,.31f):FLinearColor(.10f,.16f,.18f),X,Y,MapRight-X,MapBottom-Y);
  }
 }
 if(State_->Moba) for(int Lane=0;Lane<3;++Lane) {
  for(int I=0;I<FCultMobaRoute::Segments;++I) {
   const auto A=Point(FCultMobaRoute::Knot(Lane,I)),B=Point(FCultMobaRoute::Knot(Lane,I+1));
   HUD->DrawLine(A.X,A.Y,B.X,B.Y,FLinearColor(.19f,.29f,.32f),3*S);
  }
 } else if(Blackglass) {
  const auto A=Point(Objective());const auto E=CaptureHalfExtent();const float RX=E.X/(MapExtent.X*2)*Map,RY=E.Y/(MapExtent.Y*2)*Map;
  const auto ObjectiveColor=Holder()==Ally?Blue:Holder()==Enemy?Red:Gold;
  HUD->DrawRect(ObjectiveColor.CopyWithNewOpacity(.22f),A.X-RX,A.Y-RY,RX*2,RY*2);
  // Capture footprint stays rectangular; ownership is distinct from route paint.
  for(int X:{-1,1}) for(int Y:{-1,1}) {
   const auto Corner=A+FVector2D(X*RX,Y*RY);
   HUD->DrawLine(Corner.X,Corner.Y,Corner.X-X*RX*.45f,Corner.Y,White,1.2f*S);
   HUD->DrawLine(Corner.X,Corner.Y,Corner.X,Corner.Y-Y*RY*.45f,White,1.2f*S);
  }
  TacticalGlyph(HUD,A,7*S,S,3,ObjectiveColor);
  if(Contested()) for(int Sign:{-1,1}) HUD->DrawLine(A.X-2*S,A.Y+Sign*2*S,A.X+2*S,A.Y-Sign*2*S,White,1.2f*S);
  else if(Holder()==Ally||Holder()==Enemy) TacticalGlyph(HUD,A,2.4f*S,S,Holder()==Ally?1:2,ObjectiveColor);
 } else { auto A=Point(Objective());const auto E=CaptureHalfExtent();const float RX=E.X/(MapExtent.X*2)*Map,RY=E.Y/(MapExtent.Y*2)*Map;HUD->DrawRect(Holder()==Ally?Blue:Holder()==Enemy?Red:Gold,A.X-RX,A.Y-RY,RX*2,RY*2); }
 if(!State_->Moba) {
  // Match the neutral skyline symbols rather than adding another text legend.
  const auto Crown=Point(FVector(0,27000,0)),Hollow=Point(FVector(0,-27000,0));
  const auto Symbol=CultUI::Bone.CopyWithNewOpacity(.8f);
  HUD->DrawLine(Crown.X-7*S,Crown.Y+3*S,Crown.X+7*S,Crown.Y+3*S,Symbol,1.2f*S);
  for(int K=-1;K<=1;++K) HUD->DrawLine(Crown.X+K*6*S,Crown.Y+3*S,Crown.X+K*6*S,Crown.Y-(K?3:6)*S,Symbol,1.2f*S);
  const FVector2D Corners[]={FVector2D(0,-6),FVector2D(7,0),FVector2D(0,6),FVector2D(-7,0)};
  for(int K=0;K<4;++K) HUD->DrawLine(Hollow.X+Corners[K].X*S,Hollow.Y+Corners[K].Y*S,Hollow.X+Corners[(K+1)%4].X*S,Hollow.Y+Corners[(K+1)%4].Y*S,Symbol,1.2f*S);
  // Dashed underground line and portal brackets distinguish this from the seal.
  const FLinearColor Tunnel(.25f,.65f,.68f);
  for(int Y=-23000;Y<24000;Y+=2200) { const auto A=Point(FVector(0,Y,0)),B=Point(FVector(0,Y+1000,0)); HUD->DrawLine(A.X,A.Y,B.X,B.Y,Tunnel,1.2f*S); }
  for(int Side:{-1,1}) for(int X=-14000;X<14000;X+=2200) { const auto A=Point(FVector(X,Side*12500,0)),B=Point(FVector(X+1000,Side*12500,0)); HUD->DrawLine(A.X,A.Y,B.X,B.Y,Tunnel,1.2f*S); }
  for(int Side:{-1,1}) { const auto A=Point(FVector(-3500,Side*24000,0)),B=Point(FVector(3500,Side*24000,0)); HUD->DrawLine(A.X,A.Y,B.X,B.Y,Tunnel,2*S); }
 }
 // Keep an off-camera call visible without covering the seal or hero glyphs.
 if(RallyActive) {
  const auto At=Point(P->TeamRally_.Point);
  const float X=FMath::Clamp(float(At.X),MX+2*S,MX+Map-2*S);
  const float Y=FMath::Clamp(float(At.Y),MY+2*S,MY+Map-2*S);
  const float Fade=FMath::Clamp(P->TeamRally_.ExpiresAt-State_->Time,0.f,1.f);
  const auto Color=Gold.CopyWithNewOpacity(Fade);
  for(int HSign:{-1,1}) for(int VSign:{-1,1}) {
   const float EdgeX=X+HSign*9*S,EdgeY=Y+VSign*9*S;
   HUD->DrawLine(EdgeX,EdgeY,X+HSign*5*S,EdgeY,Color,2*S);
   HUD->DrawLine(EdgeX,EdgeY,EdgeX,Y+VSign*5*S,Color,2*S);
  }
 }
 for(auto& U:State_->Units) if(U.IsValid()&&U->Health>0) { auto A=Point(U->GetActorLocation()); const float Size=U->IsStructure()?6*S:2*S; HUD->DrawRect(U->Team==Ally?Blue:Red,A.X-Size*.5f,A.Y-Size*.5f,Size,Size); }
 for(const auto& F:State_->Fighters) if(F.Pawn.IsValid()&&F.Respawn<=0) {
  auto A=Point(F.Pawn->FeetLocation());const bool Self=F.Pawn.Get()==P;
  if(Blackglass) TacticalGlyph(HUD,A,FMath::Max(2.5f,(Self?4.5f:3.5f)*S),S,Self?0:F.Team==Ally?1:2,Self?White:F.Team==Ally?Blue:Red);
  else {const float Size=F.Pawn.Get()==P?8*S:5*S;HUD->DrawRect(F.Pawn.Get()==P?White:F.Team==Ally?Blue:Red,A.X-Size*.5f,A.Y-Size*.5f,Size,Size);}
 }
 if(P->GetHealth()>0) {
  const auto Raw=Point(P->FeetLocation()); const float Angle=FMath::DegreesToRadians(P->AimRotation().Yaw);
  const FVector2D Direction(FMath::Cos(Angle),-FMath::Sin(Angle)),Across(-Direction.Y,Direction.X);
  auto ClampMap=[&](FVector2D V) { return FVector2D(FMath::Clamp(V.X,double(MX+2*S),double(MX+Map-2*S)),FMath::Clamp(V.Y,double(MY+2*S),double(MY+Map-2*S))); };
  const auto A=ClampMap(Raw),Tip=ClampMap(A+Direction*14*S); HUD->DrawLine(A.X,A.Y,Tip.X,Tip.Y,White,1.5f*S);
  for(int Sign:{-1,1}) { const auto End=ClampMap(Tip-Direction*5*S+Across*Sign*3*S); HUD->DrawLine(Tip.X,Tip.Y,End.X,End.Y,White,1.5f*S); }
 }
 if(State_->Moba) for(const auto& R:State_->Relics) if(R.Claim<0&&State_->Time>=R.Spawn) { auto A=Point(R.Point); HUD->DrawRect(Gold,A.X-3*S,A.Y-3*S,6*S,6*S); }
 if(State_->Moba) for(TActorIterator<ACultJungleCamp> It(GetWorld());It;++It) {
  const auto A=Point(It->GetActorLocation()); const bool Alive=It->Monster()&&!It->Monster()->IsDead();
  const auto Color=It->Resetting()?Red:Alive?Gold:Muted; const float R=5*S;
  HUD->DrawLine(A.X-R,A.Y,A.X,A.Y-R,Color,1.3f*S); HUD->DrawLine(A.X,A.Y-R,A.X+R,A.Y,Color,1.3f*S);
  HUD->DrawLine(A.X+R,A.Y,A.X,A.Y+R,Color,1.3f*S); HUD->DrawLine(A.X,A.Y+R,A.X-R,A.Y,Color,1.3f*S);
  if(!Alive) Text(FString::Printf(TEXT("%.0f"),FMath::CeilToFloat(It->RespawnRemaining())),A.X+R,A.Y,8,Muted);
 }
 const float FeedY=MY+Map+56*S;
 const int Rows=Blackglass?Tactical.Rows:FMath::Clamp(FMath::FloorToInt((HUD->CombatContentTop()-12*S-FeedY)/FeedRow),0,H<500?1:3);
 const bool Compact=Blackglass?Tactical.Compact:Rows==0&&!State_->Eliminations.IsEmpty();
 if(!View.Guidance&&!View.Expanded) Text(TEXT("TAB  DETAILS"),Blackglass?Tactical.TabX:MX,Blackglass?Tactical.TabY:MY+Map+24*S,9,Muted);
 if(!Compact) {
  if(Blackglass) {
   const bool Stack=Tactical.StackLegend;const float EnemyX=Stack?MX:MX+Map*.52f,EnemyY=MY+Map+(Stack?23:8)*S;
   TacticalGlyph(HUD,FVector2D(MX+3*S,MY+Map+13*S),2.4f*S,S,1,Blue);
   TacticalGlyph(HUD,FVector2D(EnemyX+3*S,EnemyY+5*S),2.4f*S,S,2,Red);
   Text(TEXT("ALLIES"),MX+10*S,MY+Map+8*S,Stack?10:11,Blue);Text(TEXT("ENEMIES"),EnemyX+10*S,EnemyY,Stack?10:11,Red);
  } else {Text(TEXT("ALLIES"),MX,MY+Map+8*S,11,Blue);Text(TEXT("ENEMIES"),MX+Map*.52f,MY+Map+8*S,11,Red);}
 }
 if(!IsOver()&&!IsPaused()&&!P->StatsVisible()) {
  const int Count=FMath::Min(State_->Eliminations.Num(),Compact?1:Rows);
  for(int I=0;I<Count;++I) {
   const auto& E=State_->Eliminations[State_->Eliminations.Num()-1-I]; const float Y=Compact?MY+Map+5*S:FeedY+I*FeedRow;
   const float Width=Map+16*S,Points=Compact?10:12,Inset=6*S;
   const float NameWidth=(Width-2*Inset-Measure->Measure(TEXT(" > "),CultUI::Font(Points*S)).X)*.5f;
   const FString A=Fit(E.AttackerSlot==LocalSlot?TEXT("YOU"):E.Attacker.Replace(TEXT(" (YOU)"),TEXT("")),NameWidth,Points);
   const FString V=Fit(E.VictimSlot==LocalSlot?TEXT("YOU"):E.Victim.Replace(TEXT(" (YOU)"),TEXT("")),NameWidth,Points);
   auto Color=(E.AttackerSlot==LocalSlot||E.VictimSlot==LocalSlot)?Gold:White; Color.A=FMath::Clamp(E.Remaining,0.f,1.f);
   Panel(MX-8*S,Y,Width,FeedRow-2*S); HUD->DrawRect(E.AttackerTeam<0?Muted:E.AttackerTeam==P->GetFaction()?Blue:Red,MX-8*S,Y,2*S,FeedRow-2*S);
   Text(A+TEXT(" > ")+V,MX-8*S+Inset,Y+4*S,Points,Color);
   HUD->DrawRect(E.VictimTeam==P->GetFaction()?Blue:Red,MX+Map+6*S,Y,2*S,FeedRow-2*S);
  }
 }
 FBox2D GoalBounds(ForceInit);
 if((View.ShowWorldGoal||RallyActive)&&!View.Expanded) if(auto* PC=HUD->GetOwningPlayerController()) {
  FVector2D Screen; FVector Goal=RallyActive?P->TeamRally_.Point:State_->Capture?Objective():Base(Enemy);
  if(CultHUDProjection::Project(C,Goal+FVector(0,0,500),Screen)&&Screen.Y>210*S&&Screen.Y< H-240*S) {
   const FString Label=RallyActive?TEXT("RALLY"):State_->Capture?
    (SealHint?FString(SealHint):FString::Printf(TEXT("SEAL  %.0fm"),FVector::Dist(P->FeetLocation(),Goal)/100.f)):CoreOpen(Enemy)?TEXT("ENEMY GOD - EXPOSED"):LaneWardsCleared(Enemy)?TEXT("DESTROY NEXUS WARD"):TEXT("PUSH ALL THREE LANES");
   const auto Size=Measure->Measure(Label,CultUI::Font(13*S)); const float LabelX=FMath::Clamp(float(Screen.X)-float(Size.X)*.5f,24*S,MX-24*S-float(Size.X));
   float LabelY=Screen.Y;
   if(ObjectiveAlert.bIsValid&&FBox2D(FVector2D(LabelX-6*S,LabelY-4*S),FVector2D(LabelX+Size.X+6*S,LabelY+Size.Y+4*S)).Intersect(ObjectiveAlert.ExpandBy(4*S))) LabelY=ObjectiveAlert.Max.Y+8*S;
   GoalBounds=FBox2D(FVector2D(LabelX-6*S,LabelY-4*S),FVector2D(LabelX+Size.X+6*S,LabelY+Size.Y+4*S));
   const FBox2D AimSpace(FVector2D(M-90*S,H*.5f-70*S),FVector2D(M+90*S,H*.5f+70*S));
   if(!GoalBounds.Intersect(AimSpace)&&(!ThreatPanel.Bounds.bIsValid||!GoalBounds.Intersect(ThreatPanel.Bounds.ExpandBy(4*S)))) { Panel(LabelX-6*S,LabelY-4*S,Size.X+12*S,Size.Y+8*S); Text(Label,LabelX,LabelY,13,Gold); }
  }
 }
 const FBox2D PlateSafe(FVector2D(24*S,FMath::Max(210*S,CopyBottom+2*Pad)),FVector2D(MX-24*S,HUD->CombatContentTop()-16*S));
 const float CombatScale=FMath::Clamp(FMath::Min(W/1600.f,H/900.f),.55f,2.f);
 const TArray<FBox2D> PlateReserved={ThreatPanel.Bounds,ObjectiveAlert,GoalBounds,FBox2D(FVector2D(M-125*CombatScale,H*.5f-72*CombatScale),FVector2D(M+125*CombatScale,H*.5f-39*CombatScale)),FBox2D(FVector2D(M-35*S,H*.5f-25*S),FVector2D(M+35*S,H*.5f+25*S))};
 CultHeroPlates::Draw(HUD,C,P,this,PlateSafe,PlateReserved);
 if(P->StatsVisible()||IsOver()||IsPaused()) {
  const bool Menu=IsPaused()||IsOver();
  const float PW=FMath::Min(760*S,W-32*S),Inset=24*S,Gap=8*S;
  const float TitleH=Measure->Measure(TEXT("MATCH SCOREBOARD"),CultUI::Font(30*S)).Y;
  const float HeadH=Measure->Measure(TEXT("ENTITY"),CultUI::Font(14*S)).Y,BodyH=Measure->Measure(TEXT("Ag"),CultUI::Font(13*S)).Y;
  const float RowH=FMath::Max(25*S,BodyH+5*S),HeadY=18*S+TitleH+12*S,RowsY=HeadY+HeadH+10*S,RowsBottom=RowsY+State_->Fighters.Num()*RowH;
  const FString Controls=Wrap(TEXT("TAB close | G recall | ALT + click rally | V view | LMB / RMB attack | SPACE jump | E interact"),PW-2*Inset,12);
  FString Progress,Relics;
  if(State_->Moba&&!Menu) if(auto* F=Fighter(P)) { Progress=Fit(FString::Printf(TEXT("YOUR LEVEL %d  |  XP %d / 50  |  POWER x%.2f  |  INVOKES %d"),F->Level,F->XP%50,DamageMultiplier(P),F->Invokes),PW-2*Inset,12); Relics=Fit(RelicStatus(),PW-2*Inset,11); }
  const float DetailH=Progress.IsEmpty()?0:Measure->Measure(Progress,CultUI::Font(12*S)).Y+Measure->Measure(Relics,CultUI::Font(11*S)).Y+2*Gap;
  const float CodeH=FMath::Max(24*S,Measure->Measure(TEXT("COPY CODE"),CultUI::Font(12*S)).Y+8*S),ButtonH=FMath::Max(45*S,Measure->Measure(TEXT("QUIT MATCH"),CultUI::Font(15*S)).Y+16*S);
  const float FooterH=Menu?CodeH+ButtonH+2*Gap:DetailH+Measure->Measure(Controls,CultUI::Font(12*S)).Y;
  const float PH=FMath::Min(H-24*S,FMath::Max(440*S,RowsBottom+Gap+FooterH+24*S)),X=M-PW*.5f;
  float Y=(H-PH)*.5f; if(ThreatPanel.Bounds.bIsValid) Y=FMath::Min(H-PH-12*S,FMath::Max(Y,float(ThreatPanel.Bounds.Max.Y)+8*S));
  if(Menu) HUD->DrawRect(FLinearColor(.008f,.015f,.025f,.8f),0,0,W,H);
  Panel(X,Y,PW,PH);
  Text(IsPaused()?TEXT("MATCH MENU"):IsOver()?Winner()<0?TEXT("DRAW"):Winner()==Ally?TEXT("VICTORY"):TEXT("DEFEAT"):TEXT("MATCH SCOREBOARD"),X+Inset,Y+18*S,30,IsOver()&&Winner()!=Ally?Red:Gold);
  // Result beat lives inside the existing result header, never a second panel
  // over the scoreboard or its controls. Late snapshots keep the calm title.
  if(IsOver()&&RitualBeat==CultRitual::EBeat::Result) {
   HUD->DrawRect(Gold.CopyWithNewOpacity(RitualAlpha*.8f),X+Inset,Y+18*S+TitleH+3*S,PW-2*Inset,FMath::Max(1.f,S));
   const FString Outcome=Winner()<0?TEXT("THE DEPTHS KEEP SILENCE"):Winner()==Ally?TEXT("THE RITE IS SEALED"):TEXT("THE CROWN FALLS");
   const float TitleW=Measure->Measure(Winner()<0?TEXT("DRAW"):Winner()==Ally?TEXT("VICTORY"):TEXT("DEFEAT"),CultUI::Font(30*S)).X;
   const float Room=PW-2*Inset-TitleW-24*S;
   if(Room>=140*S) {
    const FString Caption=Fit(Outcome,Room,11);const float CaptionW=Measure->Measure(Caption,CultUI::Font(11*S)).X;
    Text(Caption,X+PW-Inset-CaptionW,Y+26*S,11,Muted.CopyWithNewOpacity(RitualAlpha));
   }
  }
  if(IsPaused()) { const FString Live=TEXT("BATTLE CONTINUES"); const float Width=Measure->Measure(Live,CultUI::Font(11*S)).X; Text(Live,X+PW-Inset-Width,Y+22*S,11,Muted); }
  const bool SealResults=IsOver()&&Mode()==ECultPlayMode::Domination;
  Text(TEXT("ENTITY"),X+Inset,Y+HeadY,14,Muted); Text(TEXT("K / D / A"),X+440*S,Y+HeadY,14,Muted); Text(SealResults?TEXT("ON SEAL"):TEXT("LEVEL"),X+600*S,Y+HeadY,14,Muted);
  for(int I=0;I<State_->Fighters.Num();++I) {
   const auto& F=State_->Fighters[I]; const float Row=Y+RowsY+I*RowH;
   Text(Fit((F.Pawn.Get()==P?TEXT("YOU / "):TEXT(""))+F.Name.Replace(TEXT(" (YOU)"),TEXT("")),392*S,13),X+Inset,Row,13,F.Team==Ally?Blue:Red);
   Text(FString::Printf(TEXT("%d / %d / %d"),F.Kills,F.Deaths,F.Assists),X+440*S,Row,13,White);
   if(SealResults) {
    const int Seconds=FMath::FloorToInt(CultRitual::Banked(F.PointSeconds));
    Text(FString::Printf(TEXT("%d:%02d"),Seconds/60,Seconds%60),X+600*S,Row,13,Seconds>0?White:Muted);
   } else Text(FString::Printf(TEXT("%d%s"),F.Level,F.Respawn>0?TEXT("  REFORMING"):TEXT("")),X+600*S,Row,13,Muted);
  }
  float FooterY=Y+RowsBottom+Gap;
  State_->RoomCopyBounds=FBox2D(ForceInit);
  if(Menu) {
   if(auto* G=Cast<UCultUlhuGameInstance>(GetGameInstance())) {
    if(!G->RoomCode.IsEmpty()) {
     const float CopyW=116*S,CopyButtonX=X+PW-Inset-CopyW;
     Text(Fit(TEXT("ROOM ")+G->RoomCode,PW-2*Inset-CopyW-Gap,12),X+Inset,FooterY+4*S,12,Muted);
     State_->RoomCopyBounds=FBox2D(FVector2D(CopyButtonX,FooterY),FVector2D(CopyButtonX+CopyW,FooterY+CodeH));
     HUD->DrawRect(CultUI::Line,CopyButtonX,FooterY,CopyW,CodeH); Text(TEXT("COPY CODE"),CopyButtonX+8*S,FooterY+4*S,12,Gold);
    } else Text(Fit(TEXT("Battle continues. A bot takes over if you quit."),PW-2*Inset,12),X+Inset,FooterY+4*S,12,Muted);
   }
   State_->ResultButtons.Reset(); const float BW=(PW-2*Inset-24*S)*.5f; FooterY+=CodeH+Gap;
   for(int I=0;I<2;++I) {
    const FVector2D Min(X+Inset+I*(BW+24*S),FooterY),Max=Min+FVector2D(BW,ButtonH); State_->ResultButtons.Add(FBox2D(Min,Max));
    FVector2D Mouse; const bool Hover=CultHUDSpace::Pointer(HUD->GetOwningPlayerController(),Mouse)&&FBox2D(Min,Max).IsInside(Mouse);
    HUD->DrawRect(Hover?FLinearColor(.05f,.14f,.12f):Ink,Min.X,Min.Y,BW,ButtonH);
    HUD->DrawRect(Hover?Gold:I==0?Blue:CultUI::Line,Min.X,Min.Y,BW,1*S);
    const FString Label=IsPaused()?(I==0?TEXT("RESUME [ESC]"):TEXT("QUIT MATCH")):(I==0?(HasAuthority()?TEXT("REMATCH [ENTER]"):TEXT("HOST STARTS REMATCH")):TEXT("QUIT MATCH [ESC]"));
    Text(Fit(Label,BW-24*S,15),Min.X+12*S,Min.Y+(ButtonH-Measure->Measure(Label,CultUI::Font(15*S)).Y)*.5f,15,White);
   }
  } else {
   if(!Progress.IsEmpty()) { Text(Progress,X+Inset,FooterY,12,Blue); FooterY+=Measure->Measure(Progress,CultUI::Font(12*S)).Y+Gap; Text(Relics,X+Inset,FooterY,11,Muted); FooterY+=Measure->Measure(Relics,CultUI::Font(11*S)).Y+Gap; }
   Text(Controls,X+Inset,FooterY,12,Muted);
  }

 }
 if(!IsOver()) CultWardWarning::Draw(HUD,P,C,View.Expanded);
}
