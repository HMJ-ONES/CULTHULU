"""Native policy checks + exact accepted-hit/source isolation contracts."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/HasturRoster20261206'


def main():
    before=json.loads((W/'before.json').read_text())
    changed=[f for f,h in before.items()if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    assert {Path(f).name for f in changed}=={'CultSkillAttack.h','CultSkillAttack.cpp','CultKitSpatial.cpp','CultKitRuntime.cpp','CultCharacterSelectWidget.cpp','CultAttackPresentation.cpp'},changed
    sweep=(D/'CultSkillAttack.cpp').read_text(encoding='utf-8-sig');old=(W/'before_CultSkillAttack.cpp').read_text(encoding='utf-8-sig')
    added='   if(bReportContactLane) {ContactAxisDistance=FMath::PointDistToSegment(Contact,A,B);ContactPenetrating=H.bStartPenetrating;}\n'
    replication=' DOREPLIFETIME_CONDITION(ACultSkillAttack,bReportContactLane,COND_InitialOnly);\n'
    assert sweep.replace(added,'').replace(replication,'')==old # blocker/friend/Struck paths intact
    assert sweep.index('Struck.Add(Other);')<sweep.index(added)<sweep.index('if(Hit) Hit(Other,Contact);')
    spatial=(D/'CultKitSpatial.cpp').read_text(encoding='utf-8-sig');old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    assert 'Secondary&&Def.id=="hastur"&&ACultHasturStage::Enabled(Owner)'in spatial
    assert 'A->bReportContactLane=CurtainLane;'in spatial
    assert 'Projectile->ContactAxisDistance,Projectile->Radius,Projectile->ContactPenetrating'in spatial
    code=(D/'CultHasturStage.cpp').read_text()
    for token in ['P->GetCharacterId()==TEXT("hastur")','G->SelectedMode==ECultPlayMode::Domination',
                  'SM_KingMantle','P->IsLocallyControlled()','SetOnlyOwnerSee(true)',
                  '!P->IsThirdPerson()','SetCollisionEnabled(ECollisionEnabled::NoCollision)',
                  'Cloth->GetStaticMesh()','Cloth->GetMaterial(0)','AddTickPrerequisiteActor','Mantle->SetRelativeTransform(Rest)']:
        assert token in code,token
    assert 'Hurt('not in code and 'SetActorLocation'not in code
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    results={}
    for name in ['HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe')
        r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr
        results[name]=json.loads(r.stdout)
    out=dict(passed=True,native=results,protected_existing=len(before),changed=changed,limits='Policy and exact source guards; no actual UE sweeps, rendered fabric/opacity, playtest or network sessions.')
    (W/'offline_result.json').write_text(json.dumps(out,indent=2));print(json.dumps(out,indent=2))


if __name__=='__main__':main()
