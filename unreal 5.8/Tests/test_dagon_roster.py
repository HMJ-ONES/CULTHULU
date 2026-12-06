"""Dagon crest policy, source isolation, prior native kernels; no engine launch."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/DagonRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text())
    changed=[f for f,h in before.items() if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    assert {Path(f).name for f in changed}=={'CultKitSpatial.cpp','CultSkillAttack.cpp','CultSkillAttack.h','CultAttackPresentation.cpp','CultCharacterModel.cpp','CultFirstPersonView.cpp'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text();old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    for token in ['Def.id=="dagon"&&Slot==1&&Id=="tidal_surge"&&Kind==Shape::Bolt&&Match->Mode()==ECultPlayMode::Domination','Speed=4800.f','if(Id=="tidal_surge") Speed=3500.f','if(Id=="tidal_surge") { Radius=85; Speed=3200; Delay=.28f; }']:
        assert token in spatial,token
    attack=(D/'CultSkillAttack.cpp').read_text();original=(W/'before_CultSkillAttack.cpp').read_text(encoding='utf-8-sig')
    for token in ['bTideCrest&&Shape==EShape::Bolt&&!FlyingRock','FCollisionShape::MakeBox(CultDagon::Extents())','A,B,SweepRotation,ECC_Visibility,Collision,Q','Collision,SweepRotation,ShieldHit','FCollisionShape::MakeSphere(R),Environment','Hits.StableSort','COND_InitialOnly);','if(!H.bBlockingHit) continue;','if(Hit) Hit(Other,Contact);','if(!Struck.Contains(Guard))']:
        assert token in attack,token
    # Accepted-hit and bolt destruction path unchanged, as are evasion/damage gates.
    a='// Tip chords can lie beyond a wall';z='void ACultSkillAttack::UpdateLimbStrike()'
    assert attack.split(a,1)[1].split(z,1)[0]==original.split(a,1)[1].split(z,1)[0]
    assert attack.split('void ACultSkillAttack::Tick',1)[1]==original.split('void ACultSkillAttack::Tick',1)[1]
    assert 'P->IsEvading()' in spatial
    fp=(D/'CultFirstPersonView.cpp').read_text();oldfp=(W/'before_CultFirstPersonView.cpp').read_text(encoding='utf-8-sig')
    for line in oldfp.splitlines():
        if 'const bool DagonCast=' in line or 'const float Prepare=' in line or 'const FQuat Rotate=' in line:assert line in fp
    for token in ['CultViewHands::AnatomicalSide(S.SourceAsset,S.Side)','PresentationSide*(26-Slash*36)','Motion.Move==CultAttackMotion::EMove::F']:
        assert token in fp
    registry=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['dagon']
    assert registry['skeletal'] and registry['melee_contact_phase']==.44 and '/ReviewedMotion_v006/' in registry['meshes'][0]
    assert 'melee_3' in registry['animation_sets'][0]['roles']
    model=(D/'CultCharacterModel.cpp').read_text()
    assert 'ClipRole==TEXT("dagon_crest")) SourceRole=TEXT("melee_3")'in model
    assert 'CultDagon::Phase(Progress,Contact,MeleeContactPhase_)'in model
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,limits='Portable basis/pose plus source guards; no real engine sweeps, shield/dodge simulation, rendering or networking.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
