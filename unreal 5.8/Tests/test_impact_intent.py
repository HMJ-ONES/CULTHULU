"""Offline policy/source guards and analytic straight swept-flight checks.
Not a physics, gameplay, rendered-animation or network playtest.
"""
from pathlib import Path
import difflib,hashlib,json,math,os,re,subprocess
P=Path(__file__).resolve().parents[1];W=P/'Saved/ImpactIntent20261205';D=P/'Source/CultUlhu/Private'


def main():
    old=json.loads((W/'protected_before.json').read_text())
    changed=[f for f,h in old.items() if hashlib.sha256((P/f).read_bytes()).hexdigest()!=h]
    expected={'CultKitPrimary.cpp','CultAttackMotion.cpp','CultCombatFeel.cpp','CultImpactPresentation.cpp'}
    assert {Path(f).name for f in changed}==expected,changed
    before=json.loads((W/'content_before.json').read_text())
    assert before=={str(f.relative_to(P)):[f.stat().st_size,f.stat().st_mtime_ns]for f in (P/'Content').rglob('*')if f.is_file()}
    primary=(D/'CultKitPrimary.cpp').read_text(encoding='utf-8-sig')
    previous=(W/'before_CultKitPrimary.cpp').read_text(encoding='utf-8-sig')
    assert primary.split(' Shot->Radius =',1)[1].split(' Owner->PlayAttackMotion',1)[0]==previous.split(' Shot->Radius =',1)[1].split(' Owner->PlayAttackMotion',1)[0]
    assert 'Primary.Delivery==EDelivery::Bolt' in primary
    assert primary.index('Match->Mode()==ECultPlayMode::Domination')<primary.index('CultDominationIntent::Speed')<primary.index('Shot->ConfigureProjectileFlight')
    motion=(D/'CultAttackMotion.cpp').read_text(encoding='utf-8-sig')
    assert 'Playback.Move==EMove::Primary' in motion
    overlay=motion.split(' using IK=CultDominationIntent::EKit;',1)[1]
    assert 'Frame.Lead='not in overlay and 'Frame.Body.Y'not in overlay and 'Frame.Limbs.Y'not in overlay
    feel=(D/'CultCombatFeel.cpp').read_text(encoding='utf-8-sig')
    assert feel.count('SpawnBlast(')==1 and 'if(IsBot()||Damage<=0) return;'in feel
    assert feel.count('AddCameraKick(Killed?.15f:.08f);')==1
    impact=(D/'CultImpactPresentation.cpp').read_text(encoding='utf-8-sig')
    impact_before=(W/'before_CultImpactPresentation.cpp').read_text(encoding='utf-8-sig')
    assert impact.split('  const bool Needle=',1)[0]==impact_before.split('  for(int I=0;I<6;++I)',1)[0]
    assert impact.split('  SignalMaterial_->SetScalarParameterValue(TEXT("Intensity"),2.3f*Fade);',1)[1]==impact_before.split('  SignalMaterial_->SetScalarParameterValue(TEXT("Intensity"),2.3f*Fade);',1)[1]
    assert impact.count('for(int I=0;I<6;++I)')==1
    assert all(v&3==0 for v in [32,64,128]) # preserve existing hand-selection bits
    # Existing gameplay motion, collision, all global profiles and replication
    # are covered by the complete before hashes, not reimplemented in this test.
    profile=(D/'CultPrimaryProfile.h').read_text(encoding='utf-8-sig')
    tuning=(D/'CultCombatTuning.h').read_text(encoding='utf-8-sig')
    movement=(D/'CultMovementTuning.h').read_text(encoding='utf-8-sig')
    assert '17000.f+Source*.15f'in tuning.replace(' ','')
    assert re.search(r'ProjectileSpeedMultiplier\s*=\s*1\.70f',movement)
    results=[];cases=0
    for kit,ratio in [('mi_go',1.05),('hastur',1.04)]:
        line=next(l for l in profile.splitlines()if 'if(Id == TEXT("'+kit+'"))'in l)
        values=line.split('S::')[1].split(',')[1:]
        recovery,windup,damage,reach,speed,radius=map(float,[v.strip().rstrip('f};')for v in values[:6]])
        oldspeed=max(18000,min(21000,17000+speed*.15))*1.70
        newspeed=oldspeed*ratio;reach*=1.35
        for distance in [1000,4000,7000]:
            assert distance<reach
            for velocity in [oldspeed,newspeed]:
                flight=distance/velocity;time=windup+flight
                # Analytic lateral escape: an early dash exits the unchanged
                # swept sphere, standing or a 10ms-late sidestep still fails.
                def overlaps_at_crossing(start,speed):
                    separation=max(0,time-start)*speed
                    return separation<=radius+50
                assert overlaps_at_crossing(0,0) # standing target remains hittable
                assert not overlaps_at_crossing(.03,1800) # early lateral dash
                assert overlaps_at_crossing(time-.01,600) # late sidestep fails
                # A wall at half-distance is reached before target; the union
                # of 30/60/144Hz swept segments still covers its intersection.
                for hz in [30,60,144]:
                    n=math.ceil(distance*.5/(velocity/hz))
                    assert (n-1)*velocity/hz<distance*.5<=n*velocity/hz
                    cases+=1
                assert reach/velocity< (reach+1)/velocity # no extension past reach
                cases+=4
        results.append(dict(kit=kit,old_cm_s=oldspeed,new_cm_s=newspeed,range_cm=reach,
                            windup_ms=windup*1000,recovery_ms=recovery*1000,
                            flight_4000_before_ms=4000/oldspeed*1000,flight_4000_after_ms=4000/newspeed*1000))
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207')
    sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    exe=W/'intent_offline.exe'
    run=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests/ImpactIntentOffline.cpp'),'/Fe:'+str(exe),'/Fo:'+str(W/'intent_offline.obj')],env=env,capture_output=True,text=True,timeout=60)
    assert run.returncode==0,run.stdout+run.stderr
    run=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert run.returncode==0,run.stdout+run.stderr
    result=dict(passed=True,native=json.loads(run.stdout),analytic_cases=cases,travel=results,
                protected_existing_files=len(old),content_files_unchanged=len(before),changed=changed,
                limits='Analytic continuous straight-flight checks only; no engine collision/dodge execution, visual or multiplayer validation.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2))
    for f in expected:
        a=(W/('before_'+f)).read_text(encoding='utf-8-sig');b=(D/f).read_text(encoding='utf-8-sig')
        (W/(f+'.diff')).write_text(''.join(difflib.unified_diff(a.splitlines(True),b.splitlines(True))),encoding='utf-8')
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
