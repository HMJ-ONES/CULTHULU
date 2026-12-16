"""Probe the production capture bounds, occupancy loop and result-only network field."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

MODULE = Path(__file__).resolve().parents[1] / "Source/CultUlhu"

STUB = r"""
#include <array>
#include <cmath>
#include <cassert>
#include <vector>
namespace FMath {double Abs(double x){return std::abs(x);}}
struct FVector2D {double X,Y;FVector2D(double x,double y):X(x),Y(y){}};
struct FVector {
 double X,Y,Z;
 FVector(double x=0,double y=0,double z=0):X(x),Y(y),Z(z){}
 FVector operator-(FVector b)const{return {X-b.X,Y-b.Y,Z-b.Z};}
};
struct Hero {
 bool alive=true;
 FVector feet;
 float GetHealth()const{return alive?1:0;}
 FVector FeetLocation()const{return feet;}
};
struct Handle {
 Hero* ptr=nullptr;
 bool IsValid()const{return ptr;}
 Hero* operator->()const{return ptr;}
};
struct Fighter {Handle Pawn; int Team=0; float Respawn=0,PointSeconds=0;};
enum class ECultPlayMode {Domination,Dotgoo};
struct State {
 std::array<Fighter,5> Fighters{};
 ECultPlayMode Mode=ECultPlayMode::Domination;
 bool Over=false;
};
struct Archive {
 std::vector<float> data;
 void operator<<(float value){data.push_back(value);}
};
"""
MAIN = r"""
int main(){
 using Position=ESealPosition;
 assert(SealPosition({0,0,-1800})==Position::Below);
 assert(SealPosition({0,0,150})==Position::Above);
 assert(SealPosition({0,2250,4000})==Position::Below);
 assert(SealPosition({0,2250,4400})==Position::Above);
 assert(SealPosition({0,2250,4200})==Position::Altar);
 assert(SealPosition({5201,0,0})==Position::Outside);
 for(int x:{-5201,-5200,-4700,0,4700,5200,5201})
 for(int y:{-3701,-3700,0,1000,2250,3500,3700,3701})
 for(int z:{-1800,-150,-149,0,149,150,4050,4051,4200,4349,4350,4900}){
  FVector feet(x,y,z);
  const auto pos=SealPosition(feet);
  assert((pos==Position::Floor||pos==Position::Altar)==InsideCapture(feet));
 }
 State s;
 Hero player,bot,dead,waiting;
 dead.alive=false;
 s.Fighters[0].Pawn.ptr=&player;
 s.Fighters[1]={{&bot},1};
 s.Fighters[2].Pawn.ptr=&dead;
 s.Fighters[3]={{&waiting},1,3.f};
 player.feet={5200,3700,0};
 bot.feet={4700,3500,4200};
 assert((sample(&s,1)==std::array<int,2>{1,1}));
 player.feet={0,0,-1200};
 assert((sample(&s,.5f)==std::array<int,2>{0,1}));
 player.feet={0,0,150};
 bot.feet={4701,2250,4200};
 assert((sample(&s,1)==std::array<int,2>{0,0}));
 player.feet={-5200,-3700,0};
 bot.feet={0,2250,4350};
 assert((sample(&s,.25f)==std::array<int,2>{1,0}));
 Archive out;
 snapshot(s,out);
 assert(out.data.empty());
 s.Over=true;
 s.Mode=ECultPlayMode::Dotgoo;
 snapshot(s,out);
 assert(out.data.empty());
 s.Mode=ECultPlayMode::Domination;
 snapshot(s,out);
 assert((out.data==std::vector<float>{1.25f,1.5f,0,0,0}));
}
"""


class SealPresence(unittest.TestCase):
    def test_occupancy(self):
        header = (MODULE / "Public/CultMatchDirector.h").read_text()
        bounds = header[header.index(" static FVector2D CaptureHalfExtent"):
                        header.index(" const TArray<FCultMatchFighter>& Fighters")]
        director = (MODULE / "Private/CultMatchDirector.cpp").read_text()
        count = director[director.index("  int Counts[2]"):director.index("  const int PreviousHolder")]
        network = (MODULE / "Private/CultMatchNetwork.cpp").read_text()
        send = network[network.index("  if(S.Over&&S.Mode=="):network.index("  N=S.Relics.Num()")]
        source = (STUB + bounds + "std::array<int,2> sample(State* State_,float Dt){"
                  + count + "return {Counts[0],Counts[1]};}\n"
                  + "void snapshot(State& S,Archive& A){" + send + "}\n" + MAIN)
        with tempfile.TemporaryDirectory() as folder:
            binary = Path(folder) / "seal"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-x", "c++",
                            "-", "-o", binary], input=source, text=True, check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
