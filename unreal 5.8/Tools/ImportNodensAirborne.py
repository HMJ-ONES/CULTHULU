"""Asset-only import of Henrique's approved procession; preserve old Nodens."""
from pathlib import Path
import hashlib,json
import unreal
P=Path(__file__).resolve().parents[1];W=P/'Saved/NodensAirborne20261203'
assert Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()==P
report_path=W/'preparation.json'
if not report_path.exists():report_path=P/'Config/ApprovedNodensAirborne20261203.json'
report=json.loads(report_path.read_text());source=Path(report['prepared'])
if not source.is_file():source=P/'Content/CharacterModels/Authoring/NodensAirborne20261203.glb'
assert hashlib.sha256(source.read_bytes()).hexdigest()==report['prepared_sha256']
dest='/Game/CultUlhu/Characters/UserSelections20261203/nodens/AirborneV2'
target=dest+'/SK_NodensProcession';lib=unreal.EditorAssetLibrary
assert not lib.does_asset_exist(target),'Never overwrite existing local art'
registry_path=P/'Content/CharacterModels/registry.json';original=registry_path.read_bytes()
W.mkdir(exist_ok=True);backup=W/'registry_before_nodens.json';assert not backup.exists(),'Preserve prior evidence'
backup.write_bytes(original)
task=unreal.AssetImportTask();task.filename=str(source);task.destination_path=dest+'/Imported'
task.automated=True;task.save=True;task.replace_existing=False
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
paths=sorted(set(list(task.imported_object_paths)+list(lib.list_assets(dest+'/Imported',recursive=True,include_folder=False))))
meshes=[p for p in paths if isinstance(unreal.load_asset(p),unreal.SkeletalMesh)]
assert len(meshes)==1,meshes
assert lib.rename_asset(meshes[0],target);lib.save_asset(target)
mesh=unreal.load_asset(target);skeleton=mesh.get_editor_property('skeleton').get_path_name()
clips=[p for p in paths if isinstance(unreal.load_asset(p),unreal.AnimSequence)]
assert len(clips)==1,clips
for path in paths:
    asset=unreal.load_asset(path)
    if isinstance(asset,unreal.Texture2D):asset.set_editor_property('max_texture_size',1024);lib.save_loaded_asset(asset)
registry=json.loads(original.decode('utf-8-sig'));entry=registry['characters']['nodens'];old=entry['meshes']
roles={role:clips[0]for role in ['preview','idle','walk','run']}
entry.update(meshes=[target+'.SK_NodensProcession'],skeletal=True,rotation=[0,-90,0],portrait='',floating=True,
             animation_roles=roles,animation_sets=[dict(skeleton=skeleton,roles=roles)],mesh_skeletons={target+'.SK_NodensProcession':skeleton},
             clips=[dict(name='Rider Alert with airborne gallop and wing flaps',asset=clips[0],seconds=unreal.load_asset(clips[0]).get_play_length())],
             temporary=True,source_sha256=report['prepared_sha256'],import_profile='nodens_airborne_v2_20261203',status='IMPORTED_SKELETAL_PROVISIONAL',
             author='Miniatures Collectors Club; marquestomas.work; fabip; BAMEN; original Cult-Ulhu fittings',license='CC-BY-4.0 sources; original assembly',
             source_url=report['sources'][0]['source'],sources=[dict(author=s['author'],license=s['license'],source_url=s['source'])for s in report['sources']])
entry.pop('reference_bounds',None);entry.pop('upstream_attribution',None)
assert all(lib.does_asset_exist(path)for path in old),'Preserve original Nodens assets'
assert registry_path.read_bytes()==original,'Intervening local registry edit'
registry_path.write_text(json.dumps(registry,indent=2)+'\n',encoding='utf-8')
(W/'import_result.json').write_text(json.dumps(dict(asset=target,clips=clips,skeleton=skeleton,old_assets_preserved=old,paths=paths,source_sha256=report['prepared_sha256'],
    limits='Asset import only. No gameplay, Unreal visual, flight or multiplayer validation.'),indent=2),encoding='utf-8')
unreal.log('[CultNodens] User procession imported; original Nodens preserved; NC trident excluded.')
