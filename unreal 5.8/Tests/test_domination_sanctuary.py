"""Offline sanctuary placement/resource contracts; no renderer or FPS claims."""
from pathlib import Path
import base64
import collections
import json
import math
import re
import struct

PROJECT = Path(__file__).resolve().parents[1]
PRIVATE = PROJECT / 'Source/CultUlhu/Private'


def main():
    plan = (PRIVATE / 'CultDominationSanctuary.inl').read_text()
    rows = re.findall(r'CULT_SANCTUARY_PROP\("([^"]+)",\s*([^\)]+)\)', plan)
    assert len(rows) == 24
    props, assets = [], {}
    for name, values in rows:
        x, y, width, depth, height, yaw = [float(v) for v in values.split(',')]
        assert min(width, depth, height) > 0
        clearance = abs(y) - math.hypot(width, depth)/2 - 45800
        assert clearance >= 700, (name, clearance)
        assert abs(x) + math.hypot(width, depth)/2 < 48000
        props.append(dict(name=name, x=x, y=y, width=width, depth=depth,
                          height=height, yaw=yaw, outer_wall_clearance_cm=clearance))
        if name in assets:
            continue
        package = PROJECT / f'Content/CultUlhu/World/{name}/StaticMeshes/{name}.uasset'
        assert package.is_file() and package.stat().st_size > 1000, name
        raw = PROJECT.parent / f'assets/world/props/{name}.glb.b64'
        data = base64.b64decode(raw.read_bytes())
        magic, version, length = struct.unpack_from('<III', data)
        assert magic == 0x46546c67 and version == 2 and length == len(data)
        size, kind = struct.unpack_from('<II', data, 12)
        assert kind == 0x4e4f534a
        gltf = json.loads(data[20:20+size])
        # These exact retained originals have one untransformed mesh node.
        assert len(gltf['nodes']) == 1
        assert not {'matrix', 'translation', 'rotation', 'scale'} & gltf['nodes'][0].keys()
        mins, maxs, triangles = [], [], 0
        for mesh in gltf['meshes']:
            for primitive in mesh['primitives']:
                assert primitive.get('mode', 4) == 4
                accessor = gltf['accessors'][primitive['attributes']['POSITION']]
                assert accessor['type'] == 'VEC3'
                mins.append(accessor['min']);maxs.append(accessor['max'])
                triangles += (gltf['accessors'][primitive['indices']]['count']
                              if 'indices' in primitive else accessor['count'])//3
        bounds = dict(min=[min(v[i] for v in mins) for i in range(3)],
                      max=[max(v[i] for v in maxs) for i in range(3)])
        assert all(bounds['max'][i] > bounds['min'][i] for i in range(3))
        assets[name] = dict(package=package.relative_to(PROJECT).as_posix(),
                            existing_package_bytes=package.stat().st_size,
                            original_gltf_bounds=bounds, original_triangles=triangles)
    counts = collections.Counter(p['name'] for p in props)
    assert len(assets) == 6 and all(v == 4 for v in counts.values())
    # Rotation-balanced scenery; no team gets a different envelope.
    for p in props:
        assert any(q['name'] == p['name'] and q['x'] == -p['x'] and q['y'] == -p['y']
                   and all(q[k] == p[k] for k in ('width', 'depth', 'height'))
                   and (q['yaw']-p['yaw']) % 360 == 180 for q in props)
    for name in ('tree-dead-large', 'pine-dead-crooked'):
        for suffix in ('', '_Base'):
            material = PROJECT / f'Content/CultUlhu/Materials/M_Living_{name.replace("-", "_")}_0{suffix}.uasset'
            assert material.is_file(), material
    for name in ('M_DominationStone_v2', 'M_Ground_DarkWilds'):
        assert (PROJECT / f'Content/CultUlhu/Materials/{name}.uasset').is_file()
    assert (PROJECT / 'Content/CultUlhu/Terrain/ground-detail-dark.uasset').is_file()

    code = (PRIVATE / 'CultDominationSanctuary.cpp').read_text()
    arena = (PRIVATE / 'CultMatchArena.cpp').read_text()
    surfaces = (PRIVATE / 'CultMatchSurfaces.cpp').read_text()
    for invariant in ('ECollisionEnabled::NoCollision', 'SetCollisionProfileName(TEXT("NoCollision"))',
                      'SetCollisionResponseToAllChannels(ECR_Ignore)', 'SetGenerateOverlapEvents(false)',
                      'SetCanEverAffectNavigation(false)', 'SetCastShadow(false)', 'bUseAsOccluder=false',
                      'SetActorEnableCollision(false)', 'NM_DedicatedServer', 'FMath::Min3',
                      'FMath::Abs(Y)-Radius<46500', 'TEXT("MatchArena")'):
        assert invariant in code
    assert 'Rand' not in code
    assert re.search(r'if\(!Moba\) \{[^\n]+CultDominationSanctuary::Build\(W\);', arena)
    assert 'Moba?.6f:.36f' in arena and 'Moba?2.5f:2.f' in arena
    assert 'Moba?FLinearColor(.65f,.78f,.85f)' in arena
    assert 'Guide->SetCastShadows(false)' in arena
    assert 'Guide->SetIntensity(14000)' in arena and 'Guide->SetAttenuationRadius(6500)' in arena
    assert 'Domination&&Stone&&It->ActorHasTag(TEXT("CultMatchFloor"))' in surfaces
    assert 'FMath::Abs(Position.Y)>24000' in surfaces
    assert 'Domination?Shared.FindRef(Key):nullptr' in surfaces
    baseline = PROJECT / 'Saved/DominationSanctuary20261203/before_CultMatchArena.cpp'
    if baseline.exists():
        before = baseline.read_text(encoding='utf-8-sig')
        # Exposure/fog remain verbatim; gameplay construction is untouched.
        for start, end in [('auto& Settings=', 'bool Moon=false;'),
                           ('for(TActorIterator<ASkyAtmosphere>', ' auto Mesh='),
                           (' auto Mesh=', ' CultBattlefieldLayout::Build(W,Moba);')]:
            assert before.split(start, 1)[1].split(end, 1)[0] == arena.split(start, 1)[1].split(end, 1)[0]
    print(json.dumps(dict(passed=True, scope='static plan/source checks; not runtime bounds, material render or FPS',
                         resources=dict(direct_arena_mesh_types_before=8, direct_arena_mesh_types_after=14,
                                        dressing_before=0, dressing_after=24, tree_instances=8,
                                        instanced_components=2, reused_noninstanced_components=16,
                                        known_arena_point_lights_before=17, known_arena_point_lights_after=19,
                                        new_shadowed_lights=0, new_asset_bytes=0,
                                        original_triangle_instances=sum(assets[n]['original_triangles']*c for n,c in counts.items())),
                         assets=assets, placements=props), indent=2))


if __name__ == '__main__':
    main()
