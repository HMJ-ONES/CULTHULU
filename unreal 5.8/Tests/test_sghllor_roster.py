"""Portable gameplay/presentation policy and bounded source guards; no engine."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/SghllorRoster20261206'


def main():
    before=json.loads((W/'before.json').read_text())
    changed=[f for f,h in before.items()if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    assert {Path(f).name for f in changed}=={'CultKitPrimary.cpp','CultKitSpatial.cpp','CultKitRuntime.cpp','CultOriginalOrbMotion.cpp','CultCharacterSelectWidget.cpp'},changed
    code=(D/'CultSghllorMist.cpp').read_text();head=(P/'Source/CultUlhu/Public/CultSghllorMist.h').read_text()
    for line in head.splitlines():
        if 'UPROPERTY('in line:assert ','not in line.split(')',1)[1],line
    for term in ['P->GetCharacterId()==TEXT("sghllor")','G->SelectedMode==ECultPlayMode::Domination','!P->MatchDead()',
                 'P->HasAuthority()','ACultSkillAttack::Enemy(P,T)','R.Target==T','Mark->Life,Life(T)',
                 'CultSghllor::Consume','Residues.RemoveAt(Index)','Residues.RemoveAll','F->Deaths',
                 'P->EmitAbilityBurst','P->IsLocallyControlled()','!P->IsThirdPerson()',
                 'SetOnlyOwnerSee(Local)','Source->GetStaticMesh()','Source->GetMaterial(0)',
                 'SetCollisionEnabled(ECollisionEnabled::NoCollision)','SetCanEverAffectNavigation(false)',
                 'ViewMist.Num()<2','Residues.Num()<8','OutLifetimeProps']:
        assert term in code,term
    assert 'SetActorLocation'not in code and 'Hurt('not in code and 'TActorIterator'not in code
    primary=(D/'CultKitPrimary.cpp').read_text(encoding='utf-8-sig')
    assert 'HealthOf(Target)<Before) ACultSghllorMist::Mark'in primary
    spatial=(D/'CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    for term in ['Secondary&&Def.id=="sghllor"&&ACultSghllorMist::Enabled(Owner)',
                 'Impact.effectPower*=CultSghllor::Power(ColourReady)',
                 'ColourReady&&ACultSkillAttack::HealthOf(Target)<Before']:
        assert term in spatial,term
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    exe=W/'sghllor_offline.exe'
    r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests/SghllorOffline.cpp'),'/Fe:'+str(exe),'/Fo:'+str(W/'sghllor.obj')],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
    r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr
    result=dict(passed=True,native=json.loads(r.stdout),protected_existing=len(before),changed=changed,
                limits='Policy/source contracts only, not actual physics, networking, rasterized FP projection or human feel.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))


if __name__=='__main__':main()
