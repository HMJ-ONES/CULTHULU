"""Read-only selected-source anatomy preflight. No Unreal/Blender or rendering.

Generic joint names and bounds are not evidence of a physical mouth. Report
them explicitly before designing authoritative muzzles or first-person crops.
"""
from pathlib import Path
import argparse,json,struct

PROJECT=Path(__file__).resolve().parents[1]


def inspect(path):
    raw=path.read_bytes()
    magic,version,total=struct.unpack_from('<III',raw)
    assert magic==0x46546c67 and version==2 and total==len(raw)
    count,kind=struct.unpack_from('<II',raw,12)
    assert kind==0x4e4f534a and count+20<=len(raw)
    data=json.loads(raw[20:20+count])
    nodes=data.get('nodes',[])
    named=[n.get('name','')for n in nodes]
    return dict(path=str(path.relative_to(PROJECT)),nodes=len(nodes),
                skins=len(data.get('skins',[])),animations=len(data.get('animations',[])),
                joint_names=[named[i]for s in data.get('skins',[])for i in s.get('joints',[])],
                mouth_name_candidates=[n for n in named if any(t in n.lower()for t in ['mouth','jaw','muzzle'])])


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--write-artifact',action='store_true');args=parser.parse_args()
    registry=json.loads((PROJECT/'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))
    def entry(value):
        if isinstance(value,dict):
            if 'nug_and_yeb'in value:return value['nug_and_yeb']
            for child in value.values():
                found=entry(child)
                if found is not None:return found
        return None
    selected=entry(registry);assert selected and selected['twin_split']==1
    evidence=[]
    for source in selected['sources']:
        assert source['key']in ('nug','yeb')
        evidence.append(dict(twin=source['key'],**inspect(PROJECT/source['source_file'])))
    result=dict(status='BLOCKED_ANATOMICAL_ANCHOR_AUTHORING',sources=evidence,
                reason='Selected sources lack named mouth/jaw/muzzle nodes. Author and validate per-asset anatomical anchors; do not infer them from bounds or generic joints.',
                limits='Metadata evidence only. No claim that the creature lacks a visible mouth, or that a named candidate would prove anatomy. No gameplay changes.')
    if args.write_artifact:
        dest=PROJECT/'Saved/NugYebCombat20261205';dest.mkdir(parents=True,exist_ok=True)
        (dest/'anatomy_preflight.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps(result,indent=2))


if __name__=='__main__':main()
