"""Exercise the actual veil strip layout with a C++17 geometry probe, without UE."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

MODULE = Path(__file__).resolve().parents[1] / "Source/CultUlhu"


class VeilGeometry(unittest.TestCase):
    def test_shell_ribs(self):
        source = (MODULE / "Private/CultChaosShield.cpp").read_text()
        layout = source.split(" CultAbilityFX::FFilaments Rim;", 1)[1].split(
            " Surface->CreateMeshSection_LinearColor", 1)[0]
        probe = r"""
#include "CultDagonPolicy.h"
#include <cassert>
namespace FMath { using std::min; inline float Min(float a,float b){return min(a,b);} }
struct FVector {
 double x,y,z;
 FVector(double a,double b,double c):x(a),y(b),z(c){}
 FVector operator+(FVector b)const{return {x+b.x,y+b.y,z+b.z};}
 FVector operator*(float f)const{return {x*f,y*f,z*f};}
};
struct FLinearColor {float r; FLinearColor(float a,float,float,float):r(a){}};
struct Probe {
 int borders[2]={},lit[2]={};
 double height;
 void Ribbon(FVector a,FVector b,float w,float end,FLinearColor color,FLinearColor){
  assert(w>0 && end>0 && a.x==b.x && std::abs(a.x)>70);
  assert(std::abs(a.z)<=height/2 && std::abs(b.z)<=height/2);
  assert(std::abs(a.y)<=1900 && std::abs(b.y)<=1900);
  assert(a.z!=b.z || a.y!=b.y);
  int face=a.x>0;
  if(a.z==b.z || a.y==b.y) ++borders[face];
  else if(color.r>.5f) ++lit[face];
 }
};
int main(){
 const float HalfWidth=1900,Capacity=1000;
 for(float ShellHeight:{200.f,1000.f,3250.f})
 for(int hp=0;hp<=1000;++hp){
  const float Remaining=hp;
  Probe Rim{}; Rim.height=ShellHeight;
""" + layout + r"""
  for(int face:{0,1}){
   assert(Rim.borders[face]==3);
   assert(Rim.lit[face]==2*((hp+249)/250));
  }
 }
}
"""
        with tempfile.TemporaryDirectory() as temp:
            binary = Path(temp) / "shell"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-x", "c++",
                            "-I", MODULE / "Private", "-", "-o", binary],
                           input=probe, text=True, check=True)
            subprocess.run([binary], check=True)

    def test_strips(self):
        source = (MODULE / "Private/CultChaosShield.cpp").read_text()
        layout = source.split(" const float HalfHeight=Height*.5f;", 1)[1].split(
            " Surface->CreateMeshSection_LinearColor", 1)[0]
        header = (MODULE / "Public/CultChaosShield.h").read_text()
        dimensions = "\n".join(line for line in header.splitlines()
                               if "static constexpr float" in line)
        probe = r"""
#include <cassert>
#include <initializer_list>
#include <cmath>
#include <cstdio>
#include "CultRhanPolicy.h"
struct FVector {
 double y,z;
 FVector(double x,double y,double z):y(y),z(z){assert(x==0);}
};
int main(){
""" + dimensions + r"""
 const float HalfHeight=Height*.5f;
 int failures=0;
 for(int FossilVariant=0;FossilVariant<3;++FossilVariant)
 for(int ErosionStage=0;ErosionStage<3;++ErosionStage)
 for(float Strength: {1.f,.5f,.01f}) {
  int strips=0,flat=0;
  auto Strip=[&](FVector a,FVector b,FVector width,float alpha){
   ++strips;
   // Cross product of centerline and half-width equals one triangle's area.
   if(std::abs((b.y-a.y)*width.z-(b.z-a.z)*width.y)<1.) ++flat;
   for(auto p:{a,b}){
    assert(std::abs(p.y)+std::abs(width.y)<=HalfWidth);
    assert(std::abs(p.z)+std::abs(width.z)<=HalfHeight);
   }
   if(strips>1) assert(alpha>=.22f);
   assert(alpha>0 && alpha<=1);
  };
""" + layout + r"""
  assert(strips==(FossilVariant==0?25:25-8*ErosionStage));
  if(flat) std::fprintf(stderr,"variant %d: %d collapsed strips\n",FossilVariant,flat);
  failures+=flat;
 }
 return failures!=0;
}
"""
        with tempfile.TemporaryDirectory() as temp:
            binary = Path(temp) / "veil"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-x", "c++",
                            "-I", MODULE / "Private", "-", "-o", binary], input=probe, text=True, check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
