"""Portable phase policy plus source/wire/scope guards; no Unreal launch."""
from pathlib import Path
import difflib,hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/RitualBrink20261205'


def main():
    old=json.loads((W/'protected_before.json').read_text())
    changed=[f for f,h in old.items()if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    assert {Path(f).name for f in changed}=={'CultMatchHUD.cpp','CultMatchState.h','CultMatchNetwork.cpp'},changed
    content=json.loads((W/'content_before.json').read_text())
    assert content=={str(f.relative_to(P)):[f.stat().st_size,f.stat().st_mtime_ns]for f in (P/'Content').rglob('*')if f.is_file()}
    net=(D/'CultMatchNetwork.cpp').read_text(encoding='utf-8-sig')
    before_net=(W/'before_CultMatchNetwork.cpp').read_text(encoding='utf-8-sig')
    assert net.replace(' S.RitualSnapshotAt=M->GetWorld()->GetTimeSeconds();','')==before_net
    hud=(D/'CultMatchHUD.cpp').read_text(encoding='utf-8-sig')
    before=(W/'before_CultMatchHUD.cpp').read_text(encoding='utf-8-sig')
    # Existing tactical glyphs, map/cache, wards, projection, labels, scoreboard
    # input and result buttons stay intact. Only phase integration/header accent.
    for start,end in [('// Always-visible tactical map',' if(P->StatsVisible()||IsOver()||IsPaused())'),
                      ('  Text(TEXT("ENTITY")','\n  } else {')]:
        assert hud.split(start,1)[1].split(end,1)[0]==before.split(start,1)[1].split(end,1)[0],start
    for token in ['!View.Expanded&&!ThreatPanel.Bounds.bIsValid','ObjectiveAlert=FBox2D',
                  'Mode()==ECultPlayMode::Domination,RitualReady,Contested(),Overtime(),IsOver(),Elapsed(),Warmup()',
                  'RitualNow-State_->RitualSnapshotAt<=3','!IsOver()&&!IsPaused()&&!P->StatsVisible()',
                  'RitualBeat==CultRitual::EBeat::Result','State_->Ritual.Observe']:
        assert token in hud,token
    assert hud.count('State_->Ritual.Observe')==1
    assert hud.index('State_->Ritual.Observe')<hud.index('const auto& View=HUD->Presentation()')
    assert 'PlayCultCombatCue'not in hud and 'AddCameraKick'not in hud
    # Compiled native test exercises the actual header used by the HUD, not a
    # separate Python reimplementation of event behavior.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    exe=W/'ritual_offline.exe'
    run=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests/RitualArcOffline.cpp'),'/Fe:'+str(exe),'/Fo:'+str(W/'ritual_offline.obj')],env=env,capture_output=True,text=True,timeout=60)
    (W/'offline_compile.log').write_text(run.stdout+run.stderr);assert run.returncode==0,run.stdout+run.stderr
    run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert run.returncode==0,run.stdout+run.stderr
    result=dict(passed=True,native=json.loads(run.stdout),existing_files_guarded=len(old),content_files_preserved=len(content),changed=changed,wire_format_unchanged=True,
                limits='Portable host/guest truth model and static source guards; no rendered HUD, live networking, audio or FPS test.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2))
    for name in ['CultMatchHUD.cpp','CultMatchState.h','CultMatchNetwork.cpp']:
        a=(W/('before_'+name)).read_text(encoding='utf-8-sig');b=(D/name).read_text(encoding='utf-8-sig')
        (W/(name+'.diff')).write_text(''.join(difflib.unified_diff(a.splitlines(True),b.splitlines(True))))
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
