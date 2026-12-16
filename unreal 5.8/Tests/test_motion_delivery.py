"""Probe the production multicast handler with a controllable game clock."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

MODULE = Path(__file__).resolve().parents[1] / "Source/CultUlhu"

STUB = r"""
#include <algorithm>
#include <cassert>
#include <cmath>
#include <functional>
#include <string>
using uint8=unsigned char;
using int32=int;
#define TEXT(x) x
struct FVector4 {float x,y,z,w;};
struct FString {
 const char* s;
 FString(const char* in):s(in){}
 bool operator==(const char* other)const{return std::string(s)==other;}
 static FString Printf(const char*,const char*,int){return "melee";}
};
namespace FMath {
 bool IsFinite(float v){return std::isfinite(v);}
 float Max(float a,float b){return std::max(a,b);}
 int Clamp(int v,int lo,int hi){return std::clamp(v,lo,hi);}
}
struct FTimerHandle {};
struct FTimerDelegate {
 std::function<void()> callback;
 template<class T> static FTimerDelegate CreateWeakLambda(T*,std::function<void()> f){return {f};}
 void ExecuteIfBound(){if(callback)callback();}
};
struct Clock {
 float now=1;
 float GetTimeSeconds()const{return now;}
 const Clock* GetGameState()const{return this;}
 float GetServerWorldTimeSeconds()const{return now;}
 FTimerDelegate pending;
 void SetTimer(FTimerHandle&,FTimerDelegate d,float,bool){pending=d;}
};
int cues=0,bursts=0,kicks=0,sounds=0;
namespace ACultCharacterModel {void Cue(void*,FString,float,float){++cues;}}
namespace CultAbilityFX {void CastCue(void*,FString,uint8,float,float){++bursts;}}
enum class ECultCombatCue {GateCannon};
void PlayCultCombatCue(Clock*,ECultCombatCue,float){++sounds;}
"""
PAWN = r"""
struct ACultUlhuPlayerPawn {
 Clock world;
 bool server=false,dead=false,dash=false,stun=false;
 FString CharacterId_="yog_sothoth";
 CultAttackMotion::FPlayback AttackPlayback_,HeldAttack_;
 Clock* GetWorld(){return &world;}
 Clock& GetWorldTimerManager(){return world;}
 bool HasAuthority(){return server;}
 bool MatchDead(){return dead;}
 bool IsDashing()const{return dash;}
 bool IsIncapacitated()const{return dead||stun;}
 bool IsLocallyControlled(){return true;}
 void AddCameraKick(float){++kicks;}
 CultAttackMotion::FFrame AttackFrame(){return {};}
 void MulticastAttackMotion_Implementation(uint8,uint8,float,float,float);
};
"""
FX = r"""
struct ACultAbilityFX {
 struct Base {static void Tick(float){}};
 using Super=Base;
 struct Weak {ACultUlhuPlayerPawn* pawn;auto* Get(){return pawn;}} Follow;
 bool bMuzzleCharge=true,destroyed=false;
 float Age=.20f,Windup=.21f,Life=.59f;
 int draws=0;
 void Destroy(){destroyed=true;}
 void Draw(){++draws;}
 void Tick(float);
};
"""
CHECK = r"""
int main(){
 using M=CultAttackMotion::EMove;
 ACultUlhuPlayerPawn p;
 auto deliver=[&](M move,float age,float duration=.65f){
  p.MulticastAttackMotion_Implementation(uint8(move),0,.21f,duration,p.world.now-age);
 };
 deliver(M::Melee,.8f);
 deliver(M::Primary,1.f);
 assert(!cues&&!bursts&&!sounds&&!kicks);
 for(M lift:{M::RockLift,M::WaveHold,M::MinionLift}){
  for(M drop:{M::Lower,M::WaveThrow,M::MinionThrow,M::RockThrow,M::None}){
   deliver(lift,1.f);
   deliver(M::Melee,1.f);
   assert(p.HeldAttack_.Move==lift&&p.AttackPlayback_.Move==lift);
   deliver(drop,1.f);
   assert(p.HeldAttack_.Move==M::None&&p.AttackPlayback_.Move==M::None);
  }
 }
 assert(!cues&&!bursts);
 p.dead=true;deliver(M::RockLift,.01f);p.dead=false;
 assert(p.HeldAttack_.Move==M::None);
 deliver(M::Primary,.46f,.874f);
 assert(cues==1&&bursts==1&&!sounds&&!kicks);
 assert(std::abs(p.AttackPlayback_.Began-.54f)<.0001f);
 deliver(M::Primary,.25f);
 assert(sounds==1&&kicks==1);
 for(int i=0;i<6;++i){
  deliver(M::Primary,.02f);
  p.dash=i==0;p.stun=i==1;p.dead=i==2;
  if(i==3)deliver(M::Q,.02f);
  p.world.now+=i==4?.4f:.19f;
  p.world.pending.ExecuteIfBound();
  p.dash=p.stun=p.dead=false;
  assert(kicks==(i==5?2:1)&&sounds==kicks);
 }
 for(int i=0;i<5;++i){
  ACultAbilityFX fx{{&p}};
  p.dash=i==0||i==2||i==3;p.stun=i==1;
  if(i==2)fx.Age=fx.Windup;
  if(i==3)fx.bMuzzleCharge=false;
  fx.Tick(.033f);
  assert(fx.destroyed==(i<2)&&fx.draws==(i>=2));
 }
 p.server=true;deliver(M::Melee,2.f);
 assert(p.AttackPlayback_.Began==p.world.now);
}
"""


class MotionDelivery(unittest.TestCase):
    def test_late_actions(self):
        header = (MODULE / "Public/CultAttackMotion.h").read_text()
        types = header[header.index("namespace CultAttackMotion"):]
        source = (MODULE / "Private/CultCharacterMotionNetwork.cpp").read_text()
        body = source[source.index("void ACultUlhuPlayerPawn::MulticastAttackMotion_Implementation"):
                      source.index("void ACultUlhuPlayerPawn::EmitAbilityBurst")]
        fx = (MODULE / "Private/CultAbilityFX.cpp").read_text()
        tick = fx[fx.index("void ACultAbilityFX::Tick"):fx.index("void ACultAbilityFX::Draw")]
        with tempfile.TemporaryDirectory() as folder:
            binary = Path(folder) / "motion"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-x", "c++",
                            "-", "-o", binary], input=STUB + types + PAWN + body + FX + tick + CHECK,
                           text=True, check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
