"""Actual portable policy + scoped engine source/API guards; no engine run."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/NugYebCombat20261205'


def main():
    manifest=json.loads((W/'implementation_before.json').read_text())
    changed=[f for f,h in manifest.items()if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    assert {Path(f).name for f in changed}=={'CultKitRuntime.cpp','CultKitPrimary.cpp','CultCharacterModel.cpp','CultCharacterSelectWidget.cpp','CultFirstPersonView.cpp','CultUlhuPlayerPawn.cpp'},changed
    code=(D/'CultTwinAcid.cpp').read_text();header=(P/'Source/CultUlhu/Public/CultTwinAcid.h').read_text()
    for token in ['G->SelectedMode==ECultPlayMode::Domination','GetCharacterId()==TEXT("nug_and_yeb")',
                  'const FVector Origin=Mouth(0)','JetStart=Mouth(1)','const auto At=Mouth(I)',
                  'Part->GetComponentTransform().TransformPosition(Mount)','SpitPending=true;FireAt=Clock+.3f',
                  'Shot->Gravity=2200','Shot->Windup=0','Pool.End>Controller->Clock','CultTwinAcidPolicy::Overlap',
                  'Pools.Add({Point,Clock+PoolSeconds,++Serial})','CultTwinAcidPolicy::Claim(Charges)) {CollectedFrom=Pool.Point',
                  'Pools.RemoveAt(I)','CultTwinAcidPolicy::Spend(Charges)','JetUntil=Clock+4.5f',
                  'Dot->End=Controller->Clock+2.5f','Clock+.5f','ACultSkillAttack::Enemy(P,A)',
                  'Hero->IsEvading()','Visible(GetWorld(),Pool.Point','P->MatchDead()',
                  'Clock-HeldAt>.35f','P->IsIncapacitated()','P->InputEnabled()',
                  'SetOnlyOwnerSee(View)','ViewVents[I]->SetVisibility(!P->IsThirdPerson())',
                  'if(P->IsLocallyControlled())','Controller->GetWorld()==GetWorld()',
                  'NextAim=Clock+.1f','Clock-SteerAt<.08f','ACultChaosShield::FirstHostile',
                  'AddImpulse(D.GetSafeNormal2D()','Clock+1.76f']:
        assert token in code,token
    assert 'UFUNCTION(Server,Unreliable) void ServerJetAim' in header
    assert 'if(DirectPulse) ACultSkillAttack::Hurt(A,1.f,P,JetEnd);'in code
    assert 'if(ImpulsePulse)'in code and 'Dot->End=Controller->Clock+2.5f'in code
    for line in header.splitlines():
        if 'UPROPERTY('in line:assert ','not in line.split(')',1)[1],line
    assert 'TActorIterator'not in code and 'LaunchCharacter'not in code
    pool=code.split('void ACultTwinAcid::PoolAt',1)[1].split('void ACultTwinAcid::Step',1)[0]
    assert '.End='not in pool and 'ECC_WorldStatic'in pool and 'ImpactNormal.Z<.65'in pool
    primary=(D/'CultKitPrimary.cpp').read_text(encoding='utf-8-sig')
    old=(W/'before_CultKitPrimary.cpp').read_text(encoding='utf-8-sig')
    assert primary.split(' const auto* Capsule',1)[1]==old.split(' const auto* Capsule',1)[1]
    fp=(D/'CultFirstPersonView.cpp').read_text(encoding='utf-8-sig')
    assert '!ACultTwinAcid::Enabled(P)'in fp
    assert (P/'Content/CultUlhu/Materials/M_VisceralOrgan.uasset').is_file()
    engine=Path('C:/Program Files/Epic Games/UE_5.8/Engine/Source/Runtime/Engine/Classes')
    assert 'CalcBounds(const FTransform& LocalToWorld) const'in (engine/'Components/SceneComponent.h').read_text(encoding='utf-8-sig')
    assert 'bool InputEnabled() const'in (engine/'GameFramework/Pawn.h').read_text(encoding='utf-8-sig')
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    exe=W/'twin_policy.exe'
    run=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests/TwinAcidOffline.cpp'),'/Fe:'+str(exe),'/Fo:'+str(W/'twin_policy.obj')],env=env,capture_output=True,text=True,timeout=60);assert run.returncode==0,run.stdout+run.stderr
    run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert run.returncode==0,run.stdout+run.stderr
    result=dict(passed=True,native=json.loads(run.stdout),existing_changed=changed,protected_existing=len(manifest),
                limits='Portable rate/charge/overlap tests and engine source guards; no UE physics, visual, real input, session or live network test.')
    (W/'implementation_offline.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))


if __name__=='__main__':main()
