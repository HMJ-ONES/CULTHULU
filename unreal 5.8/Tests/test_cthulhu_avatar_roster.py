"""Portable eligibility/pose + exact original resolver/hand/path guards."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/CthulhuAvatarRoster20261206'


def main():
    before=json.loads((W/'before.json').read_text())
    changed=[f for f,h in before.items()if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    assert {Path(f).name for f in changed}=={'CultKitSpatial.cpp','CultCharacterModel.cpp','CultFirstPersonView.cpp','CultCharacterSelectWidget.cpp'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text(encoding='utf-8-sig');old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    for token in ['Slot==0&&Id=="tentacle_slam"&&Kind==Shape::GroundDisk&&CultCthulhu::Enabled(Owner)',
                  'ConfirmedShove(Weak.Get(),Target,Origin,Before,ACultSkillAttack::HealthOf(Target))']:
        assert token in spatial,token
    assert spatial.index('Weak->ResolveSkillHit(Impact')<spatial.index('ConfirmedShove(')
    code=(D/'CultCthulhuSlam.cpp').read_text()
    for token in ['P->GetCharacterId()==TEXT("cthulhu_avatar")','G->SelectedMode==ECultPlayMode::Domination',
                  'P->HasAuthority()','T->IsEvading()','Move->IsMovingOnGround()','Before,After',
                  'Match->CanAct(P)','Match->Fighter(T)','CurrentFloor.IsWalkableFloor()',
                  'Path,Start,End','Support.bStartPenetrating','Support.GetComponent()!=Move->CurrentFloor.HitResult.GetComponent()',
                  'ImpactPoint.Z-Move->CurrentFloor.HitResult.ImpactPoint.Z)>2',
                  'const FVector Delta(N.X,N.Y,0)','SafeMoveUpdatedComponent(Delta,T->GetActorQuat(),true,Hit)']:
        assert token in code,token
    for forbidden in ['LaunchCharacter','AddImpulse','AddForce','SetMovementMode','SetActorLocation','SetTimer','Velocity=']:
        assert forbidden not in code,forbidden
    # Existing instant area resolution/Struck gate is byte-preserved by manifest.
    attack=(D/'CultSkillAttack.cpp').read_text(encoding='utf-8-sig')
    assert '!InstantDeliveryResolved' in attack and 'InstantDeliveryResolved=true' in attack
    assert '!Struck.Contains(*It)) { Struck.Add(*It); if(Hit) Hit(*It,Point); }'in attack
    fp=(D/'CultFirstPersonView.cpp').read_text(encoding='utf-8-sig')
    for guard in ['CultViewHands::AnatomicalSide(S.SourceAsset,S.Side)','PresentationSide*(26-Slash*36)',
                  'Domination&&P->GetCharacterId()==TEXT("cthulhu_avatar")&&Active&&Motion.Move==CultAttackMotion::EMove::Q']:
        assert guard in fp,guard
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['cthulhu_avatar']
    assert live['skeletal'] and live['melee_contact_phase']==.52
    assert '/ReviewedMotion_v008/'in live['meshes'][0]
    assert 'melee_2'in live['animation_sets'][0]['roles']
    model=(D/'CultCharacterModel.cpp').read_text(encoding='utf-8-sig')
    assert 'ClipRole==TEXT("cthulhu_slam")) SourceRole=TEXT("melee_2")'in model
    assert 'CultCthulhu::Phase(Progress,Contact,MeleeContactPhase_)'in model
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,native=reports,protected_existing=len(before),changed=changed,limits='Eligibility/vector/pose policy and exact source guards. No real sweeps, ledge physics, network correction, rendered limbs or playtest.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))


if __name__=='__main__':main()
