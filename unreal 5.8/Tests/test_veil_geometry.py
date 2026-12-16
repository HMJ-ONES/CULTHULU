"""Exercise the actual veil strip layout with a C++17 geometry probe, without UE."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

MODULE = Path(__file__).resolve().parents[1] / "Source/CultUlhu"


class VeilGeometry(unittest.TestCase):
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
struct FVector {
 double y,z;
 FVector(double x,double y,double z):y(y),z(z){assert(x==0);}
};
int main(){
""" + dimensions + r"""
 const float HalfHeight=Height*.5f;
 int failures=0;
 for(int FossilVariant=0;FossilVariant<3;++FossilVariant)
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
  assert(strips==25);
  if(flat) std::fprintf(stderr,"variant %d: %d collapsed strips\n",FossilVariant,flat);
  failures+=flat;
 }
 return failures!=0;
}
"""
        with tempfile.TemporaryDirectory() as temp:
            binary = Path(temp) / "veil"
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-x", "c++",
                            "-", "-o", binary], input=probe, text=True, check=True)
            subprocess.run([binary], check=True)


if __name__ == "__main__":
    unittest.main()
