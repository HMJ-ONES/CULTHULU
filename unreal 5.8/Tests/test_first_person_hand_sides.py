"""Cheap static CVP2/anatomy contract check. No Unreal, Blender or game launch.

Checks real weighted sections and the consumer's camera-space placement. Does
not prove imported creature anatomy or replace a later in-game visual review.
"""
from pathlib import Path
import argparse
import collections
import hashlib
import json
import math
import re
import struct

PROJECT = Path(__file__).resolve().parents[1]
SOURCE = PROJECT / 'Source/CultUlhu'


def viewmesh(path):
    data = path.read_bytes()
    offset = 0

    def read(fmt):
        nonlocal offset
        size = struct.calcsize('<' + fmt)
        result = struct.unpack_from('<' + fmt, data, offset)
        offset += size
        return result

    def string():
        nonlocal offset
        count, = read('i')
        assert abs(count) < 4096
        size = abs(count) * (2 if count < 0 else 1)
        value = data[offset:offset + size]
        offset += size
        return value.decode('utf-16-le' if count < 0 else 'utf-8').rstrip('\0')

    magic, count = read('ii')
    assert magic == 0x43565032 and 0 < count <= 48
    sections = []
    for _ in range(count):
        part, material = read('ii')
        asset = string()
        anchor = read('ddd')
        side, vertices, indices = read('iii')
        assert side in (-1, 1) and 0 < vertices <= 24000 and indices % 3 == 0
        points, mass = [], collections.Counter()
        for _ in range(vertices):
            values = read('8f')
            assert all(math.isfinite(v) for v in values)
            points.append(values[:3])
            total = 0
            for _ in range(8):
                bone, weight = read('Hf')
                assert 0 <= weight <= 1.00001
                mass[bone] += weight
                total += weight
            assert abs(total - 1) < .0001
        triangles = read(str(indices) + 'i')
        assert all(0 <= i < vertices for i in triangles)
        center = [sum(p[i] for p in points) / vertices for i in range(3)]
        sections.append(dict(part=part, material=material, asset=asset, side=side,
                             center=center, mass=mass, vertices=vertices, anchor=anchor))
    assert offset == len(data)
    return sections


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--write-artifact', action='store_true',
                        help='Explicitly save offline_audit.json under canonical project Saved')
    args = parser.parse_args()
    cpp = (SOURCE / 'Private/CultFirstPersonView.cpp').read_text()
    identity = (SOURCE / 'Public/CultViewHandIdentity.h').read_text()
    table = (SOURCE / 'Public/CultViewHandSources.inl').read_text()
    corrections = {asset: int(polarity) for asset, polarity in re.findall(
        r'CULT_VIEW_HAND_SOURCE\("([^"]+)",\s*(-?1)\)', table)}
    assert len(corrections) == 4  # Exact assets, never a character/global flip.
    # Known label vocabulary must remain explicit; unknown labels return zero.
    for token in ('left', '_l', '.l', '_l_', 'right', '_r', '.r', '_r_',
                  '005', '008', '006', '009'):
        assert 'TEXT("' + token + '")' in identity
    assert 'return 0;' in identity and 'unclassified limb' in cpp
    # Interpret the small, explicit predicate/return rules from the C++ helper,
    # rather than maintaining a second unrelated list of side classifications.
    rules = re.findall(r'if\((Name\..*?)\) return (-?\d);', identity)

    def label_side(name):
        for expression, result in rules:
            predicates = re.findall(r'Name\.(Contains|EndsWith)\(TEXT\("([^"]+)"\)\)', expression)
            if any(token in name if operation == 'Contains' else name.endswith(token)
                   for operation, token in predicates):
                return int(result)
        return 0

    for name, expected in [('forearm_l', -1), ('forearm_r', 1), ('lefthand', -1),
                           ('righthand', 1), ('pincher.l', -1), ('claw.r.001', 1),
                           ('hand_l_001', -1), ('hand_r_001', 1),
                           ('sword_scimitar_lp__005', -1), ('sword_scimitar_lp__006', 1),
                           ('sword_scimitar_lp__008', -1), ('sword_scimitar_lp__009', 1),
                           ('claw', 0), ('sword_scimitar_lp__010', 0)]:
        assert label_side(name) == expected, name
    assert 'Side[Bone]=CultViewHands::LabelSide(Name)' in cpp
    assert 'Ar<<S.Part<<S.Material<<S.SourceAsset<<S.Anchor<<S.Side' in cpp
    assert 'AnatomicalSide(S.SourceAsset,S.Side)' in cpp
    assert 'PresentationSide*(26-Slash*36)' in cpp
    assert 'PresentationSide*(26-Gain*36)' in cpp
    # Preserve actual label lookup, selected attack hand and intentional crossing.
    assert 'S.Side==((Motion.Variant&3)==2?1:-1)' in cpp
    assert 'StrikeLimb(S.Side<0?0:1,Elbow,Hand)' in cpp
    assert 'Mesh->SetupAttachment(Camera);Mesh->SetAbsolute(false,false,true)' in cpp
    assert 'ECollisionEnabled::NoCollision' in cpp

    registry = json.loads((PROJECT / 'Content/CharacterModels/registry.json').read_text(encoding='utf-8-sig'))['characters']
    roster = re.findall(r'CULT_RELEASE_CHARACTER\("([^"]+)"\)',
                        (SOURCE / 'Public/CultReleaseRoster.inl').read_text())
    assert len(roster) == 16
    fallback = {'bokrug', 'mother_hydra', 'shub_niggurath', 'nug_and_yeb'}
    baked = PROJECT / 'Content/CharacterModels/FirstPerson'
    audit, seen = [], set()
    for character in roster:
        binding = registry[character]
        path = baked / (character + '.viewmesh')
        if not path.exists():
            audit.append(dict(character=character, path='procedural organ' if character in fallback else 'no first-person arm/organ',
                              anatomy='not an anatomical left/right arm pair'))
            continue
        sections = viewmesh(path)
        assert sum(s['vertices'] for s in sections) <= 24000
        if any(binding['meshes'][section['part']] != section['asset'] for section in sections):
            approvals=json.loads((PROJECT/'Config/UserCharacterSelections20261203.json').read_text(encoding='utf-8'))['characters']
            approval=approvals[character]
            assert approval['first_person_cache_policy']=='retire_previous_source'
            assert all(asset.startswith(approval['replacement_path_prefix']) for asset in binding['meshes'])
            audit.append(dict(character=character,path='procedural fallback (retired source cache)',
                              anatomy='old baked geometry preserved but deliberately not rendered on replacement'))
            continue
        corrected = False
        for section in sections:
            assert binding['meshes'][section['part']] == section['asset'], character
            if section['asset'] in corrections:
                seen.add(section['asset'])
                corrected = True
                yaw = math.radians(binding['rotation'][1])
                assert binding['rotation'] == [0, 90, 0]
                physical_y = section['center'][0] * math.sin(yaw) + section['center'][1] * math.cos(yaw)
                anatomical_side = section['side'] * corrections[section['asset']]
                assert physical_y * anatomical_side > 1, (character, section['side'])
                # Idle/attack neutral: no reflection, only signed camera-right offset.
                assert (anatomical_side * 26) * physical_y > 0
                # At full slash the same limb still intentionally crosses center.
                assert (anatomical_side * (26 - 36)) * physical_y < 0
        if character == 'dagon':
            # Known active v006 forearm indices, supported by authored bone order
            # and independently by baked bind-space geometry. Labels are reversed
            # anatomically; they must stay unchanged for StrikeLimb/animation.
            assert len(sections) == 2
            for section in sections:
                expected = 11 if section['side'] == -1 else 21
                assert section['mass'].most_common(1)[0][0] == expected
                assert section['mass'][expected] / section['vertices'] > .35
            author = (PROJECT / 'Tools/AuthorDagonMotion.py').read_text()
            assert "[('L', 1), ('R', -1)]" in author
            assert "bone('forearm_' + side, p(.43," in author
        audit.append(dict(character=character, path='weighted skeletal sections', sections=len(sections),
                          anatomy='evidenced reversed authored labels: corrected placement' if corrected else
                          'existing label placement retained; physical anatomy not independently certified',
                          sha256=hashlib.sha256(path.read_bytes()).hexdigest()))
    assert seen == set(corrections)
    assert sum(a['path'] in ('weighted skeletal sections','procedural fallback (retired source cache)') for a in audit) == 7
    assert sum(a['path'] == 'procedural organ' for a in audit) == 4
    # Camera right is its local +Y for any rigid yaw/pitch; never a world-Y sign.
    for yaw in (-170, -90, 0, 45, 179):
        for pitch in (-75, 0, 75):
            y, p = math.radians(yaw), math.radians(pitch)
            forward = (math.cos(p)*math.cos(y), math.cos(p)*math.sin(y), math.sin(p))
            right = (-math.sin(y), math.cos(y), 0)
            for side in (-1, 1):
                offset = [forward[i]*50 + right[i]*26*side for i in range(3)]
                assert sum(offset[i]*right[i] for i in range(3))*side > 25.99
    result = dict(passed=True, scope='offline binary and source contract; no runtime/visual claim', roster=audit)
    if args.write_artifact:
        out = PROJECT / 'Saved/FirstPersonHandSides20261203'
        out.mkdir(parents=True, exist_ok=True)
        (out / 'offline_audit.json').write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
