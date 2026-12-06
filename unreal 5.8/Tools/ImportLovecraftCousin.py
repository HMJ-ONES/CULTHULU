"""Import the explicitly selected, ground-trimmed Ghatanothoa; retain fallback."""
from pathlib import Path
import json,struct,hashlib
import unreal
P=Path(__file__).resolve().parents[1];W=P/'Saved/LeviathanCombat20261203'
assert Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()==P
source=W/'Prepared/LovecraftCousinNoGround.glb'
dest='/Game/CultUlhu/Characters/UserSelections20261203/ghatanothoa/CousinNoGround'
target=dest+'/SM_GhatanCousin'
lib=unreal.EditorAssetLibrary;assert not lib.does_asset_exist(target),'Preserve any earlier import/art edits'
task=unreal.AssetImportTask();task.filename=str(source);task.destination_path=dest+'/Imported';task.automated=True;task.replace_existing=False;task.save=True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
paths=sorted(set(list(task.imported_object_paths)+list(lib.list_assets(dest+'/Imported',recursive=True,include_folder=False))))
meshes=[p for p in paths if isinstance(unreal.load_asset(p),unreal.StaticMesh)]
assert len(meshes)==1,meshes
assert lib.rename_asset(meshes[0],target);lib.save_asset(target)
for path in paths:
    asset=unreal.load_asset(path)
    if isinstance(asset,unreal.Texture2D):asset.set_editor_property('max_texture_size',1024);lib.save_loaded_asset(asset)
registry_path=P/'Content/CharacterModels/registry.json';original=registry_path.read_bytes();registry=json.loads(original.decode('utf-8-sig'))
(W/'registry_before_cousin.json').write_bytes(original)
entry=registry['characters']['ghatanothoa'];fallback=entry['meshes']
entry.pop('reference_bounds',None) # Do not apply the replaced model's calibration.
entry.update(meshes=[target+'.SM_GhatanCousin'],skeletal=False,source_sha256=json.loads((W/'cousin_preparation.json').read_text())['source_sha256'],import_profile='lovecraft_cousin_no_ground_20261203',animation_roles={},animation_sets=[],mesh_skeletons={},clips=[],temporary=True)
files={'rhan_tegoth':'spider_lizard_creature_3d_model.glb','bokrug':'lamia_lizard.glb','yig':'lizardman_gameready_free.glb','ghatanothoa':'lovecraft_cousin.glb'}
for key,filename in files.items():
    raw=(Path.home()/'Downloads'/filename).read_bytes();n=struct.unpack_from('<I',raw,12)[0];metadata=json.loads(raw[20:20+n])['asset']['extras']
    value=registry['characters'][key]
    value.update(author=metadata['author'],license='CC-BY-4.0',source_url=metadata['source'],portrait='',sources=[dict(author=metadata['author'],license='CC-BY-4.0',source_url=metadata['source'])])
    value.pop('upstream_attribution',None)
registry['characters']['yig']['full_body_hitbox']=True
assert registry_path.read_bytes()==original,'Intervening registry edit'
registry_path.write_text(json.dumps(registry,indent=2)+'\n',encoding='utf-8')
(W/'cousin_import_result.json').write_text(json.dumps(dict(asset=target,fallback_preserved=fallback,imported_paths=paths),indent=2))
unreal.log('[CultCousin] Ground-trimmed Ghatanothoa selected, original fallback and all previous art preserved; attribution updated.')
