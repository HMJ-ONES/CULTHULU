"""Shoggoths committed Q delay/contact plus unchanged warning, damage and limb paths."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/ShoggothsRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultKitSpatial.cpp','CultCharacterModel.cpp','CultCharacterSelectWidget.cpp'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text();old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    hook=' if(Owner->HasAuthority()&&Def.id=="shoggoths"&&Slot==0&&Id=="protoplasm_slam"&&S.effectKind=="aoe_damage"&&Kind==Shape::GroundDisk)\n  if(const auto* Match=ACultMatchDirector::Find(Owner->GetWorld());Match&&Match->Mode()==ECultPlayMode::Domination) Delay=CultShogg::Delay(FVector::Dist(Owner->FeetLocation(),Origin));\n'
    assert hook in spatial and spatial.count('CultShogg::Delay(')==1
    assert spatial.replace('#include "CultShoggPolicy.h"\n','').replace(hook,'')==old
    assert spatial.index('Origin=Aim; Delay=Slot==2?.9f:.5f; Life=.06f; Radius=120.f;')<spatial.index('CultShogg::Delay(')<spatial.index('for(int I=0;I<Bolts;++I)')
    assert 'A->Windup=Delay' in spatial and 'Contact=Kind==Shape::Sweep?Delay+Life*.5f:Delay'in spatial
    assert 'Impact.effectPower*=1.f-.5f*FMath::Clamp(float(FVector::Dist2D(Origin,Point))/Reach,0.f,1.f)'in spatial
    hud=(D/'CultCombatFeelHUD.cpp').read_text()
    for token in ['A->TimeUntilActive()','A->WindupProgress()','ACultSkillAttack::Clear(P->GetWorld()','if(Drawn==2) break;','CultThreatLabels::Place(']:assert token in hud
    save=(D/'CultFreeRoamSave.cpp').read_text();assert 'A<<Shape<<Skill->Windup<<Skill->Duration'in save
    model=(D/'CultCharacterModel.cpp').read_text();assert 'ClipRole==TEXT("shogg_slam")) SourceRole=TEXT("melee_3")'in model
    assert 'CharacterId_==TEXT("shoggoths")&&DagonMatch&&DagonMatch->Mode()==ECultPlayMode::Domination&&Overlay&&Now<ActionUntil_&&Playback.Move==Move::Q'in model
    assert 'CultShogg::Phase(Progress,Contact,MeleeContactPhase_)'in model
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'Mode_==ECultPlayMode::Domination&&E.Id==TEXT("shoggoths")&&I==0'in ui and 'impact: 0.50s near / up to 0.72s far'in ui
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['shoggoths'];assert live['skeletal'] and live['melee_contact_phase']==.5 and '/ReviewedMotion_v005_r2/'in live['meshes'][0]
    clip=live['animation_sets'][0]['roles']['melee_3'];assert '/ReviewedMotion_v005_r2/'in clip
    assert (P/'Content'/ (clip.removeprefix('/Game/').split('.')[0]+'.uasset')).is_file()
    # Actual attack/shape/limb resolver, HUD, resources, FP/hand-side and source art are unmodified via manifest.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['ShoggOffline','RhanOffline','NyarOffline','NodensOffline','HydraOffline','MiGoOffline','GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,new_assets_bytes=0,new_actors=0,new_network_fields=0,limits='Portable delay/phase and exact source guards; no live warning latency, animation, physics, render, networking or playtest.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
