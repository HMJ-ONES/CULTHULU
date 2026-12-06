"""Yig bounded fork-start clearance plus source/selected-rig guards."""
from pathlib import Path
import hashlib,json,os,subprocess,sys
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';HIST=P/'Saved/YigRoster20261206';W=Path(os.environ.get('CULT_YIG_REPORT_DIR',str(HIST)));W.mkdir(parents=True,exist_ok=True)
def main():
    before=json.loads((HIST/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    if '--checkpoint-scope' in sys.argv:assert {Path(r).name for r in changed}=={'CultKitSpatial.cpp','CultCombatGesture.cpp','CultCharacterSelectWidget.cpp'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text();old=(HIST/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    rr=spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1];oo=old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    assert rr.split(' else if(K=="pull")',1)[0]==oo.split(' else if(K=="pull")',1)[0]
    assert rr.split(' else {\n  float Base=',1)[1]==oo.split(' else {\n  float Base=',1)[1]
    for token in ['Owner->HasAuthority()&&Def.id=="yig"&&Slot==-1&&Secondary&&Secondary->Delivery==CultSecondary::EDelivery::Pair&&Kind==Shape::Bolt&&ForkMatch&&ForkMatch->Mode()==ECultPlayMode::Domination','if(YigFork&&!CultYig::ForkStart(Owner,Origin,Start,Radius,Start))continue;','A->Direction=Bolts==2?(Aim-Start).GetSafeNormal():Direction','HitSpell.effectPower/=Bolts','S.effectPower*.12f/Bolts','A->Windup=Delay']:
        assert token in spatial,token
    # Original hit/corrosion/radial/other hero handling remains exact.
    assert spatial.split('A->Hit=[Weak',1)[1].split('if(DrownedStone)',1)[0]==old.split('A->Hit=[Weak',1)[1].split('if(DrownedStone)',1)[0]
    code=(D/'CultYigFork.cpp').read_text()
    for token in ['Origin.ContainsNaN()','Candidate.ContainsNaN()','!FMath::IsFinite(Radius)||Radius<=0','FCollisionShape::MakeSphere(Radius)','OverlapBlockingTestByChannel(Origin','Origin,Origin,Shape','Origin,Candidate','FMath::Min(Wall.Time,Shield.Time)','Result=Candidate;return true','Delta.GetSafeNormal()*Tucked','OverlapBlockingTestByChannel(Result','Origin,Result','!Unit->IsStructure()']:
        assert token in code,token
    for bad in ['AddIgnoredActor(Wall','AddIgnoredActor(Shield','SpawnActor','Hurt(','ResolveSkillHit','TargetFilter']:assert bad not in code,bad
    gesture=(D/'CultCombatGesture.cpp').read_text();assert 'Domination&&CharacterId_==TEXT("yig")&&Rig==8&&Motion.Move==CultAttackMotion::EMove::Heavy'in gesture
    assert 'CultYig::Coil(Age,Motion.Contact,Motion.Duration)'in gesture and gesture.index('CultYig::Coil(')<gesture.index('Anim->Attack=Pose')
    fluid=(D/'CultFluidAnimInstance.cpp').read_text();assert 'else if(GestureRig==8)'in fluid
    for token in ['Bip001 Spine2_05','Bip001 L UpperArm_09','Bip001 R Forearm_023','Bip001 Head_052']:assert token in fluid
    model=(D/'CultCharacterModel.cpp').read_text();assert 'SetAnimInstanceClass(UCultFluidAnimInstance::StaticClass())'in model
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['yig'];assert live['skeletal'] and len(live['meshes'])==9
    for mesh in live['meshes']:assert '/UserSelections20261203/yig/SK_YigLizardman'in mesh and 'Object_7_Skeleton'in live['mesh_skeletons'][mesh]
    assert 'FORKED VENOM / 'in (D/'UI/CultCharacterSelectWidget.cpp').read_text()
    profile=(D/'CultSecondaryProfile.h').read_text();assert 'EDelivery::Pair, 4550, 31, 7100, .14f, 83, 7, false, true'in profile
    # Serialized name evidence is stricter than code-path presence. Keep known binding blocker explicit.
    actual=live['mesh_skeletons'][live['meshes'][0]]
    raw=(P/'Content'/(actual.removeprefix('/Game/').split('.')[0]+'.uasset')).read_bytes()
    hyphens=['Bip001-Spine2_05','Bip001-Neck_06','Bip001-L-UpperArm_09','Bip001-R-UpperArm_022','Bip001-L-Forearm_010','Bip001-R-Forearm_023','Bip001-Head_052']
    assert all(n.encode()in raw for n in hyphens)
    assert 'Anim->GestureRig=YigVenom?9:Rig' in gesture
    branch=fluid.split('else if(GestureRig==9)',1)[1].split('else if(GestureRig==8)',1)[0]
    assert all(n in branch for n in hyphens)
    motion_blocker=None
    # Entire profiles, registry, current animation/FP/limb paths, resources, collider/defender resolver unchanged via manifest.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['YigOffline','ShubOffline','ShoggOffline','RhanOffline','NyarOffline','NodensOffline','HydraOffline','MiGoOffline','GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,motion_binding_blocker=motion_blocker,limits='Portable side/center/tuck/pose math and source contracts; no actual engine overlaps/sweeps, shields, bone render, packets or playtest.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
