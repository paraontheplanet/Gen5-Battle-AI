"""Build the installed overlay and exercise the active NPC scoring paths."""
import json
import sys
from pathlib import Path
from tempfile import TemporaryDirectory
from contextlib import redirect_stdout
import io

DEV = Path(__file__).resolve().parent
ROOT = DEV.parents[2]
ANALYSIS = ROOT / 'analysis'
sys.path[:0] = [str(DEV / 'work'), str(DEV.parent / 'space'),
                str(ANALYSIS / 'mold_breaker'), str(ANALYSIS / 'multihit')]
import build_patch
from verify_compact import build_components
from native_hooks import patch_native
from verify_mold_breaker import sample, IRIS_MOVES, EARTHQUAKE
from probe import world, selected, sync, AXEL, SPEAR, GRIND
from probe_hazards_phazing import ELFS, RAW, choose, tm
from elf32 import ELF
from ndspy.codeCompression import decompress
from test_r10_integrated import snapshot

DEST = DEV / 'parts'
ELFS['Candidate'] = ELF(DEV / 'work/addon.elf')

def build():
    DEST.mkdir(exist_ok=True)
    build_components.__globals__['build'] = build_patch.build
    build_patch.patch_native = patch_native
    with TemporaryDirectory() as temp, redirect_stdout(io.StringIO()):
        manifest = build_components(DEV / 'work/addon.elf', DEST, Path(temp))
    (DEV / 'build_manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
    RAW['Candidate'] = tuple(decompress((DEST / f'combined_{i}.bin').read_bytes())
                             for i in (170, 167))
    return 0x02192A00 - ELFS['Candidate'].symbols['__addon_end']['addr']

def main():
    results = {'headroom': build(), 'mold': {}, 'multi': {}}
    for name, settings in {
        'mold': {}, 'no_ability': {'own': 0}, 'teravolt': {'own': 163},
        'turboblaze': {'own': 164}, 'suppressed': {'suppressed': True},
        'balloon': {'balloon': True}, 'flying': {'flying': True, 'target': 47},
        'empty_pp': {'earthquake_pp': 0},
    }.items():
        w = sample('Candidate', **settings)
        before = snapshot(w)
        effect = w.call(tm.sym('r17_ai_type'), [w.flow, 6, 0, EARTHQUAKE])
        damage = [w.call(tm.sym('r17_ai_damage'), [w.flow, 6, 0, EARTHQUAKE], [1, mode])
                  for mode in (0, 1)]
        assert snapshot(w)['mons'] == before['mons']
        assert before['events'].keys() == snapshot(w)['events'].keys()
        for ptr, node in snapshot(w)['events'].items():
            assert node[:28] == before['events'][ptr][:28]
        initial = (100, 100, 100, 100)
        if name == 'empty_pp':
            initial = (0, 100, 100, 100)
        if name in ('mold', 'teravolt', 'turboblaze'):
            assert snapshot(w) == before
        result = choose(w, mask=0x87, initial=initial)
        print(name, effect, damage, result['scores'], result['move'])
        if name in ('mold', 'teravolt', 'turboblaze'):
            assert effect == 4 and damage == [168, 198] and result['move'] == EARTHQUAKE
        elif name != 'empty_pp':
            assert effect == 0 and result['move'] != EARTHQUAKE
        else:
            assert result['move'] != EARTHQUAKE
        results['mold'][name] = {'type': effect, 'damage': damage,
                                 'scores': result['scores'], 'move': result['move']}
    for move in (AXEL, GRIND, SPEAR):
        w = world('Candidate', moves=(move, 0, 0, 0))
        before = snapshot(w)
        damage = [w.call(tm.sym('r17_ai_damage'), [w.flow, 6, 0, move], [1, mode]) for mode in (0, 1)]
        assert snapshot(w) == before
        print(move, damage)
        results['multi'][move] = damage
    assert results['multi'] == {167:[41,50], 544:[50,60], 333:[34,40]}
    results['ko'] = {}
    for label, (moves, hp, doll) in {
        'axel_beats_shard_estimate': ((AXEL,420,0,0),40,0),
        'axel_body_8': ((AXEL,0,0,0),8,0),
        'axel_body_12': ((AXEL,0,0,0),12,0),
        'axel_body_12_doll': ((AXEL,0,0,0),12,55),
        'grind_body_23_doll_24': ((GRIND,0,0,0),23,24),
        'grind_body_26_doll_24': ((GRIND,0,0,0),26,24),
        'spear_body_23': ((SPEAR,0,0,0),23,0),
        'spear_body_22': ((SPEAR,0,0,0),22,0),
    }.items():
        result = selected('Candidate', moves=moves, hp=hp, doll=doll)
        print(label, result)
        results['ko'][label] = result
    assert results['ko']['axel_beats_shard_estimate']['move'] == AXEL
    guaranteed = {'axel_body_8', 'grind_body_23_doll_24', 'spear_body_22'}
    for name, result in results['ko'].items():
        assert result['scores'][0] == (104 if name in guaranteed else 100), (name, result)
    results['ability_cases'] = {}
    for ab, suppressed in ((92,False), (92,True), (101,False), (0,False)):
        w = world('Candidate', moves=(AXEL, SPEAR, 0, 0), hp=40)
        w.w(w.current+0x13C,ab,2)
        if ab:
            assert w.call(0x021BE3ED,[w.current])
        if suppressed:
            w.condition(w.current,16)
        sync(w)
        before = snapshot(w)
        got = [w.call(tm.sym('r17_ai_damage'), [w.flow,6,0,move],[1,0]) for move in (AXEL,SPEAR)]
        assert snapshot(w)==before
        print('ability',ab,suppressed,got)
        results['ability_cases'][f'{ab}:{suppressed}'] = got
    assert results['ability_cases'] == {
        '92:False':[47,55], '92:True':[41,34], '101:False':[60,47], '0:False':[41,34]
    }
    results['ko_protection'] = {}
    for move in (AXEL,GRIND):
        for item,ab in ((275,0),(0,5),(0,0)):
            w = world('Candidate', moves=(move,0,0,0), hp=8)
            w.w(w.player+0xE,8,2)
            w.w(w.player+0x12,item,2)
            w.w(w.player+0x13C,ab,2)
            if ab:
                assert w.call(0x021BE3ED,[w.player])
            sync(w)
            value = choose(w, mask=0x87, initial=(100,0,0,0))['scores'][0]
            assert value == (100 if move==AXEL and (item or ab) else 104)
            results['ko_protection'][f'{move}:{item}:{ab}'] = value
    results['mold_other_abilities'] = {}
    for foe_ability, move in ((11,57),(18,53),(78,85),(157,412),(25,33),(47,58)):
        for attacker_ability in (104,163,164):
            for suppressed in (False,True):
                w = world('Candidate', moves=(move,0,0,0))
                w.w(w.current+0x13C,attacker_ability,2)
                w.w(w.player+0x13C,foe_ability,2)
                for mon in (w.current,w.player):
                    assert w.call(0x021BE3ED,[mon])
                if suppressed:
                    w.condition(w.current,16)
                w.stubs[0x021E0C2C] = lambda: foe_ability if w.reg(0)==0 else attacker_ability
                w.stubs[0x0201EF30] = lambda: foe_ability
                sync(w)
                d = w.call(tm.sym('r17_ai_damage'),[w.flow,6,0,move],[1,0])
                score = choose(w, mask=0x87, initial=(100,0,0,0))['scores'][0]
                if foe_ability==47:
                    assert d==(17 if suppressed else 34) and score==100
                else:
                    assert score==(88 if suppressed else 100)
                results['mold_other_abilities'][f'{foe_ability}:{attacker_ability}:{suppressed}'] = [d,score]
    (DEV / 'damage_results.json').write_text(json.dumps(results, indent=2) + '\n')

if __name__ == '__main__':
    main()
