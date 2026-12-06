"""Fossil Veil accepted snapshot, unchanged shield collision/budget and static Q pose."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/RhanTegothRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultKitRuntime.cpp','CultChaosShield.cpp','CultChaosShield.h','CultCombatGesture.cpp','CultCharacterSelectWidget.cpp'},changed
    runtime=(D/'CultKitRuntime.cpp').read_text();old=(W/'before_CultKitRuntime.cpp').read_text(encoding='utf-8-sig')
    hook='  if(!Shell&&Def.id=="rhan_tegoth"&&Slot==0&&S.id=="fossil_veil") Shield->ConfigureFossilVeil(Area.Center);\n'
    assert hook in runtime and runtime.replace(hook,'')==old
    assert runtime.index('Shield->Initialize')<runtime.index('Shield->ConfigureFossilVeil')<runtime.index('Shield->FinishSpawning')
    code=(D/'CultChaosShield.cpp').read_text();oldshield=(W/'before_CultChaosShield.cpp').read_text(encoding='utf-8-sig')
    for a,b in [('void ACultChaosShield::Initialize','void ACultChaosShield::ConfigureFossilVeil'),('void ACultChaosShield::Absorb','void ACultChaosShield::UpdateAppearance')]:
        original_b='void ACultChaosShield::MakeShell'if 'Initialize'in a else b
        assert code.split(a,1)[1].split(b,1)[0]==oldshield.split(a,1)[1].split(original_b,1)[0]
    assert code.split('ACultChaosShield::ACultChaosShield()',1)[1].split('void ACultChaosShield::Initialize',1)[0]==oldshield.split('ACultChaosShield::ACultChaosShield()',1)[1].split('void ACultChaosShield::Initialize',1)[0]
    for token in ['!HasAuthority()||HasActorBegunPlay()||FossilVariant||SolidShell','Pawn->GetCharacterId()!=TEXT("rhan_tegoth")','ECultPlayMode::Domination','Match->CanAct(Pawn)','Pawn->FeetLocation()','FVector::Dist2D(Feet,Ground),Ground.Z-Feet.Z','SetLifeSpan(CultRhan::Seconds(Lifetime,FossilVariant))','DOREPLIFETIME_CONDITION(ACultChaosShield,FossilVariant,COND_InitialOnly)','if(FossilVariant==1)','same strips/triangles']:
        assert token in code,token
    header=(P/'Source/CultUlhu/Public/CultChaosShield.h').read_text();assert 'static constexpr float Lifetime=10.f'in header
    assert 'FossilVariant=0'in header and 'ReplicatedUsing=UpdateAppearance'in header
    assert code.count('FossilVariant=uint8(')==1
    gesture=(D/'CultCombatGesture.cpp').read_text();assert 'Domination&&CharacterId_==TEXT("rhan_tegoth")&&Motion.Move==CultAttackMotion::EMove::Q&&Motion.Contact==0'in gesture
    assert 'CultRhan::Hunker(Age,Motion.Duration)'in gesture and 'Cast<UStaticMeshComponent>(Parts_[Index])'in gesture
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'Mode_==ECultPlayMode::Domination&&E.Id==TEXT("rhan_tegoth")&&I==0'in ui and 'near bars 12s / far chevrons 7.5s'in ui
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['rhan_tegoth'];assert not live.get('skeletal') and 'SM_RhanSpider'in live['meshes'][0]
    # FP, assets, authored model/locomotion, attacks, profiles/resources and previous hero sources unchanged by manifest.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['RhanOffline','NyarOffline','NodensOffline','HydraOffline','MiGoOffline','GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,mesh_resources=dict(default_strips=25,near_strips=25,far_strips=25,triangles_each=50,new_sections=0,new_assets_bytes=0),limits='Portable distance/height/lifetime/pose and source gates only; no live placement, damage, glyph rendering or networking test.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
