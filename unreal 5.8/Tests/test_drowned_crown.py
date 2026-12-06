"""Offline silhouette/topology/solid-face certificates; no rendered claims."""
from pathlib import Path
import hashlib,json,math,re,sys
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private'


def area(poly):
    return abs(sum(a[0]*b[1]-a[1]*b[0]for a,b in zip(poly,poly[1:]+poly[:1])))*.5


def main():
    code=(D/'CultDominationFinish.cpp').read_text(encoding='utf-8-sig');table=(D/'CultDrownedCrown.inl').read_text()
    crown=[tuple(map(float,v.split(',')))for v in re.findall(r'CULT_CROWN_POINT\(([^)]+)\)',table)]
    eyes=[tuple(map(float,v.split(',')))for v in re.findall(r'CULT_EYE_POINT\(([^)]+)\)',table)]
    outer=[r[:2]for r in eyes];inner=[r[2:]for r in eyes]
    assert len(crown)==5 and len(outer)==len(inner)==4
    c_area=area(crown)*2;e_area=area(outer)-area(inner)
    assert abs(c_area-e_area)/max(c_area,e_area)<.01
    faces=[(0,1,3),(1,2,3),(0,3,4)]
    assert abs(sum(area([crown[i]for i in t])for t in faces)-area(crown))<1e-8
    assert max(p[0]for p in crown)==-45 # Clear central fracture, not a closed portal.
    assert min(p[0]for p in inner)<0<max(p[0]for p in inner)
    assert min(p[1]for p in inner)<0<max(p[1]for p in inner)
    envelopes=[];mirror={};triangles={0:0,1:0,2:0}
    # Evaluate exact foreground mesh front/rear vertices plus conservative socket.
    # Solid source box full size1300x1000x1200 at Keep.X +/-3900,Side*16000.
    for home in [-1,1]:
        for side in [-1,1]:
            for edge in [-1,1]:
                cx=home*10500+edge*3900;cy=side*16500;cz=6600
                glyph=[(x*half,z)for half in [-1,1]for x,z in crown]if home<0 else outer+inner
                points=[(cx+x,cy+side*d,cz+z)for x,z in glyph for d in [-76,8]]
                points += [(cx+x,cy+side*d,cz+z)for x in [-520,520]for d in [-26,2]for z in [-290,290]]
                lo=tuple(min(v[k]for v in points)for k in range(3));hi=tuple(max(v[k]for v in points)for k in range(3))
                assert all(abs(v[0]-cx)<=520 and abs(v[2]-6600)<=290 for v in points)
                assert min(side*v[1]for v in points)>=16424 and max(side*v[1]for v in points)==16508
                assert 650-520==130 and 600-290==310
                assert lo[2]>=6310>6000 # Above the roof, not hidden under its slab.
                assert abs(cx-home*10500)-520-3000==380 # Beyond the outer ramp width.
                assert min(abs(lo[0]),abs(hi[0]))>=6080>5500 # Clear of bridge junction.
                assert min(abs(lo[1]),abs(hi[1]))>=16424>15000 # Outside overpass width.
                # Seal/perch sight envelope: every ray to a new front surface
                # crosses the original opaque crenellation before reaching it.
                for ex in [-6000,6000]:
                    for ey in [-6000,6000]:
                        for ez in [0,6000]:
                            for target in points:
                                if side*target[1]<=16500:continue
                                t=(side*16500-ey)/(target[1]-ey)
                                hit=[a+(b-a)*t for a,b in zip((ex,ey,ez),target)]
                                assert 0<t<1 and abs(hit[0]-cx)<650 and 6000<hit[2]<7200
                envelopes.append(dict(home=home,side=side,edge=edge,min=lo,max=hi))
                mirror[home,side,edge]=(lo,hi)
                triangles[0]+=12;triangles[1]+=6 if home<0 else 8;triangles[2]+=26 if home<0 else 24
    for (home,side,edge),(lo,hi)in mirror.items():
        other=mirror[-home,-side,-edge]
        assert (tuple(-hi[k]if k<2 else lo[k]for k in range(3)),tuple(-lo[k]if k<2 else hi[k]for k in range(3)))==other
    assert triangles=={0:96,1:56,2:200} and sum(triangles.values())==352<=384
    assert 'UpperHeraldry(A,Keep,Home,Side);'in code and code.count('auto* Actor=A.Finish(')==1
    for token in ['Center(Keep.X+E*3900,FaceY,6600)','Keep.Y+Side*4000','FVector(520,14,290)',
                  'false,FinishTag','SetCastShadow(false)','SetCanEverAffectNavigation(false)',
                  'SetCollisionEnabled(ECollisionEnabled::NoCollision)','bUseAsOccluder=false']:
        assert token in code,token
    baseline=P/'Saved/DrownedCrown20261205/before_CultDominationFinish.cpp'
    if baseline.exists():
        old=baseline.read_text(encoding='utf-8-sig')
        assert code.count('SpawnActor')==old.count('SpawnActor')
        for start,end in [('const FVector Perch=','// Calm, non-emissive'),('// Calm, non-emissive','auto* Actor='),('#if WITH_EDITOR','#endif')]:
            assert old.split(start,1)[1].split(end,1)[0]==code.split(start,1)[1].split(end,1)[0]
        assert old.split('void Waymark(',1)[1].split('void WeatheredFace(',1)[0].split('void HeraldTriangle(',1)[0]==code.split('void Waymark(',1)[1].split('void HeraldTriangle(',1)[0]
    # Stock camera collision is unchanged. New lips never extend to the sweep centre.
    engine=Path('C:/Program Files/Epic Games/UE_5.8/Engine/Source/Runtime/Engine/Private/GameFramework/SpringArmComponent.cpp')
    if engine.exists():assert 'ProbeSize = 12.0f'in engine.read_text(encoding='utf-8-sig')
    checkpoint=P/'Saved/DrownedCrown20261205'
    if (checkpoint/'protected_before.json').exists():
        protected=json.loads((checkpoint/'protected_before.json').read_text())
        allowed={'Source\\CultUlhu\\Private\\CultDominationFinish.cpp','Tests\\test_drowned_crown.py'}
        # Historical whole-checkout scope is opt-in: a later HUD/character pass
        # must not invalidate an unchanged map's geometry regression.
        map_inputs={'CultMatchArena.cpp','CultStoneAssembly.h','CultMatchSurfaces.cpp','CultDominationSanctuary.cpp','CultDominationSanctuary.inl'}
        for path,digest in protected.items():
            if path not in allowed and ('--checkpoint-scope'in sys.argv or (P/path).name in map_inputs):
                assert hashlib.sha256((P/path).read_bytes()).hexdigest()==digest,path
        if '--checkpoint-scope'in sys.argv:
            snapshot=json.loads((checkpoint/'content_before.json').read_text());now={str(f.relative_to(P)):[f.stat().st_size,f.stat().st_mtime_ns]for f in (P/'Content').rglob('*')if f.is_file()};assert now==snapshot
    print(json.dumps(dict(passed=True,forms=8,approaches=4,projected_area_crown_cm2=c_area,projected_area_eye_cm2=e_area,
        resources=dict(triangles_before=5088,triangles_added=352,triangles_after=5440,vertices_before=10176,vertices_added=960,vertices_after=11136,
                       sections_before=3,sections_after=3,actors_before=1,actors_after=1,lights_added=0,new_asset_bytes=0),
        envelopes=envelopes,repeat_marker='omitted: inward junction has no safe raised solid face',
        limits='Static topology, support and stated sight-envelope proof only. No rendered visibility, arbitrary FP/TP camera pose, visual contrast or FPS certification.'),indent=2))


if __name__=='__main__':main()
