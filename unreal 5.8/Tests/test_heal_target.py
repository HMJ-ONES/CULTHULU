"""Exercise the shared first-hit heal resolver using deterministic capsule and cover queries."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

PRIVATE = Path(__file__).resolve().parents[1] / "Source/CultUlhu/Private"
STUB = r"""
#include <cassert>
#include <cmath>
struct FVector {
 float x;
 static float Dist2D(FVector a,FVector b){return std::abs(a.x-b.x);}
};
struct UCapsuleComponent {
 float nearest=0;
 void GetClosestPointOnCollision(FVector,FVector& point){point.x=nearest;}
};
struct AActor {
 float hp=50;
 bool ally=true;
 FVector location{0};
 UCapsuleComponent* cap=nullptr;
 FVector GetActorLocation(){return location;}
 template<class T> T* FindComponentByClass(){return cap;}
};
bool IsValid(AActor* a){return a!=nullptr;}
float ActorHp(AActor* a){return a->hp;}
struct ACultUlhuPlayerPawn:AActor {
 bool CanHealActor(AActor* a){return a->ally&&a->hp>0;}
 int GetWorld(){return 1;}
 AActor* HealingPatient(AActor*,float,bool&);
};
namespace ACultSkillAttack {
 bool clear=true;
 int traces=0;
 bool Clear(int,FVector a,FVector b,AActor* source,AActor* target){
  assert(a.x==source->location.x&&b.x==target->location.x);
  ++traces;
  return clear;
 }
}
"""
CHECKS = r"""
int main(){
 ACultUlhuPlayerPawn healer;
 AActor ally,second,enemy,ground;
 enemy.ally=false;
 ground.hp=0;
 bool blocked=true;
 auto pick=[&](AActor* a){return healer.HealingPatient(a,100,blocked);};
 assert(pick(nullptr)==&healer&&!blocked);
 assert(pick(&ground)==&healer&&!blocked);
 assert(!pick(&enemy)&&!blocked);
 assert(!ACultSkillAttack::traces);
 ally.location.x=second.location.x=140;
 UCapsuleComponent cap{100};
 ally.cap=second.cap=&cap;
 assert(pick(&ally)==&ally&&!blocked);
 assert(pick(&second)==&second&&!blocked);
 cap.nearest=100.01f;
 assert(!pick(&ally)&&blocked);
 assert(ACultSkillAttack::traces==2);
 cap.nearest=80;
 ACultSkillAttack::clear=false;
 assert(!pick(&ally)&&blocked);
 assert(pick(nullptr)==&healer&&!blocked);
 assert(healer.hp==50&&ally.hp==50&&second.hp==50);
 healer.hp=0;
 assert(!pick(nullptr)&&!blocked);
}
"""


class HealTarget(unittest.TestCase):
    def test_first_hit(self):
        source = (PRIVATE / "CultKitRuntime.cpp").read_text()
        body = source[source.index("AActor* ACultUlhuPlayerPawn::HealingPatient"):
                      source.index("bool FCultKitRuntime::CastHeal")]
        with tempfile.TemporaryDirectory() as folder:
            binary = Path(folder) / "heal"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-x", "c++",
                            "-", "-o", binary], input=STUB + body + CHECKS, text=True, check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
