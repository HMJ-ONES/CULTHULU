"""Practice drill policy, offline gating and preservation checks; no UE launch."""
from pathlib import Path
import difflib,hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/TrialDeep20261205'


def main():
    old=json.loads((W/'protected_before.json').read_text())
    changed=[f for f,h in old.items()if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    assert {Path(f).name for f in changed}=={'CultMatchHUD.cpp','CultMatchState.h'},changed
    content=json.loads((W/'content_before.json').read_text())
    assert content=={str(f.relative_to(P)):[f.stat().st_size,f.stat().st_mtime_ns]for f in (P/'Content').rglob('*')if f.is_file()}
    hud=(D/'CultMatchHUD.cpp').read_text(encoding='utf-8-sig')
    before=(W/'before_CultMatchHUD.cpp').read_text(encoding='utf-8-sig')
    assert hud.split(' // Always-visible tactical map',1)[1]==before.split(' // Always-visible tactical map',1)[1]
    assert hud.split(' // One Domination phase owner',1)[0].split('void ACultMatchDirector::Draw',1)[1]==before.split(' // One Domination phase owner',1)[0].split('void ACultMatchDirector::Draw',1)[1]
    for guard in ['GetNetMode()==NM_Standalone','GI->RoomAction==ECultRoomAction::None&&!GI->RoomHosting&&!GI->HostedRoomLobby',
                  'GI->SelectedMode==ECultPlayMode::Domination','TrialInput.Domination=Mode()==ECultPlayMode::Domination',
                  'TrialInput.Enabled=PracticeTrialEnabled.GetValueOnGameThread()!=0','TrialInput.Inside=InsideCapture(TrialFeet)',
                  'IsMovingOnGround()','TrialInput.Eligible()&&!TrialInput.Blocked','LocalPC->WasInputKeyJustPressed(EKeys::K)',
                  'View.Expanded||ThreatPanel.Bounds.bIsValid||RitualBeat!=CultRitual::EBeat::None',
                  '(!LegacyNotice.IsEmpty()&&!RitualLegacy)','ObjectiveAlert=FBox2D']:
        assert guard in hud,guard
    engine=Path('C:/Program Files/Epic Games/UE_5.8/Engine/Source/Runtime/Engine/Classes/GameFramework/PlayerController.h')
    assert 'ENGINE_API bool WasInputKeyJustPressed(FKey Key) const;'in engine.read_text(encoding='utf-8-sig')
    assert 'IsInputKeyJustPressed'not in hud
    # Exact entry and geometry anchors, not a new menu or inferred listen host.
    room=(D/'UI/CultRoomMenuWidget.cpp').read_text(encoding='utf-8-sig')
    assert 'TEXT("PRACTICE / OFFLINE")'in room and 'BeginRoomAction(ECultRoomAction::None)'in room
    route=(P/'Source/CultUlhu/Public/CultDominationRoute.h').read_text(encoding='utf-8-sig')
    assert 'FVector(Home*9000,Side*5000,0)'in route
    art=(D/'CultDominationArt.cpp').read_text(encoding='utf-8-sig')
    for prefix in ['CATACOMB','CRYPT ENTRANCE','HIGH WALK','OVERLOOK','RAMP']:
        assert prefix in art and prefix in hud
    trial=(D/'CultPracticeTrial.h').read_text()
    for forbidden in ['ConsoleCommand','Server','Teleport','Hurt(','SetActor','SaveGame','BotThink']:
        assert forbidden not in trial
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['TrialDeepOffline','RitualArcOffline']:
        exe=W/(name+'.exe')
        run=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60)
        assert run.returncode==0,run.stdout+run.stderr
        run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert run.returncode==0,run.stdout+run.stderr
        reports[name]=json.loads(run.stdout)
    result=dict(passed=True,native=reports,existing_files_guarded=len(old),content_files_preserved=len(content),changed=changed,
                limits='Portable player-drill and ritual models/source contracts only. No actual player input, route traversal, rendered panels or multiplayer session.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2))
    for name in ['CultMatchHUD.cpp','CultMatchState.h']:
        a=(W/('before_'+name)).read_text(encoding='utf-8-sig');b=(D/name).read_text(encoding='utf-8-sig')
        (W/(name+'.diff')).write_text(''.join(difflib.unified_diff(a.splitlines(True),b.splitlines(True))))
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
