"""Hydra unused-budget healing plus unchanged target/CC/locomotion contracts."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/MotherHydraRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultKitRuntime.cpp','CultCombatGesture.cpp','CultCharacterSelectWidget.cpp'},changed
    runtime=(D/'CultKitRuntime.cpp').read_text();old=(W/'before_CultKitRuntime.cpp').read_text(encoding='utf-8-sig')
    cast=runtime.split('bool FCultKitRuntime::CastHeal',1)[1];oldcast=old.split('bool FCultKitRuntime::CastHeal',1)[1]
    cut='// No speculative reservation:'
    assert cast.split(cut,1)[0].rstrip()==oldcast.split(' if(auto* M=ACultMatchDirector::Find(Owner->GetWorld())) M->OnAction(Owner);',1)[0].rstrip()
    assert 'Slot==1&&Spell.id=="brine_blessing"?CultHydra::ShareUnused(Owner,Hero,Power,Actual,UnderPressure):0.f'in cast
    assert cast.index('if(Actual<=0)')<cast.index('ShareUnused(')<cast.index('E.amount=Actual+Shared')
    assert cast.count('HealPerformed')==1 and cast.count('Cooldowns[Slot]=Spell.cooldownSec')==1
    assert 'Owner->PlayAttackMotion(CultAttackMotion::AbilitySlot(Slot),0,.61f)'in cast
    code=(D/'CultHydraBrine.cpp').read_text()
    for token in ['Source->HasAuthority()','Source->GetCharacterId()!=TEXT("mother_hydra")','Ally==Source','Source->MatchDead()','Ally->MatchDead()','Source->GetHealth()<=0','Ally->GetHealth()<=0','Source->GetFaction()!=Ally->GetFaction()','ECultPlayMode::Domination','Match->CanAct(Source)','Match->Fighter(Ally)','Source->GetMaxHealth()-Before','UnderPressure?.045f:.105f','Source->HealMatch(Amount)','Source->GetHealth()-Before','if(Gained>0)','ELook::Mend','EEvent::Recovery']:
        assert token in code,token
    assert 'HealPerformed'not in code and 'Cooldown'not in code and 'SetTimer'not in code
    gesture=(D/'CultCombatGesture.cpp').read_text();oldgesture=(W/'before_CultCombatGesture.cpp').read_text(encoding='utf-8-sig')
    # Original Primary/Heavy gather/release are unchanged verbatim.
    for line in oldgesture.splitlines():
        if 'const bool Casting='in line or 'const float Gather=Casting?'in line or 'const float Release=Casting?'in line:assert line in gesture
    assert 'Motion.Move==CultAttackMotion::EMove::F&&Motion.Contact==0'in gesture
    assert 'CultHydra::Breath(Age,Motion.Duration)'in gesture
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'Mode_==ECultPlayMode::Domination&&E.Id==TEXT("mother_hydra")&&I==1'in ui and 'unused budget shares up to 25%'in ui
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['mother_hydra'];assert live['skeletal'] and '/SwimmingV2/SK_HydraSwimming'in live['meshes'][0]
    for role in ['idle','walk','run','jump']:assert '/SwimmingV2/'in live['animation_sets'][0]['roles'][role]
    model=(D/'CultCharacterModel.cpp').read_text();assert 'TEXT("hydra_pelvis")'in model and 'CharacterId_!=TEXT("mother_hydra")&&Alignment<-.35f'in model
    # Source health API and FP/model/aim/projectile paths remain unmodified via baseline.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['HydraOffline','MiGoOffline','GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,limits='Portable budget/pose and exact source gates; no live healing/clamp/FX, input, render or network test.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
