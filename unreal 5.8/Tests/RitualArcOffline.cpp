#include "../Source/CultUlhu/Private/CultRitualArc.h"
#include <cassert>
#include <iostream>
using namespace CultRitual;
int main() {
 int Checks=0;
 auto Check=[&](bool Pass) {if(!Pass) std::cerr<<"Failed check "<<Checks+1<<'\n';assert(Pass);++Checks;};
 float Warm=5,Elapsed=0,Notice=6;
 AdvanceGuest(.25f,false,false,Warm,Elapsed,Notice);
 Check(Warm==5&&Elapsed==0&&Notice==6);
 for(int i=0;i<19;++i) AdvanceGuest(.25f,true,false,Warm,Elapsed,Notice);
 Check(Warm==.25f&&Elapsed==0&&Notice==1.25f);
 AdvanceGuest(.5f,true,false,Warm,Elapsed,Notice);
 Check(Warm==0&&Elapsed==0&&Notice==.75f);
 AdvanceGuest(.25f,true,false,Warm,Elapsed,Notice);
 Check(Elapsed==.25f&&Notice==.5f);
 AdvanceGuest(1,true,true,Warm,Elapsed,Notice);
 Check(Elapsed==.25f&&Notice==0);
 for(int i=0;i<400;++i) {
  const float below=std::nextafter(float(i+1),0.f);
  Check(Banked(below)==i&&Banked(float(i+1))==i+1);
  Check(FractionalLead(below,float(i))==1);
  Check(FractionalLead(float(i),below)==-1);
  Check(FractionalLead(float(i),float(i))==0);
  Check(FractionalLead(float(i+1),below)==0);
 }
 FArc Audio;
 FTruth Seal{true,true,false,false,false,30,0};
 int Pressure=0,Sudden=0;
 auto Draw=[&](double Now) {
  const auto Prior=Audio.Beat(Now);
  Audio.Observe(Seal,Now);
  const auto Beat=Audio.Beat(Now);
  if(Beat!=Prior&&Beat==EBeat::Contested) ++Pressure;
  if(Beat!=Prior&&Beat==EBeat::SuddenDeath) ++Sudden;
 };
 Draw(0); Seal.Contested=true;
 for(int Frame=1;Frame<100;++Frame) { Draw(Frame*.02);Draw(Frame*.02); }
 Check(Pressure==1&&Sudden==0);
 Seal.Overtime=true;Draw(2);Draw(2);Draw(3);
 Check(Pressure==1&&Sudden==1);
 Audio.Reset();Draw(4);Draw(5);
 Check(Pressure==1&&Sudden==1);
 const FTruth Fresh{true,true,false,false,false,0,5};
 FTruth Active{true,true,false,false,false,10,0};
 // Identical authority and guest truth must produce identical local beats.
 FArc Host,Guest;
 auto Both=[&](FTruth T,double Now,EBeat Expected) {
  Host.Observe(T,Now);Guest.Observe(T,Now);
  Check(Host.Beat(Now)==Expected);Check(Host.Beat(Now)==Guest.Beat(Now));
 };
 Both(Fresh,0,EBeat::Intro);
 Both(Fresh,.2,EBeat::Intro);Check(Host.Opacity(.2)==1);
 Both(Fresh,2.9,EBeat::None); // steady warmup never restarts intro
 Both(Active,5,EBeat::None);
 Active.Contested=true;
 Both(Active,5.1,EBeat::None);Both(Active,5.74,EBeat::None);
 Both(Active,5.76,EBeat::Contested);
 Active.Overtime=true;
 Both(Active,5.8,EBeat::SuddenDeath); // overtime preempts pressure
 Active.Over=true;
 Both(Active,5.9,EBeat::Result); // result preempts all
 for(int I=0;I<100;++I) Both(Active,6.01+I*.1,I<27?EBeat::Result:EBeat::None);
 Both(Fresh,16,EBeat::Intro); // same owner's rematch reset
 FTruth Other=Fresh;Other.Domination=false;
 Both(Other,16.1,EBeat::None);Both(Fresh,16.2,EBeat::Intro);
 // First/join/reconnect snapshots do not replay expired transitions.
 for(int Mask=0;Mask<8;++Mask) {
  FArc Late;FTruth T{true,true,bool(Mask&1),bool(Mask&2),bool(Mask&4),320,0};
  Late.Observe(T,100);Check(Late.Beat(100.2)==EBeat::None);
  Late.Observe(T,101);Check(Late.Beat(101)==EBeat::None);
  Late.Observe(T,105);Check(Late.Beat(105)==EBeat::None); // missed draws
  T.Ready=false;Late.Observe(T,105.1);T.Ready=true;Late.Observe(T,105.2);
  Check(Late.Beat(105.2)==EBeat::None); // stale receive/reconnect
 }
 FArc Calm;FTruth WarmLate=Fresh;WarmLate.Warmup=1;
 Calm.Observe(WarmLate,0);Check(Calm.Beat(.2)==EBeat::None);
 FTruth T{true,true,false,false,false,100,0};Calm.Observe(T,.1);
 Check(Calm.Beat(.2)==EBeat::Intro); // actual warmup-to-start edge, not replay
 Calm.Reset();Calm.Observe(T,.2);
 // Repeated short contest flips never produce pressure stingers.
 for(int I=0;I<100;++I) {
  T.Contested=I%2==0;Calm.Observe(T,1+I*.1);
  Check(Calm.Beat(1+I*.1)==EBeat::None);
 }
 T.Contested=true;Calm.Observe(T,11.1);Calm.Observe(T,11.8);
 Check(Calm.Beat(11.8)==EBeat::Contested);
 T.Contested=false;Calm.Observe(T,11.9);Check(Calm.Beat(11.9)==EBeat::None);
 T.Contested=true;Calm.Observe(T,12);Calm.Observe(T,12.8);
 Check(Calm.Beat(12.8)==EBeat::None); // cooldown
 // Continuous truth doesn't retrigger when cooldown expires.
 for(int I=0;I<150;++I) {Calm.Observe(T,13+I*.1);Check(Calm.Beat(13+I*.1)==EBeat::None);}
 T.Contested=false;Calm.Observe(T,28);T.Contested=true;
 Calm.Observe(T,28.1);Calm.Observe(T,28.8);Check(Calm.Beat(28.8)==EBeat::Contested);
 // Expiration is checked against local time even without an Observe call.
 Check(Calm.Beat(40)==EBeat::None);Check(Calm.Opacity(40)==0);
 std::cout<<"{\"passed\":true,\"checks\":"<<Checks<<"}";
}
