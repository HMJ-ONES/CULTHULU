#include "../Source/CultUlhu/Private/CultPracticeTrial.h"
#include <cassert>
#include <iostream>
using namespace CultPracticeTrial;
int main() {
 int Checks=0;
 auto Check=[&](bool P) {if(!P)std::cerr<<"check "<<Checks+1<<'\n';assert(P);++Checks;};
 auto Valid=[](int Team) {FInput I;I.Domination=I.Standalone=I.OfflineChoice=I.OnGround=true;I.Team=Team;I.X=Team?23000.f:-23000.f;return I;};
 for(int Team:{0,1}) for(auto Route:{ERoute::Low,ERoute::High,ERoute::Crypt}) {
  auto I=Valid(Team);FDrill D;double T=0;
  auto Tick=[&](int Count) {for(int N=0;N<Count;++N) {T+=.1;D.Observe(I,T,false);}};
  D.Observe(I,T,false);Tick(5);Check(D.Step()==EStep::Offer);
  D.Observe(I,T,true);Check(D.Step()==EStep::Approach);
  // Clock alone cannot choose a route. Airborne and enemy-side paths fail.
  Tick(10);Check(D.Step()==EStep::Approach);
  I.Route=Route;I.X=Team?-9000.f:9000.f;Tick(10);Check(D.Step()==EStep::Approach);
  I.X=-I.X;I.OnGround=false;Tick(10);Check(D.Step()==EStep::Approach);
  I.OnGround=true;Tick(6);Check(D.Step()==EStep::Influence);Check(D.Route()==Route);
  // Authoritative InsideCapture rejects high air, overlooks and catacombs.
  I.X=I.Y=0;I.Z=6000;I.Inside=false;I.Holder=Team;Tick(20);Check(D.Step()==EStep::Influence);
  I.Z=-5000;Tick(20);Check(D.Step()==EStep::Influence);
  // Entering the valid floor with no allied hold or contest is not success.
  I.Z=0;I.Inside=true;I.Holder=1-Team;Tick(20);Check(D.Step()==EStep::Influence);
  I.Contested=true;I.Blocked=true;Tick(20);Check(D.Step()==EStep::Influence);
  I.Blocked=false;Tick(10);Check(D.Step()==EStep::Regroup);
  Tick(10);Check(D.Step()==EStep::Regroup); // never regroup while on seal
  I.Inside=false;I.X=Team?-9000.f:9000.f;I.Y=5000;Tick(10);Check(D.Step()==EStep::Regroup);
  I.X=-I.X;I.Z=900;Tick(10);Check(D.Step()==EStep::Regroup);
  I.Z=0;I.OnGround=false;Tick(10);Check(D.Step()==EStep::Regroup);
  I.OnGround=true;Tick(10);Check(D.Step()==EStep::Complete);
  Tick(70);Check(!D.Visible());Check(D.Step()==EStep::Complete);
  D.Observe(I,T,true);Check(D.Step()==EStep::Approach); // explicit retry only
  D.Observe(I,T+.1,true);Check(D.Step()==EStep::Dismissed);
  Tick(10);D.Observe(I,T,true);Check(D.Step()==EStep::Dismissed);
  I.Warmup=5;D.Observe(I,T+.1,false);Check(D.Step()==EStep::Offer);
 }
 // All combinations of online mode, non-offline choice and disabled setting.
 for(int Mask=0;Mask<16;++Mask) {
  auto I=Valid(0);I.Domination=bool(Mask&1);I.Standalone=bool(Mask&2);
  I.OfflineChoice=bool(Mask&4);I.Enabled=bool(Mask&8);
  FDrill D;D.Observe(I,0,true);
  Check(D.Active()==(Mask==15));
 }
 auto I=Valid(0);FDrill D;D.Observe(I,0,true);
 for(int N=1;N<920;++N) D.Observe(I,N*.1,false);
 Check(D.Step()==EStep::Failed); // time can fail, never grant progress
 D.Observe(I,92,true);I.Alive=false;D.Observe(I,92.1,false);Check(D.Step()==EStep::Failed);
 I.Alive=true;D.Observe(I,92.2,true);D.Observe(I,100,false);Check(D.Step()==EStep::Failed);
 D.Observe(I,100.1,true);I.Enabled=false;D.Observe(I,100.2,false);Check(!D.Active());
 I.Enabled=true;D.Observe(I,100.3,false);Check(D.Step()==EStep::Offer);
 D.Observe(I,100.4,true);I.Over=true;D.Observe(I,100.5,false);Check(D.Step()==EStep::Dismissed);
 std::cout<<"{\"passed\":true,\"checks\":"<<Checks<<",\"mirror_route_runs\":6}";
}
