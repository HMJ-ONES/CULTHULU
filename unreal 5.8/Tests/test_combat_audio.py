"""Run the production cue loop with a fake audio sink. No UE playback here."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

PRIVATE = Path(__file__).resolve().parents[1] / "Source/CultUlhu/Private"

STUBS = r"""
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <deque>
#include <vector>
using uint8=uint8_t;
using int16=int16_t;
constexpr int INDEX_NONE=-1;
constexpr float PI=3.14159265f;
int renders=0;
template<class T> struct TArray : std::vector<T> {
 void Add(T x){this->push_back(x);}
 void RemoveAt(int i){this->erase(this->begin()+i);}
 template<class F> void RemoveAll(F f){
  this->erase(std::remove_if(this->begin(),this->end(),f),this->end());
 }
 int Num()const{return int(this->size());}
 void SetNumUninitialized(int n){++renders;this->resize(n);}
 T* GetData(){return this->data();}
};
namespace FMath {
 int RoundToInt(float x){return std::lround(x);}
 float Max(float a,float b){return std::max(a,b);}
 float Min(float a,float b){return std::min(a,b);}
 float Clamp(float a,float b,float c){return std::clamp(a,b,c);}
 float Lerp(float a,float b,float t){return a+(b-a)*t;}
 float Sin(float a){return std::sin(a);}
 float Cos(float a){return std::cos(a);}
 float Pow(float a,float b){return std::pow(a,b);}
 float Sqrt(float a){return std::sqrt(a);}
 bool IsFinite(float a){return std::isfinite(a);}
}
struct FRandomStream {
 uint32_t state;
 FRandomStream(int seed):state(seed){}
 float FRandRange(float a,float b){
  state=state*196314165u+907633515u;
  return a+(b-a)*(state>>9)/8388608.f;
 }
};
bool IsInGameThread(){return true;}
bool IsRunningDedicatedServer(){return false;}
struct UWorld {
 UWorld& GetAudioDevice(){return *this;}
 bool IsValid(){return true;}
};
struct USoundWaveProcedural {
 int NumChannels,rate;
 bool bLooping;
 float Duration;
 void SetSampleRate(int r){rate=r;}
 void QueueAudio(const uint8* data,int bytes){
  assert(rate==22050&&NumChannels==1&&!bLooping);
  assert(std::abs(bytes/2-Duration*rate)<.01f);
  auto* pcm=reinterpret_cast<const int16*>(data);
  int peak=0;
  for(int i=0;i<bytes/2;i++)peak=std::max(peak,std::abs(pcm[i]));
  assert(peak>1000&&peak<=24000&&pcm[0]==0&&pcm[bytes/2-1]==0);
 }
};
template<class T> T* NewObject(UWorld*){static T sound;return &sound;}
struct UAudioComponent {
 UWorld* world;
 bool playing=true;
 float delay=0;
 bool IsPlaying(){return playing;}
 UWorld* GetWorld(){return world;}
 void StopDelayed(float t){delay=t;}
 void FadeOut(float t,float gain){assert(t==.01f&&gain==0);playing=false;}
};
template<class T> struct TWeakObjectPtr {
 T* ptr;
 TWeakObjectPtr(T* p):ptr(p){}
 T* Get()const{return ptr;}
};
std::deque<UAudioComponent> voices;
namespace UGameplayStatics {
 UAudioComponent* SpawnSound2D(UWorld* w,USoundWaveProcedural*,float,float,float,
                               void*,bool persist,bool destroy){
  assert(!persist&&destroy);
  voices.push_back({w});
  return &voices.back();
 }
}
"""

CHECKS = r"""
int main(){
 using Cue=ECultCombatCue;
 using Event=CultAbilityFX::EEvent;
 // Saturate with sparks, then add two signature releases and two windups.
 CultAbilityFX::FBurstBudget budget;
 for(int i=0;i<20;++i){
  assert(budget.Allows(Event::Contact,false));
  budget.Observe(Event::Contact,false);
 }
 assert(!budget.Allows(Event::Arrival,false));
 assert(!budget.Allows(Event::Block,false));
 assert(budget.Allows(Event::Shatter,false));
 for(int i=0;i<2;++i){
  assert(budget.Allows(Event::Fold,false));
  budget.Observe(Event::Fold,false);
 }
 assert(!budget.Allows(Event::NeedleTurn,false));
 for(int i=0;i<2;++i){
  assert(budget.Allows(Event::Release,true));
  budget.Observe(Event::Release,true);
 }
 assert(!budget.Allows(Event::Release,true));
 // Existing windups must count toward the reserve, independent of spawn order.
 CultAbilityFX::FBurstBudget mixed;
 for(int i=0;i<4;++i)mixed.Observe(Event::Release,true);
 for(int i=0;i<20;++i){
  assert(mixed.Allows(Event::Contact,false));
  mixed.Observe(Event::Contact,false);
 }
 assert(!mixed.Allows(Event::Nightmare,false));
 const int lifeMs[]={680,680,880,760,430,560,610,180,610,610,380,440,480,230,420};
 static_assert(sizeof(lifeMs)/sizeof(int)==int(Event::Count));
 for(int i=0;i<int(Event::Count);++i){
  Cue sound=Cue::Hit;
  float life=BurstLife(Event(i),false,0,sound);
  assert(std::abs(life-lifeMs[i]*.001f)<.00001f);
  assert((sound==Cue::Count)==(i<4||Event(i)==Event::Undertow||Event(i)==Event::Block||Event(i)==Event::Shatter));
  assert(visible(Event(i),-.01f)==life);
  assert(visible(Event(i),life/2)==life/2);
  assert(!visible(Event(i),life)&&!visible(Event(i),life+1.f));
 }
 assert(std::abs(visible(Event::Release,.2f,"pawn",.5f)-.68f)<.00001f);
 UWorld a,b;
 PlayCultCombatCue(&a,Cue::Count);
 PlayCultCombatCue(&a,Cue::Hit,NAN);
 PlayCultCombatCue(&a,Cue::Hit,0);
 assert(voices.empty());
 const int ms[]={85,160,130,130,85,240,85,220,440,690,210,320,280,95,230,320,290,260};
 static_assert(sizeof(ms)/sizeof(int)==int(Cue::Count));
 for(int pass=0;pass<2;++pass)for(int i=0;i<int(Cue::Count);++i){
  PlayCultCombatCue(&a,Cue(i));
  assert(std::abs(voices.back().delay-.05f-ms[i]*.001f)<.00003f);
  voices.back().playing=false;
 }
 assert(renders==int(Cue::Count));
 for(auto kind:{Cue::SealContest,Cue::SuddenDeath}){
  TArray<int16> bell;
  CultAudio::Render(kind,bell);
  const int delay=int(CultAudio::Rate*(kind==Cue::SealContest?.14f:.21f));
  int first=0,second=0;
  for(int i=0;i<bell.Num();++i){
   int& peak=i<delay?first:second;
   peak=std::max(peak,std::abs(bell[i]));
  }
  assert(first>5000&&second>5000&&first<24000&&second<24000);
 }
 voices.clear();
 CultAudio::Spells.clear();
 for(float gain:{.12f,.03f,.14f,.1f})PlayCultCombatCue(&a,Cue::Rift,gain);
 PlayCultCombatCue(&a,Cue::Wake,.02f);
 assert(voices.size()==4);
 PlayCultCombatCue(&b,Cue::Wake,.02f);
 PlayCultCombatCue(&a,Cue::Kill);
 PlayCultCombatCue(&a,Cue::Wake,.15f);
 assert(voices.size()==7&&!voices[1].playing&&voices[4].playing&&voices[5].playing);
 voices[0].playing=false;
 CultAudio::Spells[0].Component.ptr=nullptr;
 PlayCultCombatCue(&a,Cue::Rift,.01f);
 assert(voices.size()==8&&CultAudio::Spells.Num()==5);
}
"""


class CombatAudio(unittest.TestCase):
    def test_cues(self):
        body = "\n".join(line for ext in ("h", "cpp")
                         for line in (PRIVATE / ("CultCombatAudio." + ext)).read_text().splitlines()
                         if not line.startswith("#"))
        fx = (PRIVATE / "CultAbilityFX.cpp").read_text()
        events = (PRIVATE.parent / "Public/CultAbilityFX.h").read_text()
        enum = next(line for line in events.splitlines() if line.startswith("enum class EEvent"))
        timing = fx[fx.index("static float BurstLife"):fx.index("ACultAbilityFX* ACultAbilityFX::Spawn")]
        guard = fx[fx.index(" ECultCombatCue Cue;", fx.index("static float BurstLife")):]
        guard = guard[:guard.index("return nullptr;")]
        body += ('\n#include "CultShoggPolicy.h"\nnamespace CultAbilityFX {\n' + enum + timing
                 + "float visible(CultAbilityFX::EEvent Stage,float InitialAge,const char* Anchor=nullptr,float Charge=0){"
                 + "using namespace CultAbilityFX;" + guard + "return 0;return Lifetime-Elapsed;}")
        with tempfile.TemporaryDirectory() as folder:
            binary = Path(folder) / "audio"
            subprocess.run([os.environ.get("CXX", "c++"), "-I", PRIVATE, "-std=c++17", "-x", "c++",
                            "-", "-o", binary], input=STUBS + body + CHECKS, text=True, check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
