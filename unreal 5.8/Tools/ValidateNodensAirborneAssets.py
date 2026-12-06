"""Read-only asset validation, no world, rendering or reimport."""
from pathlib import Path
import json,math
import unreal
P=Path(__file__).resolve().parents[1];W=P/'Saved/NodensAirborne20261203'
assert Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())).resolve()==P
r=json.loads((W/'import_result.json').read_text());mesh=unreal.load_asset(r['asset']);assert isinstance(mesh,unreal.SkeletalMesh)
subsystem=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
vertices=subsystem.get_num_verts(mesh,0);assert vertices>10000
assert len(mesh.get_editor_property('materials'))==6
parent=str(subsystem.get_bone_parent(mesh,'OriginalTridentGrip'));assert 'RightHand'in parent,parent
clip=unreal.load_asset(r['clips'][0]);assert isinstance(clip,unreal.AnimSequence)
assert 3.9<clip.get_play_length()<4.1
tracks=[str(v)for v in unreal.AnimationLibrary.get_animation_track_names(clip)]
unreal.log('[CultNodensTracks] '+json.dumps(tracks))
(W/'track_diagnostic.json').write_text(json.dumps(dict(tracks=tracks,parent=parent)),encoding='utf-8')
assert any('righthand'in v.lower() for v in tracks),tracks
assert len([v for v in tracks if v.lower().startswith('pegasus_')])==18,tracks # FName track display can be lowercase
samples=[]
for time in [0.,1.,2.,3.,4.]:
    pose=unreal.AnimationLibrary.get_bone_pose_for_time(clip,parent,time,False)
    xyz=pose.translation;q=pose.rotation;assert all(math.isfinite(v)for v in [xyz.x,xyz.y,xyz.z,q.x,q.y,q.z,q.w])
    samples.append(dict(time=time,right_hand_local_translation=[xyz.x,xyz.y,xyz.z],right_hand_local_rotation=[q.x,q.y,q.z,q.w]))
assert len({tuple(round(v,5)for v in s['right_hand_local_rotation'])for s in samples})>1
assert mesh.get_editor_property('skeleton')==clip.get_editor_property('skeleton')
before=json.loads((W/'registry_before_nodens.json').read_text(encoding='utf-8-sig'))
after=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))
assert all(v==after['characters'][k]for k,v in before['characters'].items()if k!='nodens')
assert all(unreal.EditorAssetLibrary.does_asset_exist(path)for path in r['old_assets_preserved'])
assert after['characters']['nodens']['meshes']==[mesh.get_path_name()]
result=dict(passed=True,asset=mesh.get_path_name(),vertices=vertices,materials=6,clip_seconds=clip.get_play_length(),
    trident_parent=parent,track_count=len(tracks),sampled_poses=samples,other_character_bindings_unchanged=True,
    original_nodens_assets_preserved=True,limits='Asset loading, skeleton and clip data only. No game, viewport or multiplayer test.')
(W/'asset_validation.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
unreal.log('[CultNodensValidation] '+json.dumps(result))
