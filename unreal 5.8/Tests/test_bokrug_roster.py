"""Portable policy/source contracts only; no UE launches or asset writes."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/BokrugRoster20261206'


def main():
    old=json.loads((W/'before.json').read_text())
    changed=[f for f,h in old.items()if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    assert {Path(f).name for f in changed}=={'CultKitRuntime.cpp','CultKitSpatial.cpp','CultCharacterModel.cpp','CultFirstPersonView.cpp','CultCharacterSelectWidget.cpp'},changed
    code=(D/'CultBokrugDrowned.cpp').read_text()
    for token in ['P->GetCharacterId()==TEXT("bokrug")','G->SelectedMode==ECultPlayMode::Domination',
                  'H.bBlockingHit,H.bStartPenetrating,Body','GetCollisionObjectType()==ECC_WorldStatic',
                  'if(!D||D->Pending)return','D->SourceLife=F->Deaths','Pending=false; // consume BEFORE',
                  'H.GetComponent()!=Floor.Get()','F->Deaths!=SourceLife','Match->CanAct(P)',
                  'Time<Deadline','Signal->Destroy()','ACultSkillAttack::Enemy(P,A)','Hero->IsEvading()',
                  'CultBokrug::Height','LineTraceSingleByChannel(Block','P->ResolveSkillHit(Spell,A,Point,-1)',
                  'P->IsLocallyControlled()&&!ViewAttempted','SetOnlyOwnerSee(true)',
                  'GetAllowCPUAccess()','K<36000','T.Num()<1536','not a claim of extracted jaw anatomy',
                  '!P->IsThirdPerson()','SetCollisionEnabled(ECollisionEnabled::NoCollision)']:
        assert token in code,token
    spatial=(D/'CultKitSpatial.cpp').read_text(encoding='utf-8-sig');previous=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==previous.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    for token in ['Secondary&&Def.id=="bokrug"&&ACultBokrugDrowned::Enabled(Owner)',
                  'if(BodyContact.IsValid()) *BodyContact=true','if(DrownedStone) A->Impact=',
                  'Land(Weak.Get(),Hit,BodyContact.IsValid()&&*BodyContact)']:
        assert token in spatial,token
    assert spatial.split('  if(!A->AbilityLook)',1)[1]==previous.split('  if(!A->AbilityLook)',1)[1] # no expiry hook changes
    model=(D/'CultCharacterModel.cpp').read_text(encoding='utf-8-sig');before=(W/'before_CultCharacterModel.cpp').read_text(encoding='utf-8-sig')
    assert model.split('bool ACultCharacterModel::FirstPersonEye',1)[1]==before.split('bool ACultCharacterModel::FirstPersonEye',1)[1]
    # Record the ACTUAL active binding rather than assuming old skeletal config.
    active=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['bokrug']
    assert len(active['meshes'])==3
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,native=reports,protected_existing=len(old),changed=changed,active_binding=dict(meshes=active['meshes'],skeletal=active.get('skeletal'),animation_sets=active.get('animation_sets')),
                limits='Policy/source checks, not actual UE impact/floor/LOS/render/network testing. Native crop availability not established without engine.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))


if __name__=='__main__':main()
