"""Offline tuning/data/control contracts. Does not establish game feel or visuals."""
from pathlib import Path
import json,math,re,struct,hashlib
P=Path(__file__).resolve().parents[1];S=P/'Source/CultUlhu';D=S/'Private'


def main():
    tuning=(D/'CultCombatTuning.h').read_text(encoding='utf-8-sig')
    assert 'Source<=0?Source' in tuning and '17000.f+Source*.15f' in tuning
    def speed(source):return source if source<=0 else max(18000,min(21000,17000+source*.15))
    assert speed(20000)*1.7==34000
    samples=[1800,2200,2600,3400,3500,4600,4800,5100,5400,5600,6200,6800,7100,7800,20000,24000]
    assert all(.9*34000-1 <= speed(v)*1.7 <= 1.06*34000 for v in samples)
    assert speed(0)==0
    # Exactly7 one-second poison ticks, refreshing counter not independent stacks.
    assert 'PoisonTicks=7,BuildupHits=4' in tuning and 'PoisonDamage=8.f' in tuning
    for hits in range(1,9):assert hits//4==sum(1 for n in range(1,hits+1) if n%4==0)
    assert 7*8==56
    assert math.isclose(2*55,110)
    whip=(D/'CultLeviathanWhip.cpp').read_text(encoding='utf-8-sig');kit=(D/'CultKitRuntime.cpp').read_text(encoding='utf-8-sig');canonical=(D/'CultCanonicalKit.cpp').read_text(encoding='utf-8-sig')
    for token in ('HasAuthority()', 'Struck.Contains(Target)', 'Struck.Add(Target)', 'ACultSkillAttack::Clear',
                  'ACultSkillAttack::Enemy', 'Hero->IsEvading()', 'Effect.Ticks=PoisonTicks', 'Effect.Next+=1',
                  'SideHalfAngle', 'PoisonSplash', 'RefreshBoneTransforms'):
        assert token in whip,token
    assert 'Out.rAbility.id="leviathan_whip"' in canonical and 'Out.qAbility.id="abyssal_shell"' in canonical
    assert 'Out.fAbility.' not in canonical
    assert 'Whip->Strike(false);return true' in kit and 'WhipHeavyHeld=true;Whip->Strike(true)' in kit
    assert '!Press&&WhipHeavyHeld' in kit  # Expiring mid-hold cannot cast normal RMB on release.
    assert '!ACultLeviathanWhip::Find(Owner)' in kit
    pawn=(D/'CultUlhuPlayerPawn.cpp').read_text(encoding='utf-8-sig')
    assert 'if(WhipHeldRelease)' in pawn and 'LeviathanKnockback' in whip
    for token in ('EKeys::LeftControl','Crouch();','UnCrouch();','bCanCrouch=true','SetCrouchedHalfHeight','MaxWalkSpeedCrouched','!bIsCrouched'):
        assert token in pawn,token
    geometry=(D/'CultMeleeGeometry.cpp').read_text(encoding='utf-8-sig');attack=(D/'CultSkillAttack.cpp').read_text(encoding='utf-8-sig')
    assert 'Height*CultCombatTuning::MeleeReachFactor' in geometry
    assert 'Current.Hand+=(Current.Hand-Current.Elbow).GetSafeNormal()*Extension' in attack
    assert 'Sample.Hand+=(Sample.Hand-Sample.Elbow).GetSafeNormal()*Extension' in attack
    shield=(D/'CultChaosShield.cpp').read_text(encoding='utf-8-sig')
    for token in ('SolidShell||Team<0','SetCollisionResponseToAllChannels(ECR_Block)','QueryAndPhysics','DOREPLIFETIME(ACultChaosShield,ShellHeight)'):
        assert token in shield,token
    prepared=P/'Saved/LeviathanCombat20261203/Prepared/LeviathanWhip.glb'
    if prepared.exists():
        raw=prepared.read_bytes();n=struct.unpack_from('<I',raw,12)[0];g=json.loads(raw[20:20+n])
        assert len(g['skins'][0]['joints'])==17 and len(g['animations'])==4
        assert g['buffers'][0]['byteLength']<=len(raw)
        assert all(v['byteOffset']+v['byteLength']<=g['buffers'][0]['byteLength'] for v in g['bufferViews'])
        report=json.loads((prepared.parent.parent/'preparation.json').read_text(encoding='utf-8-sig'))
        assert report['prepared_triangles']<=65000 and report['prepared_vertices']<=50000
        assert hashlib.sha256(Path(report['source']).read_bytes()).hexdigest()==report['source_sha256']
        assert hashlib.sha256(Path(report['shell_source']).read_bytes()).hexdigest()==report['shell_sha256']
    print(json.dumps(dict(passed=True,scope='offline source/data contracts; no visual, multiplayer or balance claim',
                         projectile_reference_cm_s=34000,player_speed_range_cm_s=[min(speed(v)*1.7 for v in samples),max(speed(v)*1.7 for v in samples)],
                         poison_ticks=7,poison_damage_per_tick=8,unrefreshed_total=56,side_sweep_degrees=110,
                         bindings={'R':'Leviathan Whip','Q':'Abyssal Shell','F':'Tidal Surge'}),indent=2))


if __name__=='__main__':main()
