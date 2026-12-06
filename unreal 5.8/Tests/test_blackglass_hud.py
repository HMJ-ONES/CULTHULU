"""Focused source guards plus actual portable C++ layout/cache tests.
Writes only this pass's Saved folder; never starts Unreal or a game.
"""
from pathlib import Path
import difflib,hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];W=P/'Saved/BlackglassHUD20261205';D=P/'Source/CultUlhu/Private'


def main():
    code=(D/'CultMatchHUD.cpp').read_text(encoding='utf-8-sig');cache=(D/'CultDominationMapCache.h').read_text(encoding='utf-8-sig')
    old=(W/'before_CultMatchHUD.cpp').read_text(encoding='utf-8-sig')
    # Preserve whole blocks that own information/visibility and DOTGOO behavior.
    for start,end in [('FBox2D ObjectiveAlert','// Always-visible tactical map'),
                      ('for(TActorIterator<AActor> It(GetWorld());It;++It)',' if(State_->Moba) for(int Lane'),
                      (' if(!State_->Moba) {',' for(auto& U:State_->Units)'),
                      (' if(P->GetHealth()>0) {',' if(State_->Moba) for(const auto& R:'),
                      (' if(State_->Moba) for(const auto& R:',' const float Feed'),
                      (' if(!IsOver()&&!IsPaused()&&!P->StatsVisible()) {',' FBox2D GoalBounds')]:
        assert old.split(start,1)[1].split(end,1)[0]==code.split(start,1)[1].split(end,1)[0],start
    assert old.split(' FBox2D GoalBounds',1)[1]==code.split(' FBox2D GoalBounds',1)[1]
    for guard in ['if(!(View.Expanded&&ThreatPanel.Bounds.bIsValid))','if(View.ShowHint&&!ThreatPanel.Bounds.bIsValid)',
                  'if(F.Pawn.IsValid()&&F.Respawn<=0)','if(!View.Guidance&&!View.Expanded)','if(!Compact)',
                  'if(U.IsValid()&&U->Health>0)']:
        assert guard in old and guard in code,guard
    assert 'Blackglass=State_->Capture!=nullptr&&State_->Moba==nullptr'in code
    assert 'else for(TActorIterator<AActor>'in code and 'CultDominationMap::Bounds(GetWorld(),this)'in code
    assert 'Fighters'in code and 'Fighters'not in cache and 'State_'not in cache
    for token in ['!A->IsA<APawn>()&&!A->IsA<ACultMatchUnit>()','Pending.Reset()',
                  'AddOnActorSpawnedHandler','AddOnActorDestroyedHandler','AddOnPostRegisterAllActorComponentsHandler',
                  'OnLevelsChanged().AddSP','TransformUpdated.AddSP','ClearWatches()',
                  'RemoveOnActorSpawnedHandler','RemoveOnActorDestroyedHandler','Policy.NeedsRefresh(Key)',
                  'Policy.Commit(Key)','TMap<TWeakObjectPtr<UWorld>,TSharedPtr<FCache>>']:
        assert token in cache,token
    # The sole actor enumeration is after the warm-return and cannot execute on
    # unchanged frames. Per-frame eligibility stays collision/max-Z based.
    assert cache.count('TActorIterator')==1 and cache.index('if(!Policy.NeedsRefresh(Key)) return Pieces;')<cache.index('for(TActorIterator')
    assert 'Source->GetCollisionEnabled()==ECollisionEnabled::NoCollision||Piece.Bounds.Max.Z<0'in code
    assert 'LoadObject<'not in code and 'SetGamePaused'not in code
    # Use the installed native compiler only for this tiny offline test target.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');version='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(v)for v in [vc/'include',sdk/'Include'/version/'ucrt',sdk/'Include'/version/'shared',sdk/'Include'/version/'um']),
             LIB=';'.join(str(v)for v in [vc/'lib/x64',sdk/'Lib'/version/'ucrt/x64',sdk/'Lib'/version/'um/x64']))
    cl=vc/'bin/Hostx64/x64/cl.exe';target=W/'blackglass_offline.exe'
    args=[str(cl),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests/BlackglassHUDOffline.cpp'),'/Fe:'+str(target),'/Fo:'+str(W/'blackglass_offline.obj')]
    result=subprocess.run(args,cwd=P,env=env,capture_output=True,text=True,timeout=60)
    (W/'offline_compile.log').write_text(result.stdout+result.stderr,encoding='utf-8');assert result.returncode==0,result.stdout+result.stderr
    run=subprocess.run([str(target)],capture_output=True,text=True,timeout=10);assert run.returncode==0,run.stdout+run.stderr
    native=json.loads(run.stdout)
    protected=json.loads((W/'protected_before.json').read_text());changed=[]
    for path,digest in protected.items():
        if hashlib.sha256((P/path).read_bytes()).hexdigest()!=digest:changed.append(path)
    assert set(changed)=={'Source\\CultUlhu\\Private\\CultMatchHUD.cpp','Tests\\test_drowned_crown.py'},changed
    before=json.loads((W/'content_before.json').read_text());after={str(f.relative_to(P)):[f.stat().st_size,f.stat().st_mtime_ns]for f in (P/'Content').rglob('*')if f.is_file()};assert before==after
    result=dict(passed=True,native=native,guarded_blocks=7,content_files_preserved=len(before),source_files_changed=changed,
                limits='Offline layout/cache policy and source behavior guards. No native world travel, actual font render, visual contrast, observer session or FPS validation.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
    (W/'hud.diff').write_text(''.join(difflib.unified_diff(old.splitlines(True),code.splitlines(True),fromfile='before/CultMatchHUD.cpp',tofile='after/CultMatchHUD.cpp')),encoding='utf-8')
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
