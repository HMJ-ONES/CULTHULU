"""Yog scoped inner lip and verified Yig RMB-only selected-skeleton repair."""
from pathlib import Path
import hashlib,json,os,subprocess,re
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/YogSothothRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultKitSpatial.cpp','CultAttackPresentation.cpp','CultCharacterModel.cpp','CultFluidAnimInstance.cpp','CultCombatGesture.cpp','CultCharacterSelectWidget.cpp','test_yig_roster.py'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text();old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    for token in ['Owner->HasAuthority()&&Def.id=="yog_sothoth"&&Slot==2&&S.id=="key_and_gate"','PullDistance=CultYog::Pull(Distance,S.effectPower*100.f)','const FVector Delta=(Point-Target->GetActorLocation()).GetSafeNormal2D()*PullDistance','Target->SetActorLocation(Target->GetActorLocation()+Delta,true)','T.setPosition(P(Target->GetActorLocation()))','Found->BeforePosition=Target->GetActorLocation()']:
        assert token in spatial,token
    r=spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1];o=old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    assert r.split(' else if(K=="pull")',1)[0]==o.split(' else if(K=="pull")',1)[0]
    assert r.split(' else {\n  float Base=',1)[1]==o.split(' else {\n  float Base=',1)[1]
    assert 'double PullDistance=FMath::Min(S.effectPower*100.f,Distance)'in spatial
    assert 'Slot==2&&Id=="key_and_gate"&&S.effectKind=="pull"&&Kind==Shape::GroundDisk'in spatial
    assert 'A->SignalStyle=CultYog::GateRimSignal'in spatial
    presentation=(D/'CultAttackPresentation.cpp').read_text();assert 'SignalStyle==CultYog::GateRimSignal&&Reach>=CultYog::Lip'in presentation
    assert 'CultYog::Lip,0,2*PI,FMath::Clamp(Width*.45f,4.f,8.f),24'in presentation
    assert 'Gate rim signal must stay distinct'in presentation
    attack=(D/'CultSkillAttack.cpp').read_text();assert 'DOREPLIFETIME_CONDITION(ACultSkillAttack,SignalStyle,COND_InitialOnly)'in attack
    model=(D/'CultCharacterModel.cpp').read_text();assert 'ClipRole==TEXT("yog_gate")) SourceRole=TEXT("melee_3")'in model
    assert 'CharacterId_==TEXT("yog_sothoth")&&DagonMatch&&DagonMatch->Mode()==ECultPlayMode::Domination&&Overlay&&Now<ActionUntil_&&Playback.Move==Move::R'in model
    assert 'CultYog::Phase(Progress,Contact,MeleeContactPhase_)'in model
    registry=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters'];yog=registry['yog_sothoth']
    assert yog['skeletal'] and yog['melee_contact_phase']==.5 and '/ReviewedMotion_v002/'in yog['meshes'][0]
    clip=yog['animation_sets'][0]['roles']['melee_3'];assert '/ReviewedMotion_v002/'in clip
    assert (P/'Content'/(clip.removeprefix('/Game/').split('.')[0]+'.uasset')).is_file()
    fluid=(D/'CultFluidAnimInstance.cpp').read_text();oldfluid=(W/'before_CultFluidAnimInstance.cpp').read_text(encoding='utf-8-sig');a=fluid.index('} else if(GestureRig==9)');b=fluid.index('} else if(GestureRig==8)');assert fluid[:a]+fluid[b:]==oldfluid
    branch=fluid[a:b];names=re.findall(r'TEXT\("(Bip001-[^"]+)"\)',branch);assert len(names)==7,names
    yig=registry['yig'];assert len(yig['meshes'])==9
    skeleton=yig['mesh_skeletons'][yig['meshes'][0]];assert 'Object_7_Skeleton'in skeleton
    raw=(P/'Content'/(skeleton.removeprefix('/Game/').split('.')[0]+'.uasset')).read_bytes();assert all(n.encode()in raw for n in names)
    gesture=(D/'CultCombatGesture.cpp').read_text();assert 'const bool YigVenom=Domination&&CharacterId_==TEXT("yig")&&Rig==8&&Motion.Move==CultAttackMotion::EMove::Heavy'in gesture
    assert 'Anim->GestureRig=YigVenom?9:Rig'in gesture
    # Base pose cached before additive gesture: no cross-move cached coil.
    assert fluid.index('LastPose[I]=Output.Pose[FCompactPoseBoneIndex(I)]')<fluid.index('ApplyGesture(Output.Pose)')
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'Mode_==ECultPlayMode::Domination&&E.Id==TEXT("yog_sothoth")&&I==2'in ui and 'pull toward inner rim / 1.8m lip'in ui
    # Run repaired Yig source audit and previous native roster kernels into THIS checkpoint, preserving old evidence.
    env_yig=dict(os.environ,CULT_YIG_REPORT_DIR=str(W/'YigRepair'))
    python='C:/Program Files/Epic Games/UE_5.8/Engine/Binaries/ThirdParty/Python3/Win64/python.exe'
    run=subprocess.run([python,str(P/'Tests/test_yig_roster.py')],env=env_yig,capture_output=True,text=True,timeout=180);assert run.returncode==0,run.stdout+run.stderr
    prior=json.loads((W/'YigRepair/offline_result.json').read_text());assert prior['motion_binding_blocker']is None
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['YogOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    reports.update(prior['native'])
    evidence=dict(skeleton=skeleton,matching_parts=9,verified_serialized_labels=names,dispatch='Domination Yig Heavy only -> proxy GestureRig 9',base_pose_cache_before_gesture=True,rendered=False)
    (W/'yig_binding_evidence.json').write_text(json.dumps(evidence,indent=2))
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,yig_binding=evidence,new_assets_bytes=0,new_network_fields=0,lip_added_warning_triangles=192,limits='Portable pull/phase and source/serialized-name checks. No actual engine sweeps, joint/weight rendering, networking or playtest.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
