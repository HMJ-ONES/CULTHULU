"""Ghatan gaze duration, trusted view and static-pose contracts; no engine launch."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/GhatanothoaRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultKitSpatial.cpp','CultCombatGesture.cpp','CultCharacterSelectWidget.cpp'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text();old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    assert 'Slot==0&&Impact.id=="petrifying_gaze"&&Impact.effectKind=="stun"&&Projectile.IsValid()' in spatial
    assert 'GazeDuration(Weak.Get(),Target,Projectile->Direction,Impact.effectPower)'in spatial
    assert spatial.index('GazeDuration(')<spatial.index('Weak->ResolveSkillHit(Impact')
    assert 'if(Id=="petrifying_gaze") { Radius=85; Speed=4300; Delay=.34f; }'in spatial
    gaze=(D/'CultGhatanGaze.cpp').read_text()
    for token in ['Source->HasAuthority()','Source->GetCharacterId()!=TEXT("ghatanothoa")','Cast<ACultUlhuPlayerPawn>(Target)','ECultPlayMode::Domination','Match->CanAct(Source)','ACultSkillAttack::Enemy(Source,Defender)','Defender->MatchDead()','Defender->IsLocallyControlled()','Movement->HasPredictionData_Server()','Data->ServerTimeStampLastServerMove','Controller->GetControlRotation().Vector()','Defender->GetBotAim()','FVector Forward=FVector::ZeroVector']:
        assert token in gaze,token
    assert 'Camera_'not in gaze and 'GetActorLocation()'not in gaze
    gesture=(D/'CultCombatGesture.cpp').read_text();assert 'Domination&&CharacterId_==TEXT("ghatanothoa")&&Motion.Move==CultAttackMotion::EMove::Q' in gesture
    assert 'CultGhatan::Pose(Age,Motion.Contact,Motion.Duration)'in gesture
    assert 'Cast<UStaticMeshComponent>(Parts_[Index])'in gesture
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'Mode_==ECultPlayMode::Domination&&E.Id==TEXT("ghatanothoa")&&I==0' in ui and 'look away: shorter stun'in ui
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['ghatanothoa'];assert len(live['meshes'])==1 and 'CousinNoGround/SM_GhatanCousin'in live['meshes'][0]
    assert not live.get('animation_sets')
    # Existing first-person file/baked view/registry and all prior hero implementations stay byte-identical via manifest.
    fp=(D/'CultFirstPersonView.cpp').read_text();assert 'CultViewHands::AnatomicalSide(S.SourceAsset,S.Side)'in fp
    assert 'Id==TEXT("ghatanothoa")'not in fp
    # Passive is metadata only in current canonical engine path; no new binding.
    assert 'medusas_lesson'not in spatial and 'medusas_lesson'not in gaze
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,limits='Portable direction/freshness/pose math and source gates; no engine CC, server packet, physics, rendering or network test.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
