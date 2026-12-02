"""Verify candidate post-input code and real server response packets."""
import json
from pathlib import Path
import sys

from check_damage import DEV, build as build_candidate
from unicorn import UC_HOOK_CODE

from probe_hazards_phazing import AI, AI_PATH, ARM9, ELFS, MOVES, RAW, SCRIPT, make, probe, separate, sync, tm


def run(build, label, expected, *, command=3, slot=1, roll=0, no_pp=False,
        player_move=33, player_speed=130, attacks=(33,389,0,0), expected_draw=None):
    tm.ELF_FILE = ELFS[build]
    w = make(move=389, moves=attacks, target_hp=1,
             npc_speed=100, player_speed=player_speed)
    for address, data in zip((0x0217FD40, 0x02199E80), RAW[build]):
        w.uc.mem_write(address, data)
    w.uc.mem_write(0x02004000, ARM9)
    w.moves = MOVES
    w.w(w.server + 0xC, w.main)
    for index in (1, 2):
        reserve = 0x0220A800 + (index - 1) * 0x400
        w.mon(reserve, index, 143, [0, 0], 100, [33, 0, 0, 0])
        w.w(w.party0 + index * 4, reserve)
    w.w(w.party0 + 0x18, 3, 1)
    separate(w)
    sync(w)
    # Fixed estimated damage keeps the competition between two KO candidates.
    w.stubs[0x021AC094] = lambda: 70 if w.reg(3) in (33, 389) else 0

    server_phase = 0x02212000
    npc_phase = server_phase + 4
    action_table = w.server + 0xB4
    player_endpoint, npc_endpoint = w.endpoints
    for payload in w.payloads:
        w.w(payload, 0)
    w.w(w.npc + 0x12C, 0)
    w.w(server_phase, 2)
    w.call(0x0219EDF1, [w.server, server_phase])
    assert w.r(server_phase) == 3
    assert tuple(w.r(ep + 0x10, 2) for ep in w.endpoints) == (3, 3)
    assert tuple(w.r(ep + 0xE, 1) for ep in w.endpoints) == (1, 1)
    w.call(0x0219EDF1, [w.server, server_phase])
    assert tuple(w.r(ep + 0xE, 1) for ep in w.endpoints) == (3, 3)

    assert tuple(w.r(0x021D77D0 + i * 4) for i in range(3)) == (3, 0x021B2AF9, 0x021B60ED)
    # Seed the NPC selector task as its setup phase would, and run its native
    # scoring and response phases. The player menu and OS task are fixtures.
    vm = 0x0222E000
    for index, script in enumerate(SCRIPT):
        w.uc.mem_write(0x02230000 + index * 0x10000, script)
    w.stubs[0x02182234] = lambda: 0
    w.stubs[0x021822D4] = lambda: 0x02230000 + w.r(AI + 0x45, 1) * 0x10000
    w.stubs[0x02182368] = lambda: 0

    def os_tick():
        w.setreg(1, 0)
        return 0

    def task_data():
        assert w.reg(0) == vm
        return AI

    w.stubs[0x0207C1F8] = os_tick
    w.stubs[0x020159F0] = task_data
    fields = [(AI + 0x3C, 0x87, 4), (AI + 0x45, 0, 1), (AI + 0xC4, 1, 4),
              (AI + 0x94, 1, 1), (AI + 0x98, 0, 4), (vm, 16, 2),
              (vm + 4, 0x021823F4, 4), (vm + 8, 124, 4),
              (vm + 0x24, 0x0222E200, 4), (vm + 0x2C, AI, 4)]
    for address, value, size in fields:
        w.w(address, value, size)
    for index, score in enumerate(100 if move else 0 for move in attacks):
        w.w(AI + 0x14 + 4 * index, score)
    w.w(w.npc + 8, w.client_copies[w.current])
    w.w(w.npc + 0xC, w.npc + 0x12C)
    w.w(w.npc + 0xF8, vm)
    w.w(w.npc + 0x124, 1, 1)
    w.w(w.npc + 0x125, 0, 1)
    w.w(npc_phase, 3)
    w.call_instruction_limit = 3_000_000

    assert w.call(0x021B60ED, [w.npc, npc_phase]) == 0
    assert w.r(npc_phase) == 4
    scores = [w.r(AI + 4 + 4 * index) for index in range(4)]
    npc_word = w.r(w.npc + 0x12C)
    assert scores[1] == 106 and (npc_word >> 7) == 389
    assert w.call(0x021B60ED, [w.npc, npc_phase]) == 1
    assert w.r(w.npc + 0xE4) == 4
    assert w.r(w.r(w.npc + 0xE0)) == npc_word

    def give_endpoint_reply(endpoint, payload):
        w.w(endpoint + 4, payload)
        w.w(endpoint + 8, 4)
        w.w(endpoint + 0xC, 1, 1)
        w.call(0x0219EDF1, [w.server, server_phase])

    give_endpoint_reply(npc_endpoint, w.r(w.npc + 0xE0))
    assert w.r(server_phase) == 3
    assert w.r(npc_endpoint + 0xE, 1) == 4
    assert w.r(player_endpoint + 0xE, 1) == 3
    assert w.r(player_endpoint + 4) == 0 and w.r(action_table) == 0
    assert w.r(w.payloads[0]) == 0
    assert not w.visited.get(0x0219EE8C) and not w.visited.get(0x0219F83C)

    writer = {1: (0x021BE239, (player_move, 6)), 2: (0x021BE2C1, (17, 0, 0)),
              3: (0x021BE2FD, (0, slot))}
    function, arguments = writer[command]
    w.call(function, [w.payloads[0], *arguments])
    player_word = w.r(w.payloads[0])
    assert player_word & 15 == command
    if command == 3:
        assert player_word == 3 | (slot << 7)
    active_before_inputs = w.r(w.party0)
    npc_client_mon = w.client_copies[w.current]
    if no_pp:
        for offset in (0x106, 0x10C):
            w.w(npc_client_mon + offset, 0, 1)
    slot_pp = w.call(0x021BB4C5, [npc_client_mon, 0])
    assert bool(slot_pp) != no_pp
    blocked = w.call(0x021B4EF9, [w.npc, npc_client_mon, 33, 0])
    target_args = [w.main, w.client_con, npc_client_mon]
    target = w.call(0x021BE161, [*target_args, 33], [0x02212040])
    self_target = w.call(0x021BE161, [*target_args, 182], [0x02212040])
    assert (target, self_target) == (1, 6)
    w.call(0x021BE239, [0x02212050, 33, target])
    alternate = w.r(0x02212050)
    assert alternate == 1 | (33 << 7) | (target << 4)
    w.rng(roll)
    draws = []
    rng = tm.sym('bw2_random') & ~1
    def count_rng(_uc, _address, _size, _data):
        draws.append(roll)
    w.uc.hook_add(UC_HOOK_CODE, count_rng, begin=rng, end=rng)
    npc_payload = w.r(npc_endpoint+4)
    give_endpoint_reply(player_endpoint, w.payloads[0])
    assert w.r(server_phase) == 4
    assert w.visited.get(0x0219EE8C) == 1 and w.visited.get(0x0219F83C) == 2
    assert w.visited.get(tm.sym('wrap_complete_inputs') & ~1) == 1
    assert w.visited.get(0x0217FF8C) == 1
    assert draws == ([roll] if expected_draw else []), (label,draws)
    assert w.r(action_table) == player_word
    final_word = w.r(action_table+12)
    assert (final_word>>7)==expected, (label, scores, final_word)
    if expected==33:
        assert final_word==alternate
    assert w.r(npc_payload) == w.r(w.npc + 0x12C) == final_word
    for endpoint in w.endpoints:
        assert w.r(endpoint + 0x10, 2) == 10
        outgoing = w.read(endpoint + 0x14, 12)
        assert outgoing[3:6] == player_word.to_bytes(4, 'little')[:3]
        assert outgoing[8:12] == final_word.to_bytes(4, 'little')
    return {'build': build, 'case': label, 'command': command,
            'player_action_word': player_word, 'npc_scores': scores,
            'test_draws': draws, 'final_npc_move_sent': expected,
            'old_player_still_active_at_hook': True,
            'native_targets_attack_and_self': [target, self_target]}



if __name__=='__main__':
    build_candidate()
    cases = [
        ('switch_204',33,dict(roll=204,expected_draw=True)),
        ('switch_205',389,dict(roll=205,expected_draw=True)),
        ('switch_second',33,dict(slot=2,expected_draw=True)),
        ('status',33,dict(command=1,player_move=14,expected_draw=True)),
        ('normal_hit',389,dict(command=1,player_move=33)),
        ('faster_priority',33,dict(command=1,player_move=245,expected_draw=True)),
        ('feint',33,dict(command=1,player_move=364,expected_draw=True)),
        ('fake_out',33,dict(command=1,player_move=252,expected_draw=True)),
        ('faster_at_equal_priority',33,dict(command=1,player_move=98,expected_draw=True)),
        ('slower_at_equal_priority',389,dict(command=1,player_move=98,player_speed=80)),
        ('exact_tie',389,dict(command=1,player_move=98,player_speed=100)),
        ('item',389,dict(command=2)),
        ('depleted_pp',389,dict(no_pp=True)),
        ('depleted_pp_next',14,dict(no_pp=True,attacks=(33,389,14,0),expected_draw=True)),
    ]
    results = [run('Candidate',label,exp,**kw) for label,exp,kw in cases]
    (DEV/'sucker_results.json').write_text(json.dumps(results,indent=2)+'\n')
    print('PASS', len(results), 'real input and native command-10 delivery cases')
