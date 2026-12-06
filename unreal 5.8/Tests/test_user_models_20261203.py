"""Verify selected local assets, provenance and preserved source/cache files."""
from pathlib import Path
import json,struct,hashlib
P=Path(__file__).resolve().parents[1];W=P/'Saved/LeviathanCombat20261203'


def main():
    registry=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']
    expected={'rhan_tegoth':('spider_lizard_creature_3d_model.glb','joanatrevino816','CC-BY-4.0'),
              'bokrug':('lamia_lizard.glb','Gibril_Sanha','CC-BY-4.0'),
              'yig':('lizardman_gameready_free.glb','pashtetuser','CC-BY-4.0'),
              'ghatanothoa':('lovecraft_cousin.glb','alexalbinyana','CC-BY-4.0'),
              'mother_hydra':('fishman.glb','leoart','Sketchfab Standard')}
    def disk(path):return P/'Content'/(path.split('.',1)[0].removeprefix('/Game/')+'.uasset')
    result={}
    for key,(filename,author,license_) in expected.items():
        entry=registry[key];raw=(Path.home()/'Downloads'/filename).read_bytes();n=struct.unpack_from('<I',raw,12)[0];source=json.loads(raw[20:20+n])
        assert author in source['asset']['extras']['author'] and author in entry['author']
        assert entry['license']==license_ and entry['source_url']==source['asset']['extras']['source']
        assert hashlib.sha256(raw).hexdigest()==entry['source_sha256']
        assert entry['portrait']==''  # Do not keep misleading old creature thumbnails.
        assert entry['meshes'] and all(disk(path).is_file() for path in entry['meshes'])
        assert all('/UserSelections20261203/'+key+'/' in path for path in entry['meshes'])
        assert all(disk(path).is_file() for path in entry.get('animation_roles',{}).values())
        result[key]=dict(meshes=len(entry['meshes']),skeletal=entry['skeletal'],source_clips=len(source.get('animations',[])),
                         license=license_,animation_limit='supplied loop plus procedural overlay' if key=='yig' else 'static source; procedural posture/attack accents only')
    assert registry['yig']['full_body_hitbox'] is True
    assert len(set(registry['yig']['mesh_skeletons'].values()))==1
    assert registry['yig']['clips'][0]['seconds']>1
    for path in ('/Game/CultUlhu/Abilities/Dagon20261203/SK_LeviathanWhip.SK_LeviathanWhip',
                 '/Game/CultUlhu/Abilities/Dagon20261203/SM_AbyssalShell.SM_AbyssalShell'):
        assert disk(path).is_file(),path
    for path in json.loads((W/'cousin_import_result.json').read_text())['fallback_preserved']:assert disk(path).is_file()
    old=json.loads((W/'registry_before_user_models.json').read_text(encoding='utf-8-sig'))['characters']
    assert all(disk(path).is_file() for key in expected for path in old[key]['meshes'])
    hashes=P/'Saved/FirstPersonHandSides20261203/viewmesh_hashes_before.json'
    if hashes.exists():
        for row in json.loads(hashes.read_text(encoding='utf-8-sig')):assert hashlib.sha256(Path(row['Path']).read_bytes()).hexdigest().upper()==row['Hash']
    assert '/Content/CultUlhu/Characters/UserSelections20261203/mother_hydra/' in (P/'.gitignore').read_text()
    credits=(P/'Content/CharacterModels/CREDITS.md').read_text(encoding='utf-8-sig')
    for name in ('3D Goat','Anna Zuber','joanatrevino816','Gibril_Sanha','pashtetuser','alexalbinyana','leoart'):assert name in credits
    fish=json.loads((W/'fishman_preparation.json').read_text());assert fish['prepared_triangles']<=85000 and fish['material_groups']==4
    cousin=json.loads((W/'cousin_preparation.json').read_text());assert cousin['prepared_triangles']<=65000 and cousin['removed_below_plinth_plane']>0
    print(json.dumps(dict(passed=True,scope='offline existence/provenance/binding checks; not gameplay or visual certification',characters=result,
                         preserved_old_models=True,preserved_baked_caches=True,fishman_triangles=fish['prepared_triangles'],cousin_triangles=cousin['prepared_triangles']),indent=2))


if __name__=='__main__':main()
