#include "CultCombatAudio.h"
#include "Engine/World.h"
#include "AudioDevice.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"
#include "Kismet/GameplayStatics.h"

namespace CultAudio
{
constexpr int Rate=22050;

// Inharmonic bronze rim over a low fundamental. The second strike falls
// during a contest and rises a fifth for sudden death.
static float Bell(float T,float Duration,float Frequency) {
 if(T<=0.f||T>=Duration) return 0.f;
 const float Tail=1.f-T/Duration;
 const float Phase=2.f*PI*Frequency*T;
 return FMath::Min(T/.006f,1.f)*Tail*Tail*
  (.46f*FMath::Sin(Phase)+.22f*FMath::Sin(Phase*2.03f)+.15f*Tail*FMath::Sin(Phase*3.86f));
}

// Only PCM is shared. Each procedural wave consumes its own queue.
static void Render(ECultCombatCue Kind,TArray<int16>& Samples)
{
 if(Kind==ECultCombatCue::SealContest||Kind==ECultCombatCue::SuddenDeath) {
  const bool Final=Kind==ECultCombatCue::SuddenDeath;
  const float Duration=Final?.69f:.44f,Delay=Final?.21f:.14f;
  Samples.SetNumUninitialized(FMath::RoundToInt(Duration*Rate));
  for(int I=0;I<Samples.Num();++I) {
   const float T=float(I)/Rate;
   const float Sound=Bell(T,Delay*1.5f,Final?146.f:196.f)+Bell(T-Delay,Duration-Delay,Final?219.f:147.f);
   Samples[I]=int16(Sound*24000);
  }
  return;
 }
 const bool Whoosh=Kind==ECultCombatCue::Dash||Kind==ECultCombatCue::Evade;
 const bool Shatter=Kind==ECultCombatCue::Shatter;
 const bool Barrier=Kind==ECultCombatCue::Barrier;
 const bool Cannon=Kind==ECultCombatCue::GateCannon;
 const bool Rift=Kind==ECultCombatCue::Rift;
 const bool Nightmare=Kind==ECultCombatCue::Nightmare;
 const bool Renewal=Kind==ECultCombatCue::Renewal;
 const bool Turn=Kind==ECultCombatCue::NeedleTurn;
 const bool Remedy=Kind==ECultCombatCue::Remedy;
 const bool Brine=Kind==ECultCombatCue::Brine;
 const bool Wake=Kind==ECultCombatCue::Wake;
 const bool Brood=Kind==ECultCombatCue::BroodSurge;
 const float Duration=Shatter?.22f:Brood?.26f:Wake?.29f:Brine?.32f:Remedy?.23f:Turn?.095f:Renewal?.28f:Nightmare?.32f:Rift?.21f:Cannon?.24f:Whoosh?.13f:Kind==ECultCombatCue::Kill?.16f:.085f;
 const int Count=FMath::RoundToInt(Duration*Rate);
 Samples.SetNumUninitialized(Count);
 FRandomStream Noise(9247); float Phase=0,Filtered=0;
 for(int I=0;I<Count;++I) {
  const float T=float(I)/Rate,Progress=T/Duration;
  const float Envelope=FMath::Min(1.f,T/.003f)*FMath::Pow(1.f-Progress,2.f);
  Filtered=FMath::Lerp(Filtered,Noise.FRandRange(-1.f,1.f),Whoosh?.35f:.12f);
  const float Pitch=Shatter?FMath::Lerp(320.f,72.f,FMath::Sqrt(Progress)):Brood?FMath::Lerp(124.f,53.f,Progress):
   Wake?FMath::Lerp(210.f,72.f,FMath::Sqrt(Progress)):
   Brine?FMath::Lerp(165.f,294.f,FMath::Sqrt(Progress)):
   Remedy?330.f+180.f*FMath::Sin(.5f*PI*Progress):
   Turn?FMath::Lerp(1480.f,620.f,Progress):
   Renewal?FMath::Lerp(230.f,460.f,Progress):Nightmare?88.f+48.f*FMath::Sin(Progress*PI):Rift?FMath::Lerp(510.f,86.f,FMath::Sqrt(Progress)):Barrier?320.f:Cannon?FMath::Lerp(135.f,47.f,FMath::Sqrt(Progress)):Whoosh?FMath::Lerp(700.f,230.f,Progress):Kind==ECultCombatCue::Kill?660.f:Kind==ECultCombatCue::Hurt?85.f:FMath::Lerp(180.f,65.f,Progress);
  Phase+=2*PI*Pitch/Rate;
  const float Tone=FMath::Sin(Phase);
  const float Value=Shatter?Tone*.35f+FMath::Sin(Phase*2.71f)*.23f+Filtered*.41f:
   Brood?Tone*.42f+Filtered*(.26f+.28f*FMath::Cos(Progress*6*PI)):
   Wake?Tone*.43f+Filtered*(.24f+.32f*Progress)+FMath::Sin(Phase*1.5f)*.2f:
   Brine?Tone*.36f+FMath::Sin(Phase*1.33f)*.26f+Filtered*.27f:
   Remedy?Tone*.32f+FMath::Sin(Phase*2.01f)*.22f+Filtered*.38f:
   Turn?Tone*.38f+FMath::Sin(Phase*2.28f)*.24f+Filtered*.26f:
   Renewal?Tone*.44f+FMath::Sin(Phase*1.5f)*.29f+Filtered*.13f:
   Nightmare?Tone*.49f+FMath::Sin(Phase*1.057f)*.31f+Filtered*.18f:
   Rift?Tone*.43f+FMath::Sin(Phase*1.49f)*.33f+Filtered*.16f:
   Barrier?Tone*.32f+FMath::Sin(Phase*2.71f)*.27f+Filtered*.12f:
   Cannon?Tone*.68f+FMath::Sin(Phase*2.08f)*.12f+Filtered*.40f*(1.f-Progress):
   Whoosh?Filtered*.8f:Kind==ECultCombatCue::Kill?(Tone*.35f+FMath::Sin(Phase*1.5f)*.22f):Tone*.65f+Filtered*.25f;
  Samples[I]=int16(FMath::Clamp(Value*Envelope,-1.f,1.f)*24000);
 }
}

struct FSpellVoice
{
 TWeakObjectPtr<UAudioComponent> Component;
 float Gain;
};

// Game thread only. Keep the nearest casts in each PIE world independently.
static TArray<FSpellVoice> Spells;
static bool ReserveSpell(UWorld* World,float Gain)
{
 constexpr int Limit=4;
 Spells.RemoveAll([](const FSpellVoice& Entry){
  auto* Voice=Entry.Component.Get();
  return !Voice||!Voice->IsPlaying();
 });
 int Active=0,Quietest=INDEX_NONE;
 for(int I=0;I<Spells.Num();++I) {
  if(Spells[I].Component.Get()->GetWorld()!=World) continue;
  ++Active;
  if(Quietest==INDEX_NONE||Spells[I].Gain<Spells[Quietest].Gain) Quietest=I;
 }
 if(Active<Limit) return true;
 if(Gain<=Spells[Quietest].Gain) return false;
 Spells[Quietest].Component.Get()->FadeOut(.01f,0.f);
 Spells.RemoveAt(Quietest);
 return true;
}
}

void PlayCultCombatCue(UWorld* World,ECultCombatCue Kind,float Volume)
{
 if(!IsInGameThread()||!World||IsRunningDedicatedServer()||!FMath::IsFinite(Volume)||
    Volume<=0.f||Kind>=ECultCombatCue::Count||!World->GetAudioDevice().IsValid()) return;
 const bool Spell=Kind>=ECultCombatCue::Rift;
 if(Spell&&!CultAudio::ReserveSpell(World,Volume)) return;

 static TArray<int16> Bank[static_cast<int>(ECultCombatCue::Count)];
 auto& Samples=Bank[static_cast<int>(Kind)];
 if(Samples.Num()==0) CultAudio::Render(Kind,Samples);
 auto* Sound=NewObject<USoundWaveProcedural>(World);
 Sound->SetSampleRate(CultAudio::Rate);
 Sound->NumChannels=1;
 Sound->Duration=float(Samples.Num())/CultAudio::Rate;
 Sound->bLooping=false;
 Sound->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()),Samples.Num()*sizeof(int16));
 if(auto* Voice=UGameplayStatics::SpawnSound2D(World,Sound,Volume,1.f,0.f,nullptr,false,true)) {
  // Queue exhaustion alone can leave a procedural source waiting for more PCM.
  Voice->StopDelayed(Sound->Duration+.05f);
  if(Spell) CultAudio::Spells.Add(CultAudio::FSpellVoice{Voice,Volume});
 }
}
