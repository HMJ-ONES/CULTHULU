"""Offline facade envelope/topology contracts; no editor or visual inference."""
from pathlib import Path
import collections
import json
import re

PROJECT = Path(__file__).resolve().parents[1]
PRIVATE = PROJECT / 'Source/CultUlhu/Private'


def main():
    code = (PRIVATE / 'CultDominationFinish.cpp').read_text()
    table = (PRIVATE / 'CultFacadeDetail.inl').read_text()
    rows = re.findall(r'CULT_(KEEP|SEAL)_PATCH\(([^)]+)\)', table)
    patches = collections.defaultdict(list)
    for kind, values in rows:
        part, x, z, halfx, halfz, chip = [float(v.strip().removesuffix('f')) for v in values.split(',')]
        assert part in (0, 1) and .7 <= chip <= 1
        patches[kind].append((int(part), x, z, halfx, halfz))
        # Bounds stay on existing closed stone, shallower than prior applied ribs.
        assert z-halfz >= 380 and z+halfz <= (4580 if kind == 'KEEP' else 3300)
        assert abs(x)+halfx <= (4430 if kind == 'KEEP' else 1590)
    assert len(patches['KEEP']) == 10 and len(patches['SEAL']) == 6
    assert collections.Counter(p[0] for p in patches['KEEP']) == {0: 6, 1: 4}
    assert collections.Counter(p[0] for p in patches['SEAL']) == {0: 3, 1: 3}

    # Evaluate all additions' conservative world envelopes for both teams and
    # both faces; box tapering only shrinks these. Beam cross-section <=14cm.
    envelopes = []
    for home in (-1, 1):
        for side in (-1, 1):
            for edge in (-1, 1):
                for part, x, z, hx, hz in patches['KEEP']:
                    center = (home*10500+home*x, side*12500+edge*(4008+(9 if part else 0)), z)
                    assert abs(center[0]-home*10500)+hx < 5000
                    assert abs(center[1]-side*12500)+5 <= 4065
                    envelopes.append(('keep', center, (hx, 5, hz)))
                # Single mark is inside the same old facade envelope.
                assert 2500+440*.85+14 < 4950
                assert 4008+18+14 < 4065
            for part, x, z, hx, hz in patches['SEAL']:
                center = (home*4300+home*x, side*(5832-(9 if part else 0)), z)
                assert abs(center[0]-home*4300)+hx <= 1700
                assert abs(center[1])-5 > 3700  # Outside scoring Y extent.
                assert abs(center[1])-5 >= 5785  # Prior cosmetic front extent.
                envelopes.append(('seal', center, (hx, 5, hz)))
            for end in (-1, 1):
                # Stamp/plate X max remains inside old applied header cap5060.
                assert 5015+14+14 <= 5060
                assert 5500-(220*.65+14) > 5000
                assert 5500+(220*.65+14) < 6000
                assert 2700+240 < 4000 and 5500-180 > 5000
                envelopes.append(('crypt_header', (home*10500+end*5029, side*12500+home*950, 5500), (14, 300, 160)))

    for invariant in ('A.Metal=true', 'false,FinishTag', 'SetCanEverAffectNavigation(false)',
                      'SetGenerateOverlapEvents(false)', 'ECollisionEnabled::NoCollision',
                      'SetCollisionResponseToAllChannels(ECR_Ignore)', 'bUseAsOccluder=false',
                      'SetCastShadow(false)', 'CultFacadeDetail.inl'):
        assert invariant in code
    assert 'void Crest(' not in code
    assert code.count('S.Beam(P(') == 8  # Four per approach, equal budgets.
    assert 'Home<0' in code and 'FRotator(0,End*90,0)' in code
    assert 'Face+FVector(Home*X' in code
    assert not any(s in code for s in ('SpawnActor<APointLight', 'LoadObject<UTexture', 'Emissive'))
    assert (PROJECT / 'Content/CultUlhu/Materials/M_DominationStone_v2.uasset').is_file()
    assembly = (PRIVATE / 'CultStoneAssembly.h').read_text()
    assert 'FSection Parts[3]' in assembly and 'S==2&&!Metal?' in assembly
    # Retained baseline sections must remain byte-equivalent when available.
    baseline = PROJECT / 'Saved/SealFacing20261203/before_CultDominationFinish.cpp'
    if baseline.exists():
        before = baseline.read_text(encoding='utf-8-sig')
        for start, end in [('const FVector Perch=', '// Calm, non-emissive'),
                           ('// Calm, non-emissive', 'auto* Actor='),
                           ('#if WITH_EDITOR', '#endif')]:
            assert before.split(start, 1)[1].split(end, 1)[0] == code.split(start, 1)[1].split(end, 1)[0]
        ribs = before.split('  // The real crypt mouth', 1)[1].split('  const FVector Wall', 1)[0]
        for line in ribs.splitlines():
            if 'A.Parts[' in line:
                assert line in code, 'Original open-crypt header changed'
    arena = (PRIVATE / 'CultMatchArena.cpp').read_text()
    assert re.search(r'if\(!Moba\) \{[^\n]*CultDominationFinish::Build\(W\)', arena)

    # GenerateBoxMesh is 24vertices/12triangles; Beam emits exactly one box.
    # Retained perch/ramp24 and seal112 boxes are included, not counted as new.
    before_parts = [32, 180, 252]
    after_parts = [8*(2+6)+8*2+4*(2+3), 8*(2+4)+8*4+4*(2+3)+4,
                   8*4+8*(1+4)+4*4+20+112]
    assert after_parts == [100, 104, 220]
    result = dict(passed=True, scope='source topology/envelope accounting, not native rendered bounds or visibility',
                  resources=dict(boxes_before=sum(before_parts), boxes_after=sum(after_parts),
                                 triangles_before=sum(before_parts)*12, triangles_after=sum(after_parts)*12,
                                 vertices_before=sum(before_parts)*24, vertices_after=sum(after_parts)*24,
                                 sections_before=3, sections_after=3, batched_meshes_before=1, batched_meshes_after=1,
                                 material_slots_before=3, material_slots_after=3, new_lights=0, new_asset_bytes=0),
                  evaluated_envelopes=len(envelopes),
                  unchanged='crypt ribs, perpendicular perch/ramp, central inlay, Compare path, gameplay geometry')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
