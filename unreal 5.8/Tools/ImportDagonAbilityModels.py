"""One authorized asset-import batch, no play world or renders. Run via Python commandlet."""
from pathlib import Path
import json,hashlib
import unreal
PROJECT=Path(__file__).resolve().parents[1]
WORK=PROJECT/'Saved/LeviathanCombat20261203'
assert Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()==PROJECT
DEST='/Game/CultUlhu/Abilities/Dagon20261203'
lib=unreal.EditorAssetLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools()
results={}
for key,filename,target,wanted in [('leviathan',WORK/'Prepared/LeviathanWhip.glb','SK_LeviathanWhip',unreal.SkeletalMesh),
                                  ('shell',Path.home()/'Downloads/shell_fossil.glb','SM_AbyssalShell',unreal.StaticMesh),
                                  ('rhan_tegoth',Path.home()/'Downloads/spider_lizard_creature_3d_model.glb','SM_RhanSpider',unreal.StaticMesh),
                                  ('bokrug',Path.home()/'Downloads/lamia_lizard.glb','SM_BokrugLamia',unreal.StaticMesh),
                                  ('yig',Path.home()/'Downloads/lizardman_gameready_free.glb','SK_YigLizardman',unreal.SkeletalMesh),
                                  ('ghatanothoa',Path.home()/'Downloads/free_eldritch_horror_inspired_creature.glb','SM_GhatanEldritch',unreal.StaticMesh)]:
    root=DEST if key in ('leviathan','shell') else '/Game/CultUlhu/Characters/UserSelections20261203/'+key
    target_path=root+'/'+target
    assert not lib.does_asset_exist(target_path),'Preserve existing imported/artist asset: '+target_path
    task=unreal.AssetImportTask();task.filename=str(filename);task.destination_path=root+'/Imported'
    task.destination_name=target;task.automated=True;task.save=True;task.replace_existing=False
    tools.import_asset_tasks([task])
    paths=list(task.imported_object_paths)
    # Interchange may not populate task paths until completion; include its destination.
    paths=sorted(set(paths+list(lib.list_assets(root+'/Imported',recursive=True,include_folder=False))))
    meshes=[p for p in paths if isinstance(unreal.load_asset(p),wanted)]
    assert len(meshes)>=1,(key,meshes)
    final=[]
    for index,path in enumerate(meshes):
        name=target_path if index==0 else target_path+'_'+str(index)
        assert lib.rename_asset(path,name);lib.save_asset(name);final.append(name)
    texture_count=0
    for path in paths:
        asset=unreal.load_asset(path)
        if isinstance(asset,unreal.Texture2D):
            asset.set_editor_property('max_texture_size',1024);lib.save_loaded_asset(asset);texture_count+=1
    clips=[p for p in paths if isinstance(unreal.load_asset(p),unreal.AnimSequence)]
    results[key]=dict(asset=target_path,meshes=final,clips=clips,source_sha256=hashlib.sha256(filename.read_bytes()).hexdigest(),textures_bounded_1024=texture_count,
                      imported_paths=paths)
(WORK/'import_result.json').write_text(json.dumps(results,indent=2))
registry_path=PROJECT/'Content/CharacterModels/registry.json'
original=registry_path.read_bytes();registry=json.loads(original.decode('utf-8-sig'))
backup=WORK/'registry_before_user_models.json'
assert not backup.exists(),'Preserve previous integration evidence'
backup.write_bytes(original)
for character in ('rhan_tegoth','bokrug','yig','ghatanothoa'):
    entry=registry['characters'][character]
    entry.pop('reference_bounds',None) # Calibration belongs to the previous source mesh.
    entry.update(meshes=[p+'.'+p.rsplit('/',1)[1] for p in results[character]['meshes']],skeletal=character=='yig',
                 animation_roles={},animation_sets=[],clips=[],mesh_skeletons={},temporary=True,
                 source_sha256=results[character]['source_sha256'],import_profile='user_selected_20261203',rotation=[0,-90,0])
    if character=='yig' and results[character]['clips']:
        clip=results[character]['clips'][0]
        roles={role:clip for role in ('preview','idle','walk','run')}
        entry['animation_roles']=roles
        skeletons={p:unreal.load_asset(p).get_editor_property('skeleton').get_path_name() for p in entry['meshes']}
        entry['mesh_skeletons']=skeletons
        entry['animation_sets']=[dict(skeleton=skeleton,roles=roles) for skeleton in sorted(set(skeletons.values()))]
        entry['clips']=[dict(name='Supplied Take001 (provisional loop)',asset=clip,seconds=unreal.load_asset(clip).get_play_length())]
assert registry_path.read_bytes()==original,'Intervening registry edit; do not overwrite'
registry_path.write_text(json.dumps(registry,indent=2)+'\n',encoding='utf-8')
unreal.log('[CultDagonAssets] Authorized models imported; no visual/animation test claimed.')
