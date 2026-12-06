"""Shub presentation fallback: preserve actual Domination area-strike route."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/ShubNiggurathRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultCombatGesture.cpp','CultCharacterSelectWidget.cpp'},changed
    runtime=(D/'CultKitRuntime.cpp').read_text()
    assert 'M->Mode()==ECultPlayMode::Domination&&S.effectKind=="summon"'in runtime
    assert 'auto Surge=S; Surge.effectKind="domination_summon"'in runtime
    assert runtime.index('if(!LaunchSpatial(Surge,Slot,Area.Center))')<runtime.index('TArray<FVector> SummonPoints')
    for token in ['Count+int(S.effectPower)>512','for(int Try=0;Try<24;++Try)','H.ImpactNormal.Z>.65f','SummonPoints[I]+FVector(0,0,100)','Unit->SetOwner(Owner)','Unit->SummonTo(Owner->GetFaction())','Def.id=="shub_niggurath"?37.5f:30.f','Unit->SetAttackOrder(true)','EEvent::Arrival),SummonPoints[I]']:
        assert token in runtime,token
    core=(P.parent/'src/combat/KitCaster.cpp').read_text();assert core.count('r.summons.emplace_back(')==1
    assert 'const int n = static_cast<int>(spell.effectPower)'in core
    # Current single-result count matches original planned count; no unsafe global indexing rewrite.
    spatial=(D/'CultKitSpatial.cpp').read_text();assert 'S.effectKind=="domination_summon"'in spatial
    assert 'Delay=Slot==2?.85f:.55f; Life=.06f; Radius=170.f'in spatial
    gesture=(D/'CultCombatGesture.cpp').read_text()
    for token in ['Domination&&CharacterId_==TEXT("shub_niggurath")&&Motion.Move==CultAttackMotion::EMove::Q&&Motion.Contact>0','CultShub::Trunk(Age,Motion.Contact,Motion.Duration)','Cast<UStaticMeshComponent>(Parts_[Index])']:
        assert token in gesture,token
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'Mode_==ECultPlayMode::Domination&&E.Id==TEXT("shub_niggurath")&&I==0'in ui and 'marked brood eruption / 0.55s impact'in ui
    assert 'Young emerge in a wedge'not in ui
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['shub_niggurath'];assert not live.get('skeletal') and len(live['meshes'])==1 and '/Imports/h84ffafb2c187/'in live['meshes'][0]
    # Full summon planner, collision/ownership/arrival, R/other modes, profiles, attack/FP/registry/resources unchanged via manifest.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['ShubOffline','ShoggOffline','RhanOffline','NyarOffline','NodensOffline','HydraOffline','MiGoOffline','GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,wedge_implemented=False,blocker='Domination summon spells return through domination_summon area strike before the three-young planner; preserving current route requires presentation-only fallback.',not_run=['No wedge candidate/rotation/floor/separation tests: no wedge gameplay implemented','No live summon, arrival, collision, render or network check'],limits='Portable trunk pose and exact source route/unchanged-planner guards only.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
