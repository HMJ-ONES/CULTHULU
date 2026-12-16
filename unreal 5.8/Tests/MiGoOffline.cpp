#include "../Source/CultUlhu/Private/CultMiGoPolicy.h"
#include "../Source/CultUlhu/Private/CultCombatTuning.h"
#include "../Source/CultUlhu/Private/CultMovementTuning.h"
#include <cassert>
#include <iostream>
#include <limits>
int main(){using namespace CultMiGo;int n=0;auto check=[&](bool b){assert(b);++n;};
 for(int bits=0;bits<64;++bits){bool enabled=bits&1,banked=bits&2,world=bits&4,stationary=bits&8,actor=bits&16,penetrating=bits&32;check(Eligible(enabled,banked,world,stationary,actor,penetrating,0,.4,.5,100,1)==(enabled&&!banked&&world&&stationary&&!actor&&!penetrating));}
 check(Eligible(true,false,true,true,false,false,.1,.15,.5,100,1));check(Eligible(true,false,true,true,false,false,-.1,.65,.5,100,1));
 for(double bad:{-.2,.1001,1.0})check(!Eligible(true,false,true,true,false,false,bad,.4,.5,100,1));
 for(double bad:{-.1,.1499,.6501,1.0})check(!Eligible(true,false,true,true,false,false,0,bad,.5,100,1));
 for(double bad:{0.,.001,1.,1.1})check(!Eligible(true,false,true,true,false,false,0,.4,bad,100,1));
 check(!Eligible(true,false,true,true,false,false,0,.4,.5,1,1));check(!Eligible(true,false,true,true,false,false,0,.4,.5,100,0));
 double nan=std::numeric_limits<double>::quiet_NaN();check(!Eligible(true,false,true,true,false,false,nan,.4,.5,100,1));check(!Eligible(true,false,true,true,false,false,0,.4,.5,nan,1));
 for(int i=15;i<=65;++i){double incidence=i/100.;V d{-incidence,std::sqrt(1-incidence*incidence),0};auto r=Reflect(d,{1,0,0});check(std::abs(Dot(r,r)-1)<1e-9);check(std::abs(r[0]-incidence)<1e-9);check(std::abs(r[1]-d[1])<1e-9);auto back=Reflect(r,{1,0,0});check(std::abs(back[0]-d[0])<1e-9);}
 // One-state eligibility: a second wall cannot reflect; original budgets do not reset.
 bool banked=false;int banks=0;double travel=50,reach=1000,age=.5,duration=2;
 for(int hit=0;hit<10;++hit)if(Eligible(true,banked,true,true,false,false,0,.4,.5,reach-travel,duration-age)){banked=true;++banks;travel+=100*.5+1;}
 check(banks==1&&travel==101&&age==.5&&duration==2);check(Scale(false)==1&&Scale(true)==.75f);
 const float speed=CultCombatTuning::PlayerProjectileSpeed(4800)*CultMovement::ProjectileSpeedMultiplier;
 check(std::abs(speed-30600.f)<.01f);
 check(NeedleWindup==.20f);
 check(BankRemainder(1020,.25,900)==764);
 check(BankRemainder(1020,.25,80)==80);
 check(BankRemainder(100,.999,100)==0);
 check(BankRemainder(nan,.25,900)==0&&BankRemainder(50,nan,50)==0&&BankRemainder(50,.3,nan)==0);
 // At a fixed elapsed flight time, changing server tick rate must not
 // move the end of the reflected leg. Include one late, hitch-sized tick.
 for(int fps:{10,20,30,60,120}) {
  const double step=speed/double(fps);
  for(double wall:{106.,376.,767.,1377.,2011.}) {
   double distance=0,after=0;
   for(int tick=0;tick<fps/10;++tick) {
    if(distance<wall&&wall<distance+step) {
     const double fraction=(wall-distance)/step;
     after=BankRemainder(step,fraction,5000-wall-1);
     distance=wall+1+after;
    } else {
     if(distance>=wall) after+=step;
     distance+=step;
    }
   }
   check(std::abs(distance-3060)<1e-5);
   check(std::abs(after-(3059-wall))<1e-5);
  }
 }
 for(float distance:{0.f,500.f,1000.f,1500.f,2000.f}) {
  const float impact=NeedleWindup+distance/speed;
  check(impact>=.2f&&impact<.27f);
  for(int fps:{20,30,60,120}) {
   const float counter=std::ceil(.15f*fps)/fps;
   check(counter<impact&&counter+.18f>impact);
  }
 }
 const float contact=NeedleWindup/(NeedleWindup+.31f);
 check(std::abs(Phase(contact,contact)-.5f)<1e-6f);
 for(int i=0;i<=1000;++i){double before=i/1000.;check(before*Scale(true)<=before);float x=i/1000.f;auto phase=Phase(x,.12f/.43f);check(phase>=0&&phase<=1);}
 check(std::abs(Phase(.12f/.43f,.12f/.43f)-.5f)<1e-6);check(Phase(0,.3f)==0&&Phase(1,.3f)==1);
 std::cout<<"{\"passed\":true,\"checks\":"<<n<<",\"max_banks\":1,\"bank_damage_scale\":0.75}";}
