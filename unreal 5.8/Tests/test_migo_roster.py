"""Mi-Go one-bank flight/math + scoped source and prior portable regressions."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/MiGoRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultKitSpatial.cpp','CultSkillAttack.cpp','CultSkillAttack.h','CultCharacterModel.cpp','CultCharacterSelectWidget.cpp'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text();old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    needle=spatial.split('if(Id=="nerve_needle") {',1)[1].split('}',1)[0]
    assert 'BankNeedle=Def.id=="mi_go"&&Slot==0&&Kind==Shape::Bolt&&Match->Mode()==ECultPlayMode::Domination' in needle
    assert 'Radius=14; Speed=4800; Delay=BankNeedle?CultMiGo::NeedleWindup:.12f;' in needle
    assert 'A->bNeedleBank=BankNeedle;' in spatial
    assert 'Id=="nerve_needle"||Id=="dream_pierce"'in spatial
    code=(D/'CultMiGoNeedle.cpp').read_text();attack=(D/'CultSkillAttack.cpp').read_text();oldattack=(W/'before_CultSkillAttack.cpp').read_text(encoding='utf-8-sig')
    for token in ['!Contact.bBlockingHit','!HasAuthority()','!bNeedleBank','Shape!=EShape::Bolt','Gravity!=0','WardLocked','Surface->Mobility==EComponentMobility::Static||FixedArena','Arena->ActorHasTag(TEXT("MatchArena"))','!Arena->PrimaryActorTick.bCanEverTick||!Arena->IsActorTickEnabled()','Arena->GetStaticMeshComponent()==Surface','!Surface->IsSimulatingPhysics()','GetCollisionObjectType()==ECC_WorldStatic','Contact.bStartPenetrating','NeedleBankDirection.IsNearlyZero()','Contact.Normal.GetSafeNormal()','Contact.Location+Normal','SweepSingleByChannel','NeedleBankDirection=Direction=Reflected','ForceNetUpdate()','EEvent::Contact','45.f']:
        assert token in code,token
    for bad in ['Age=','Duration=','Reach=','Travel=','Struck.Reset','SpawnActor','AddIgnoredActor(Other)']:assert bad not in code,bad
    assert attack.index('ACultChaosShield::FirstHostile')<attack.index('TryNeedleBank(H)')
    assert attack.index('if(!H.bBlockingHit) continue;')<attack.index('TryNeedleBank(H)')<attack.index('if(Impact) Impact(H);')
    assert 'Travel+=BankedThisSweep?Segment.Size()*BankFraction+1.f:Segment.Size()'in attack
    assert 'Previous=BankedThisSweep?BankStart:Next'in attack
    assert 'Direction=NeedleBankDirection' in attack
    assert 'COND_InitialOnly);'in attack and 'DOREPLIFETIME(ACultSkillAttack,NeedleBankDirection)'in attack
    assert 'FMath::Lerp(1.f,.4f,Progress)*BankScale'in attack and 'Travel+FVector::Dist(Previous,Contact)'in attack
    # Original budget configuration / Area remain byte-identical.
    for a,b in [('void ACultSkillAttack::ConfigureProjectileFlight','float ACultSkillAttack::ProjectileDamageScale'),('void ACultSkillAttack::Area()','void ACultSkillAttack::Tick')]:
        assert attack.split(a,1)[1].split(b,1)[0]==oldattack.split(a,1)[1].split(b,1)[0]
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['mi_go']
    assert live['skeletal'] and live['melee_contact_phase']==.48 and '/Imports/'in live['meshes'][0]
    assert '/Gameplay20261030_v1/'in live['animation_sets'][0]['roles']['cast']
    model=(D/'CultCharacterModel.cpp').read_text();assert 'ClipRole==TEXT("migo_needle")) SourceRole=TEXT("cast")'in model
    assert 'CultMiGo::Phase(Progress,Contact)'in model
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'E.Id==TEXT("mi_go")&&I==0'in ui and 'one glancing wall bank / 75% impact'in ui
    # FP and Primary motion byte-identical under baseline manifest.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['MiGoOffline','GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,limits='Portable incidence/reflection/budget/pose math and source guards, not live collision, material sweeps, FX, packets or damage simulation.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
