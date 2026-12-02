"""Run the real Expert VM and general screen opcode with candidate code."""
import json
import sys

from check_damage import ANALYSIS, DEST, DEV, RAW, build, choose, tm, world
import probe_hazards_phazing as native_probe
from probe_hazards_phazing import AI, probe
from unicorn import UC_HOOK_CODE

sys.path.insert(0, str(ANALYSIS / 'retaliation'))
import verify_retaliation as retaliation


def phaze():
    result = {}
    for name, cases in {
        'neutral': {},
        'one_stage': {'boosted': ((0, 1),)},
        'plus_two': {'boosted': ((0, 2),)},
        'dragon_dance': {'boosted': ((0, 1), (4, 1))},
        'all_bonuses_except_sleep': {'hazards': ((0, 8, 1),), 'boosted': ((0, 2),)},
        'own_rocks': {'hazards': ((1, 8, 1),)},
        'stayed_four': {'foe_entered': 4},
        'no_reserve': {'bench': 0, 'boosted': ((0, 6),)},
        'ingrain': {'player_condition': 21, 'boosted': ((0, 6),)},
        'suction_cups': {'seen': 21, 'boosted': ((0, 6),)},
        'soundproof': {'seen': 43, 'boosted': ((0, 6),)},
        'magic_bounce': {'seen': 156, 'boosted': ((0, 6),)},
        'substitute': {'player_condition': 17, 'hazards': ((0, 8, 1),)},
        'fairy': {'player_types': (17, 17), 'boosted': ((0, 6),)},
        'amortized_sleep': {'player_condition': 2},
    }.items():
        result[name] = [
            probe(move, build='Candidate', **cases)['scores'][1]
            for move in (46, 18, 525, 509)
        ]
    original_make = native_probe.make
    def consumed_sleep(**kwargs):
        w = original_make(**kwargs)
        w.w(w.player+0xAE,1,1)
        return w
    try:
        native_probe.make = consumed_sleep
        for name, opts in {
            'consumed_sleep': {},
            'three_bonuses': {'boosted':((0,1),(4,1)), 'hazards':((0,8,1),)},
        }.items():
            result[name] = [
                probe(move, build='Candidate', player_condition=2, **opts)['scores'][1]
                for move in (46,18,525,509)
            ]
    finally:
        native_probe.make = original_make
    assert result == {
        'neutral': [97,97,99,99], 'one_stage': [97,97,99,99], 'plus_two': [100]*4,
        'dragon_dance': [100]*4, 'all_bonuses_except_sleep': [101]*4,
        'own_rocks': [97,97,99,99], 'stayed_four': [97,97,99,99],
        'no_reserve': [87,87,99,99], 'ingrain': [97,97,99,99],
        'suction_cups': [87,87,99,99], 'soundproof': [87,100,100,100],
        'magic_bounce': [85,85,100,100], 'substitute': [100,100,99,99],
        'fairy': [100,100,89,100], 'amortized_sleep': [97,97,99,99],
        'consumed_sleep': [100]*4, 'three_bonuses': [102]*4,
    }, result
    print('phaze', result)
    return result


def bond():
    rows = {}
    for name, kwargs in {
        'slow': {'speed': 90},
        'prankster': {'speed': 90, 'own_ability': 158},
        'fast': {'speed': 110},
        'prankster_suppressed': {'speed': 90, 'own_ability': 158, 'own_conditions': (16,)},
        'known_fast_priority': {'speed': 110, 'foe_previous': 245, 'foe_moves': (245,0,0,0)},
    }.items():
        rows[name] = retaliation.score('Candidate', 194, hp=1, **kwargs)['scores']
    assert {name: row[1] for name,row in rows.items()} == {
        'slow':99,'prankster':103,'fast':103,'prankster_suppressed':99,'known_fast_priority':99
    }
    print('bond', rows)
    return rows


def counter_score(move, *, roll=255, mon=143, set_moves=None, weakened=False,
                  height=1, item=0, actor_ability=0, stats=(80, 40),
                  foe_types=(0,0), self_types=(0,0), opponent_moves=(33,0,0,0),
                  speed=90, foe_speed=130, foe_ability=47):
    w, moves = retaliation.world('Candidate', move, moves=set_moves, speed=speed, foe_speed=foe_speed,
                                 hp=99 if weakened else 100, foe_hp=height,
                                 own_ability=actor_ability, foe_ability=foe_ability,
                                 own_item=item, own_types=self_types, foe_types=foe_types,
                                 foe_moves=opponent_moves, roll=roll)
    w.w(w.current+0xC,mon,2)
    w.w(w.current+0xE,100,2)
    w.stubs[0x0201EF30] = lambda: stats[0] if w.reg(2)==1 else stats[1] if w.reg(2)==4 else 0
    w.stubs[0x021AC094] = lambda: (1 if w.reg(3)==move else 40)
    from probe import sync
    sync(w)
    got = choose(w, 0x87, initial=tuple(100 if entry else 0 for entry in moves))['scores']
    return got


def counters():
    rows = {}
    for name, move, args in (
        ('fake_ko_hp1_counter', 68, {}),
        ('fake_ko_hp1_mirror', 243, {}),
        ('fake_ko_hp1_metal', 368, {}),
        ('physical_sash', 68, dict(item=275,foe_types=(1,1),height=55)),
        ('broken_sash', 68, dict(item=275,foe_types=(1,1),height=55,weakened=True)),
        ('misclassified', 243, dict(item=275,foe_types=(1,1),height=55)),
        ('status_heavy', 68, dict(item=275,foe_types=(1,1),height=55,opponent_moves=(33,14,86,182))),
        ('special_sash', 243, dict(item=275,stats=(40,80),foe_types=(1,1),height=55)),
        ('equal_stats', 68, dict(item=275,stats=(80,80),foe_types=(1,1),height=55)),
        ('metal_protected_slower', 368, dict(actor_ability=5,foe_types=(1,1),height=55)),
        ('metal_protected_faster', 368, dict(actor_ability=5,foe_types=(1,1),height=55,speed=150)),
        ('role_259_success', 368, dict(mon=411,set_moves=(368,156,90,86),roll=63,height=55)),
        ('role_259_failure', 368, dict(mon=411,set_moves=(368,156,90,86),roll=64,height=55)),
        ('role_not_259', 368, dict(mon=306,set_moves=(457,368,89,419),roll=0,height=55)),
    ):
        rows[name] = counter_score(move, **args)
    assert [rows[label][index] for label,index in (
        ('fake_ko_hp1_counter',1),('fake_ko_hp1_mirror',1),('fake_ko_hp1_metal',1),
        ('physical_sash',1),('broken_sash',1),('misclassified',1),('status_heavy',1),
        ('special_sash',1),('equal_stats',1),('metal_protected_slower',1),
        ('metal_protected_faster',1),('role_259_success',0),('role_259_failure',0),
        ('role_not_259',1),
    )] == [99,99,99,102,99,99,99,102,99,102,89,101,99,99], rows
    assert all(rows[key][0]==104 for key in rows if key.startswith('fake'))
    print('counter', rows)
    return rows


def screen():
    results = {}
    # Calls the public native opcode wrappers, each of which reaches the
    # edited shared helper. Record the actual comparator register values.
    for lhs, rhs in ((90,50),(50,90),(90,90)):
        w = world('Candidate')
        vm = 0x0222E000
        script = 0x02230000
        w.w(w.player+0xEE,lhs,2)
        w.w(w.player+0xF2,rhs,2)
        w.w(w.current+0xEE,lhs,2)
        w.w(w.current+0xF2,rhs,2)
        from probe import sync
        sync(w)
        view = w.r(AI+0xC0)
        w.w(view+0xEE,lhs,2)
        w.w(view+0xF2,rhs,2)
        view = w.r(AI+0xBC)
        w.w(view+0xEE,lhs,2)
        w.w(view+0xF2,rhs,2)
        outcomes = []
        def compare(_, address, size, data):
            outcomes.append([w.reg(1),w.reg(2),w.reg(3)])
        w.uc.hook_add(UC_HOOK_CODE, compare, begin=0x02181F34, end=0x02181F34)
        pcs = []
        for fn in (0x02181EB5,0x02181EC5,0x02181ED5):
            w.w(vm+0x20,script)
            w.w(script,1)
            w.w(script+4,16)
            w.call(fn,[vm,AI])
            pcs.append(w.r(vm+0x20)-script)
        assert all(row[1:]==[lhs,rhs] for row in outcomes), (lhs,rhs,outcomes)
        assert pcs==([24,8,8] if lhs<rhs else [8,24,8] if lhs>rhs else [8,8,24])
        results[f'{lhs}:{rhs}']=dict(pcs=pcs, arguments=outcomes)
    return results

def set_matchups():
    from ndspy.narc import NARC
    from struct import unpack_from
    sets=NARC((DEST/'sets.narc').read_bytes()).files
    entries={}
    for label, data in (
        ('Brock_079', unpack_from('<5H2x2H', sets[79])),
        ('Jasmine_154', unpack_from('<5H2x2H', sets[154])),
        ('Pryce_proposed', (221,446,46,89,420,538,0)),
    ):
        species,*moves,item,_=data
        phase=next(move for move in moves if move in (18,46,525))
        recorded={}
        for state,opts in (
            ('opening',{}),
            ('rock_only',{'hazards':((0,8,1),)}),
            ('rock_and_dragon_dance',{'hazards':((0,8,1),),'boosted':((0,1),(4,1))}),
            ('last_target',{'hazards':((0,8,1),),'bench':0}),
        ):
            result=probe(phase,build='Candidate',moves=tuple(moves),own_species=species,
                         own_item=item,dmg={90:0},**opts)
            recorded[state]={key:result[key] for key in ('scores','move')}
        slot=moves.index(phase)
        assert recorded['rock_and_dragon_dance']['scores'][slot] == recorded['rock_only']['scores'][slot]+1
        assert recorded['last_target']['move'] not in (18,46)
        entries[label]=dict(moves=moves, scenarios=recorded)
    return entries


if __name__=='__main__':
    build()
    data = dict(phaze=phaze(),counter=counters(),bond=bond(),screen=screen(),sets=set_matchups())
    (DEV/'tactics_results.json').write_text(json.dumps(data,indent=2)+'\n')
