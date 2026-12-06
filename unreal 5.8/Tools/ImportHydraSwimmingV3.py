"""Versioned local-only Standard-license derivative. Never overwrite old Hydra."""
from pathlib import Path
import hashlib,json
import unreal
P=Path(__file__).resolve().parents[1];W=P/'Saved/HydraSwimming20261203'
assert Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()==P
report=json.loads((W/'preparation.json').read_text());source=Path(report['prepared']);assert hashlib.sha256(source.read_bytes()).hexdigest()==report['prepared_sha256']
dest='/Game/CultUlhu/Characters/UserSelections20261203/mother_hydra/SwimmingV3';target=dest+'/SK_HydraSwimming';lib=unreal.EditorAssetLibrary
assert not lib.does_asset_exist(target),'Preserve artist work'
registry_path=P/'Content/CharacterModels/registry.json';original=registry_path.read_bytes();backup=W/'registry_before_swimming_v3.json';assert not backup.exists();backup.write_bytes(original)
task=unreal.AssetImportTask();task.filename=str(source);task.destination_path=dest+'/Imported';task.automated=True;task.save=True;task.replace_existing=False
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
paths=sorted(set(list(task.imported_object_paths)+list(lib.list_assets(dest+'/Imported',recursive=True,include_folder=False))))
meshes=[p for p in paths if isinstance(unreal.load_asset(p),unreal.SkeletalMesh)];assert len(meshes)==1,meshes
assert lib.rename_asset(meshes[0],target);lib.save_asset(target);mesh=unreal.load_asset(target);skeleton=mesh.get_editor_property('skeleton').get_path_name()
clips=[p for p in paths if isinstance(unreal.load_asset(p),unreal.AnimSequence)];assert len(clips)==4,clips
roles={}
for path in clips:
    asset=unreal.load_asset(path);name=path.lower()
    for role in ['idle','walk','run','jump']:
        if ('hydra_'+role)in name:roles[role]=path
assert set(roles)=={'idle','walk','run','jump'},clips
roles['preview']=roles['idle']
for path in paths:
    asset=unreal.load_asset(path)
    if isinstance(asset,unreal.Texture2D):asset.set_editor_property('max_texture_size',1024);lib.save_loaded_asset(asset)
registry=json.loads(original.decode('utf-8-sig'));entry=registry['characters']['mother_hydra'];old=entry['meshes']
entry.update(meshes=[target+'.SK_HydraSwimming'],skeletal=True,animation_roles=roles,animation_sets=[dict(skeleton=skeleton,roles=roles)],mesh_skeletons={target+'.SK_HydraSwimming':skeleton},
    clips=[dict(name=role,asset=roles[role],seconds=unreal.load_asset(roles[role]).get_play_length())for role in ['idle','walk','run','jump']],import_profile='fishman_swimming_v3_20261203',prepared_sha256=report['prepared_sha256'])
entry.pop('reference_bounds',None);entry.pop('reference_bounds_source_sha256',None)
assert registry_path.read_bytes()==original;assert all(lib.does_asset_exist(path)for path in old)
registry_path.write_text(json.dumps(registry,indent=2)+'\n',encoding='utf-8')
(W/'import_result_v3.json').write_text(json.dumps(dict(asset=target,clips=clips,roles=roles,skeleton=skeleton,old_assets_preserved=old,paths=paths,limits='Asset import only; no gameplay/render validation. Local Standard-license art stays excluded from public source distribution.'),indent=2),encoding='utf-8')
unreal.log('[CultHydraSwimming] Versioned skin and four swimming clips imported, old model retained.')
