"""Borrowed Face cosmetic lifetime/clock contracts and untouched gameplay guards."""
from pathlib import Path
import hashlib,json,os,subprocess
P=Path(__file__).resolve().parents[1];D=P/'Source/CultUlhu/Private';W=P/'Saved/NyarlathotepRoster20261206'
def main():
    before=json.loads((W/'before.json').read_text());changed=[r for r,h in before.items()if hashlib.sha256((P/r).read_bytes()).hexdigest()!=h]
    assert {Path(r).name for r in changed}=={'CultKitSpatial.cpp','CultCharacterModel.cpp','CultCharacterSelectWidget.cpp'},changed
    spatial=(D/'CultKitSpatial.cpp').read_text();old=(W/'before_CultKitSpatial.cpp').read_text(encoding='utf-8-sig')
    assert spatial.split('void FCultKitRuntime::ResolveSpatial',1)[1]==old.split('void FCultKitRuntime::ResolveSpatial',1)[1]
    expected='  if(Def.id=="nyarlathotep"&&Slot==1&&Id=="borrowed_face"&&Kind==Shape::GroundDisk) ACultBorrowedFace::Spawn(Owner,A,Origin,Delay,Life);\n'
    assert expected in spatial
    # Entire existing spatial implementation except include and spawn hook is unchanged.
    assert spatial.replace('#include "CultBorrowedFace.h"\n','').replace(expected,'')==old
    code=(D/'CultBorrowedFace.cpp').read_text();header=(D/'CultBorrowedFace.h').read_text()
    for token in ['Pawn->HasAuthority()','ECultPlayMode::Domination','Match->CanAct(Pawn)','It->Source==Pawn','It->Destroy()','Face->Attack=Parent','GetServerWorldTimeSeconds()','COND_InitialOnly','SetReplicateMovement(false)','bNetUseOwnerRelevancy=true','SetActorEnableCollision(false)','CopyPoseFromSkeletalComponent(Skin)','SetComponentTickEnabled(false)','SetGenerateOverlapEvents(false)','SetCanEverAffectNavigation(false)','SetCastShadow(false)','SetRenderCustomDepth(false)','Base->bDisableDepthTest','BLEND_Additive','Base->bUsedWithSkeletalMesh','/nyarlathotep/ReviewedMotion_v005/','Lod.GetNumVertices()>20000','Lod.GetTotalFaces()>30000','Lod.RenderSections.Num()>8','IsValid(Attack)','!Source->MatchDead()','!Match->IsOver()','CultNyar::Fresh(Now,ContactAt)','NM_DedicatedServer']:
        assert token in code,token
    for bad in ['ResolveSkillHit','Hurt(','ReceiveDamage','SetActorHiddenInGame','Stamina','SetTimer','Nameplate','TargetFilter']:
        assert bad not in code,bad
    assert 'class ACultBorrowedFace : public AActor'in header
    assert code.count('CopyPoseFromSkeletalComponent(')==1
    model=(D/'CultCharacterModel.cpp').read_text();assert 'ClipRole==TEXT("nyarla_face")) SourceRole=TEXT("taunt")'in model
    assert 'CharacterId_==TEXT("nyarlathotep")&&DagonMatch&&DagonMatch->Mode()==ECultPlayMode::Domination&&Overlay&&Now<ActionUntil_&&Playback.Move==Move::F'in model
    assert 'CultNyar::Phase(Progress,Contact)'in model
    live=json.loads((P/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']['nyarlathotep'];assert live['skeletal'] and live['melee_contact_phase']==.48 and '/ReviewedMotion_v005/'in live['meshes'][0]
    assert 'taunt'in live['animation_sets'][0]['roles']
    for path in ['Content/CultUlhu/Materials/M_CompetitiveTeamRim.uasset','Content/CultUlhu/Characters/nyarlathotep/ReviewedMotion_v005/SK_nyarlathotep_v005.uasset']:assert (P/path).is_file()
    ui=(D/'UI/CultCharacterSelectWidget.cpp').read_text();assert 'Mode_==ECultPlayMode::Domination&&E.Id==TEXT("nyarlathotep")&&I==1'in ui and 'spectral feint / real marked eruption'in ui
    # Pawn, resources, SkillAttack/real warnings/impact FX, profiles, FP and prior hero code byte-identical via baseline.
    vc=Path('C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Tools/MSVC/14.44.35207');sdk=Path('C:/Program Files (x86)/Windows Kits/10');v='10.0.26100.0'
    env=dict(os.environ,INCLUDE=';'.join(str(x)for x in [vc/'include',sdk/'Include'/v/'ucrt',sdk/'Include'/v/'shared',sdk/'Include'/v/'um']),LIB=';'.join(str(x)for x in [vc/'lib/x64',sdk/'Lib'/v/'ucrt/x64',sdk/'Lib'/v/'um/x64']))
    reports={}
    for name in ['NyarOffline','NodensOffline','HydraOffline','MiGoOffline','GhatanOffline','DagonOffline','CthulhuAvatarOffline','BokrugOffline','HasturOffline','SghllorOffline','TwinAcidOffline']:
        exe=W/(name+'.exe');r=subprocess.run([str(vc/'bin/Hostx64/x64/cl.exe'),'/nologo','/std:c++17','/EHsc','/MT','/W4','/WX',str(P/'Tests'/(name+'.cpp')),'/Fe:'+str(exe),'/Fo:'+str(W/(name+'.obj'))],env=env,capture_output=True,text=True,timeout=60);assert r.returncode==0,r.stdout+r.stderr
        r=subprocess.run([str(exe)],capture_output=True,text=True,timeout=10);assert r.returncode==0,r.stdout+r.stderr;reports[name]=json.loads(r.stdout)
    result=dict(passed=True,protected_existing=len(before),changed=changed,native=reports,limits='Portable cosmetic timing/late-arrival policy and source contracts only; no rendered likeness, final cooked vertex budget, collision, packets or playtest.')
    (W/'offline_result.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2))
if __name__=='__main__':main()
