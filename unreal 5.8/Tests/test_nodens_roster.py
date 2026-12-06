"""Nodens presentation fallback: preserve free F and all actual hit/resource paths."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/NodensRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultKitSpatial.cpp','CultCombatGesture.cpp','CultCharacterSelectWidget.cpp'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text();old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    a='bool FCultKitRuntime::LaunchSpatial';b=' const float Contact=Kind==Shape::Sweep?'
    assert spatial.split(a,1)[1].split(b,1)[0]==old.split(a,1)[1].split(b,1)[0]
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    for token in ['Owner->HasAuthority()&&Def.id=="nodens"&&Slot==1&&Id=="hunters_wake"&&Kind==Shape::GroundDisk&&Match&&Match->Mode()==ECultPlayMode::Domination','GetCurrentAcceleration().GetSafeNormal2D()','Movement->IsMovingOnGround()','Owner->IsDashing()','FVector::DotProduct(Velocity,ToAim)','FVector::DotProduct(Intent,Velocity)','Contact,Contact+Recovery,CosmeticVariant']:
        assert token in spatial,token
    runtime=(D/'CultKitRuntime.cpp').read_text();cast=runtime.split('bool FCultKitRuntime::Cast(int Slot)',1)[1].split('void FCultKitRuntime::',1)[0]
    assert 'staminaCost'not in cast and 'SpendStamina'not in cast and 'Stamina.value'not in cast
    resources=(D/'CultKitRuntime.h').read_text();assert 'bool SpendStamina(float Amount)'in resources
    assert 'RestoreStamina'not in resources and 'RefundStamina'not in resources
    gesture=(D/'CultCombatGesture.cpp').read_text();assert 'Domination&&CharacterId_==TEXT("nodens")&&Motion.Move==CultAttackMotion::EMove::F'in gesture
    assert 'CultNodens::Wake(Age,Motion.Contact,Motion.Duration)'in gesture and 'Motion.Variant==1?1.25f:1.f'in gesture
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'Mode_==ECultPlayMode::Domination&&E.Id==TEXT("nodens")&&I==1'in ui and 'aimed eruption / 0.5s impact'in ui
    assert 'refund'not in ui.lower()
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['nodens'];assert live['skeletal'] and '/AirborneV2/SK_NodensProcession'in live['meshes'][0]
    model=(D/'CultCharacterModel.cpp').read_text();assert 'S->GetBoneIndex(TEXT("Pegasus_1_Wing"))'in model and 'if(AirborneProcession) Desired=AnimationFor(*S,TEXT("idle"))'in model
    for token in ['FlightBank_=FMath::FInterpTo(FlightBank_','Visual.Roll=FlightBank_','const float Next=Procession?9.f+FMath::Sin(Elapsed_*1.7f)*6.f']:
        assert token in model
    # Entire model, FP, Pawn, runtime/resources, attacks and earlier hero code byte-identical via manifest.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['NodensOffline','HydraOffline','MiGoOffline','GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,refund_implemented=False,blocker='Live Cast/CommitAbility do not debit the metadata 30 stamina; no atomic capped refund API. Preserve free abilities, no resource edits.',limits='Portable cosmetic direction/pose and exact source guards; no refund or live hit/resource/network/visual test.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
