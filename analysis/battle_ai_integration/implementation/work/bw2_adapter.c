#include "shin_core.h"
typedef unsigned long long u64;
#define R8(p,o) (*(u8*)((u8*)(p)+(o)))
#define R16(p,o) (*(u16*)((u8*)(p)+(o)))
#define R32(p,o) (*(u32*)((u8*)(p)+(o)))
#define PTR(p,o) (*(void**)((u8*)(p)+(o)))
#define FN(addr,ret,...) ((ret(*)(__VA_ARGS__))((addr)|1u))

/* All addresses below were checked against the attached IREO overlay/ARM9.
 * White 2 symbol names are hints, never an address relocation scheme.
 */
enum { D_NOT_CALLED=0, D_ORIGINAL=1, D_ILLEGAL=2, D_INPUT=3,
       D_SCORE=4, D_HP=5, D_TRIGGER=6, D_WRITTEN=7, D_OBSERVED=8,
       D_ACTION_FAILED=9, D_NO_BENCH=10, D_KO_VETO=11, D_ROLE=12, D_PIVOT=13 };
typedef struct {
    u32 magic, version, size, main, flow, turn;
    u32 original_calls, original_success, post_calls, evaluated;
    u32 yawn_success, triggered, written, observed, action_failed;
    u32 flags, generation, latch_turn, pending_turn;
    u8 stage, trigger, current_id, target_id, target_index, penalty, rng_draws, yawn;
    s16 current_score, best_score;
    u8 scores[6], latch_actor, latch_target;
    u32 original_word, final_word, validation;
    u32 replacement_calls, replacement_applied, replacement_rejected;
    u8 rank_bonus, rank_mode, replacement_target, replacement_count;
    u8 replacement_scores[6], replacement_order[6];
    u16 locked_move,locked_power,locked_damage,alternative_damage,alternative_move,ko_damage;
    u16 npc_order_speed,player_order_speed;
    u8 excluded_mask,safe_mask,reactive_trigger,choice_trigger;
    u8 ground_immune_mask,stage_threshold,ko_reason,hit_percent;
    u8 locked_pp,npc_priority,player_priority,reserved;
    u16 lock_move_damage,lock_candidate_damage,lock_entry_damage,lock_candidate_move;
    u8 lock_kind,lock_reason,lock_target,lock_usable_mask,lock_candidate_mask,lock_hold_reason;
    /* Former V4 reserved bytes. Existing 180-byte diagnostic ABI is intact. */
    u8 encore_class, encore_roll;
} ShinDiag;
volatile ShinDiag shin_diag = {0x53484E35, 4, sizeof(ShinDiag)};
/* Kept separate so the existing 180-byte V4 diagnostic ABI stays intact. */
typedef struct {
    u32 magic,version,size,probes,protected_calls,move_writes,escape_evals,turn;
    u16 move,issue;
    u8 phase,matched,target,validation;
    u32 original_word,final_word;
} RoleDiag;
volatile RoleDiag bronzong_diag = {0x42525A34,1,sizeof(RoleDiag)};
typedef struct {
    void *main, *flow;
    u32 flags, generation, eligible_turn, latch_turn, latch_generation;
    u32 pending_turn;
    u8 enabled, eligible, original_ok, eligible_id;
    u8 latch, latch_actor, latch_target, pending;
    u8 pending_id, role_armed;
} State;
static State state;

static void reset_state(void *main, void *flow) {
    if (state.main==main && state.flow==flow) return;
    state=(State){0}; state.main=main; state.flow=flow;
    shin_diag=(ShinDiag){0x53484E35,4,sizeof(ShinDiag)};
    bronzong_diag=(RoleDiag){0x42525A34,1,sizeof(RoleDiag)};
    shin_diag.main=(u32)main; shin_diag.flow=(u32)flow;
}
static int scope(void *main) {
    if (!main) return 0;
    unsigned type=FN(0x0219C614,u32,void*)(main);
    if (type!=1 && type!=2) return 0;
    if (FN(0x0219C4C0,u32,void*)(main) || FN(0x0219C624,u32,void*)(main)) return 0;
    void *human=PTR(main,0x10), *npc=PTR(main,0x14);
    return human && npc && R8(human,0x1AE)==0 && R8(human,0x1AF)==0 &&
           R8(npc,0x1AE)==1 && R8(npc,0x1AF)==1 && R8(npc,0x124)==1;
}
static void *party(void *flow, unsigned client) {
    return (u8*)PTR(flow,8)+4+0x1C*client;
}
static void *mon_at(void *p, unsigned index) {
    return index<R8(p,0x18) ? PTR(p,4*index) : 0;
}
static int member(void *p, void *mon) {
    unsigned count=R8(p,0x18);
    if (!mon || count>6) return -1;
    for (unsigned i=0;i<count;++i) if (mon_at(p,i)==mon) return (int)i;
    return -1;
}
static u32 condition(void *m, unsigned c) { return R32(m,0x1C+4*c); }
static int active_condition(void *m, unsigned c) { return (condition(m,c)&7)!=0; }
static int immediate_sleep_cure(void *m,void *opponent) {
    unsigned item=R16(m,0x12);
    if (item!=149 && item!=157) return 0;
    /* Read-only checks; never invoke item events or consume a berry in AI. */
    if (active_condition(m,19) || FN(0x021D61B4,u32,u32)(7)) return 0;
    unsigned ability=FN(0x021BB8F4,u32,void*,u32)(m,0x11);
    unsigned opposing=FN(0x021BB8F4,u32,void*,u32)(opponent,0x11);
    return ability!=103 && opposing!=127; /* Klutz, Unnerve */
}
static int sleep_talk_available(void *m,unsigned slot) {
    if (!FN(0x021BB4C4,u32,void*,u32)(m,slot) || active_condition(m,11)) return 0;
    if (active_condition(m,13) && FN(0x021CEB00,u32,u32)(condition(m,13))==214) return 0;
    if (active_condition(m,23) && FN(0x021CEB00,u32,u32)(condition(m,23))!=214) return 0;
    if (active_condition(m,27) && FN(0x021CEB00,u32,u32)(condition(m,27))!=214) return 0;
    return 1;
}
static int move_data(unsigned id, ShinMove *out) {
    *out=(ShinMove){0};
    if (!id) return 1;
    /* This supplied archive has 560 entries, 0..559. */
    if (id>=560) return 0;
    unsigned type=FN(0x02021294,u32,u32,u32)(id,0);
    unsigned power=FN(0x02021294,u32,u32,u32)(id,3);
    if (type>=18 || power>255) return 0;
    *out=(ShinMove){id,power,type}; return 1;
}
static int fill_mon(void *m, ShinMon *out, int player) {
    if (!m || !PTR(m,0) || R8(m,0x19)>=24) return 0;
    *out=(ShinMon){0};
    out->hp=R16(m,0x10); out->actual_max_hp=R16(m,0xE);
    out->roster_id=R8(m,0x19);
    out->flagged=(state.flags>>out->roster_id)&1;
    if (player) {
        out->max_hp=out->actual_max_hp;
        out->speed=FN(0x021BB8F4,u32,void*,u32)(m,0xC);
        FN(0x021BB6E8,void,void*,u8*,u8*)(m,&out->type[0],&out->type[1]);
    } else {
        void *src=PTR(m,0);
        out->max_hp=FN(0x0201CD0C,u32,void*,u32,void*)(src,0xA1,0);
        out->speed=FN(0x0201CD0C,u32,void*,u32,void*)(src,0xA4,0);
        out->type[0]=FN(0x0201CD0C,u32,void*,u32,void*)(src,0xAE,0);
        out->type[1]=FN(0x0201CD0C,u32,void*,u32,void*)(src,0xAF,0);
    }
    if (!out->max_hp || !out->actual_max_hp || out->type[0]>=18 || out->type[1]>=18) return 0;
    if (active_condition(m,1)) out->status|=0x40;
    if (active_condition(m,3)) out->status|=0x20;
    if (active_condition(m,4)) out->status|=0x10;
    if (active_condition(m,5)) out->status|=0x08;
    if (active_condition(m,2)) {
        unsigned budget=FN(0x021CEA7C,u32,u32)(condition(m,2));
        unsigned used=R8(m,0xAE);
        if (!budget || used>=budget || budget-used>7) return 0;
        out->status|=budget-used;
    }
    for (unsigned k=0;k<4;++k) {
        unsigned id=player ? FN(0x021BB400,u32,void*,u32)(m,k) :
                             FN(0x021BB410,u32,void*,u32)(m,k);
        if (!move_data(id,&out->moves[k])) return 0;
    }
    return 1;
}
/* Native 18x18 chart: 0/2/4/8 -> immunity/half/neutral/double.
 * 0.25 is represented as 2 in Shin's decimal integer effectiveness.
 */
u8 bw2_effect(u8 attack,u8 one,u8 two) {
    const u8 *chart=(const u8*)0x02199E80;
    if (attack>=18 || one>=18 || two>=18) return 0;
    unsigned a=chart[18*attack+one];
    unsigned value=one==two ? a*4 : a*chart[18*attack+two];
    return (value*10)>>4;
}
/* Use the NPC's existing AI-only LCG. Advancing the server battle RNG here
 * would desynchronize recorded playback, which does not run the AI again.
 * Native AISwitchChecks uses the same 64-bit multiply and scaled output.
 */
u8 bw2_random(void *client) {
    u64 seed=(u64)R32(client,0xFC)|((u64)R32(client,0x100)<<32);
    u64 mult=(u64)R32(client,0x104)|((u64)R32(client,0x108)<<32);
    u64 inc=(u64)R32(client,0x10C)|((u64)R32(client,0x110)<<32);
    u64 next=((u64(*)(u64,u64))0x0208DCF8)(mult,seed)+inc;
    R32(client,0xFC)=(u32)next; R32(client,0x100)=(u32)(next>>32);
    return (u8)(next>>56);
}
#include "r3_native.h"
#include "r4_lock.h"
#include "r4_encore.h"
#include "r5_attack.h"
#include "r4_encore90.h"
#include "r10_score_context.h"
#include "r12_sleep_score.h"
#include "r16_setup_order.h"
#include "r13_encore_score.h"
#include "r17_damage.h"
#include "r7_choice_score.h"
#include "r8_protect_score.h"
#include "r9_recovery_score.h"
#include "r15_pivot.h"
#include "r5_prevention.h"
#include "r4_bronzong.h"
u32 wrap_original_ai(void *client, void *mon, u32 pos, u8 *target) {
    void *main=PTR(client,0);
    if (!scope(main) || client!=PTR(main,0x14) || pos!=0)
        return FN(0x021B5538,u32,void*,void*,u32,u8*)(client,mon,pos,target);
    void *server=PTR(main,8), *flow=server ? PTR(server,0x44) : 0;
    if (!flow || !mon || R8(mon,0x19)>=24)
        return FN(0x021B5538,u32,void*,void*,u32,u8*)(client,mon,pos,target);
    reset_state(main,flow); state.enabled=1; state.role_armed=0;
    pivot_request.move=0;
    bronzong_diag.turn=R32(flow,0x10);bronzong_diag.move=0;bronzong_diag.issue=0;
    bronzong_diag.phase=0;bronzong_diag.matched=0;bronzong_diag.target=255;
    bronzong_diag.validation=0;bronzong_diag.original_word=0;bronzong_diag.final_word=0;
    void *current=mon_at(party(flow,1),0), *player=mon_at(party(flow,0),0);
    if(current && player && R16(player,0x10) && R8(current,0x19)==R8(mon,0x19) &&
       r4_support_match(current) && query_begin()) {
        R4Role role=r4_support_plan(flow,client,current,player);
        r4_bronzong_record(flow,&role);query_end();
        state.role_armed=role.move!=0;
        /* A setup role must not overwrite the native score penalty. Explosion
           keeps its established role; risky setup uses native move choice. */
        if(state.role_armed && (role.phase==BR_SETUP || role.phase==BR_ROOM) &&
           query_begin()) {
            if(prevention_threat(flow,current,player)) {
                state.role_armed=0;++prevention_diag.role_released;
            }
            query_end();
        }
        if(state.role_armed) ++bronzong_diag.protected_calls;
    }
    /* Do not let native voluntary switching reserve a replacement first. */
    u32 result=state.role_armed ? 0 :
        FN(0x021B5538,u32,void*,void*,u32,u8*)(client,mon,pos,target);
    ++shin_diag.original_calls;
    if (result) ++shin_diag.original_success;
    state.eligible=0; state.original_ok=result!=0;
    state.eligible_turn=R32(flow,0x10); state.eligible_id=R8(mon,0x19);
    if (!result) {
        u8 source=31; u16 move=0;
        state.eligible=FN(0x021B521C,u32,void*,void*,u8*,u16*)(client,mon,&source,&move)==4;
        if(!state.eligible && pivot_has_move(client,mon)) state.eligible=2;
    }
    return result;
}
u32 wrap_yawn(void *flow,void *attacker,void *defender,u32 move,
              u32 cond,u32 data,u32 almost) {
    u32 result=FN(0x021A6794,u32,void*,void*,void*,u32,u32,u32,u32)
        (flow,attacker,defender,move,cond,data,almost);
    void *main=PTR(flow,4);
    if (!result || move!=281 || cond!=14 || !scope(main)) return result;
    if (member(party(flow,0),attacker)<0 || member(party(flow,1),defender)!=0) return result;
    reset_state(main,flow);
    if (R8(attacker,0x19)>=24 || R8(defender,0x19)>=24) return result;
    state.latch=1; state.latch_actor=R8(attacker,0x19); state.latch_target=R8(defender,0x19);
    state.latch_turn=R32(flow,0x10); state.latch_generation=state.generation;
    ++shin_diag.yawn_success;
    shin_diag.latch_turn=state.latch_turn; shin_diag.latch_actor=state.latch_actor;
    shin_diag.latch_target=state.latch_target;
    return result;
}
void wrap_appearance(void *mon,u32 turn,void *flow) {
    FN(0x021BC32C,void,void*,u32)(mon,turn);
    void *main=PTR(flow,4);
    if (!scope(main)) return;
    reset_state(main,flow);
    int npc=member(party(flow,1),mon), human=member(party(flow,0),mon);
    if (human>=0) state.flags=0;
    if (npc>=0 && R8(mon,0x19)<24) {
        ++state.generation; state.latch=0; state.eligible=0; state.role_armed=0;
        pivot_request.move=0;
        if (state.enabled) state.flags|=1u<<R8(mon,0x19);
        if (state.pending) {
            if (state.pending_turn==R32(flow,0x10) && state.pending_id==R8(mon,0x19)) {
                ++shin_diag.observed; shin_diag.stage=D_OBSERVED;
            } else { ++shin_diag.action_failed; shin_diag.stage=D_ACTION_FAILED; }
            state.pending=0;
        }
    }
    shin_diag.flags=state.flags; shin_diag.generation=state.generation;
}
static void evaluate(void *server) {
    void *flow=PTR(server,0x44);
    if (!flow) return;
    void *main=PTR(flow,4);
    if (!scope(main)) return;
    reset_state(main,flow);
    u32 turn=R32(flow,0x10);
    ++shin_diag.post_calls; shin_diag.turn=turn;
    shin_diag.stage=D_NOT_CALLED; shin_diag.trigger=0; shin_diag.validation=0;
    shin_diag.yawn=0; shin_diag.penalty=0; shin_diag.rng_draws=0;
    shin_diag.rank_bonus=0; shin_diag.rank_mode=0;
    for(unsigned i=136;i<sizeof(ShinDiag);++i) ((volatile u8*)&shin_diag)[i]=0;
    if (state.pending) {
        ++shin_diag.action_failed; shin_diag.stage=D_ACTION_FAILED; state.pending=0;
    }
    void *npc=PTR(main,0x14), *p=party(flow,1), *current=mon_at(p,0);
    int yawn=state.latch && state.latch_turn+1==turn && current &&
             state.latch_target==R8(current,0x19) && state.latch_generation==state.generation;
    state.latch=0; /* Consumed at this next decision, including native/forced/item actions. */
    int same_actor=state.eligible_turn==turn && current && state.eligible_id==R8(current,0x19);
    unsigned eligible=same_actor ? state.eligible : 0;
    int native_switch=same_actor && state.original_ok;
    int role_armed=state.role_armed && state.eligible_turn==turn && current &&
                   state.eligible_id==R8(current,0x19);
    state.role_armed=0; state.eligible=0;
    if(role_armed && r4_support_write(server,flow,npc,current)) return;
    if (!eligible) {
        if (state.eligible_turn==turn && state.original_ok) shin_diag.stage=D_ORIGINAL;
        else if (state.eligible_turn==turn && shin_diag.original_calls) shin_diag.stage=D_ILLEGAL;
        if(!native_switch || !pivot_has_move(npc,current)) return;
    } else {
        shin_diag.stage=D_INPUT;
    }
    /* All three action copies must agree BEFORE mutation. The endpoint payload
     * is used by the next native command-10 recorder/replication builder.
     */
    u32 *actions=(u32*)((u8*)server+0xB4), *client_word=(u32*)((u8*)npc+0x12C);
    if (R8(server,0xE4)!=1 || R8(server,0xE5)!=1) return;
    u32 npc_word=actions[3];
    shin_diag.original_word=npc_word; shin_diag.final_word=npc_word;
    if ((npc_word&15)!=(native_switch ? 3u : 1u) || npc_word!=*client_word) return;
    void *endpoint=PTR(server,0x20);
    if (!endpoint || R32(endpoint,8)!=4) return;
    u32 *payload=PTR(endpoint,4);
    if (!payload || *payload!=npc_word) return;
    void *player=mon_at(party(flow,0),0);
    if(!player || !R16(player,0x10)) return;
    if(native_switch) {
        unsigned slot=npc_word>>7;
        if((npc_word&127)!=3 || !slot || R8(p,0x18)>6 || !pivot_ready(p,slot) ||
           R8(npc,0x114)!=slot || !query_begin()) return;
        unsigned move=pivot_escape_move(flow,npc,current,player,actions[0]);
        u32 word=move ? pivot_action(flow,npc,current,move) : 0;
        query_end();
        if(word) {
            FN(0x021B5528,void,void*,u32,u32)(npc,0,255);
            pivot_remember(flow,current,mon_at(p,slot),move);
            actions[3]=word; *payload=word; *client_word=word;
            shin_diag.final_word=word; shin_diag.stage=D_PIVOT;
        }
        return;
    }
    unsigned planned_pivot=0;
    if(eligible==2) {
        shin_diag.stage=D_ILLEGAL;
        if(!pivot_has_bench(p) || !query_begin()) return;
        planned_pivot=pivot_escape_move(flow,npc,current,player,actions[0]);
        query_end();
        if(!planned_pivot) return;
        shin_diag.stage=D_INPUT;
    }
    ShinInput input={0};
    input.count=R8(p,0x18); input.current=0;
    if (!input.count || input.count>6 || !current || !R16(current,0x10)) return;
    u32 seen=0;
    for (unsigned i=0;i<input.count;++i) {
        if (!fill_mon(mon_at(p,i),&input.party[i],0)) return;
        /* Gen 1 has no eggs; preserve BW2's native battle-ready candidate
         * restriction when adapting the actual party to the Shin roster. */
        if (i && !FN(0x021BBABC,u32,void*)(mon_at(p,i))) input.party[i].hp=0;
        u32 bit=1u<<input.party[i].roster_id;
        if (seen&bit) return; seen|=bit;
    }
    if (!fill_mon(player,&input.player,1) || !input.player.hp) return;
    FN(0x021BB6E8,void,void*,u8*,u8*)(current,&input.active_type[0],&input.active_type[1]);
    if (input.active_type[0]>=18 || input.active_type[1]>=18) return;
    input.toxic=FN(0x021CE9F8,u32,u32)(condition(current,5))!=0;
    input.trapped=active_condition(current,8) &&
        FN(0x021CEA18,u32,u32)(condition(current,8))==R8(player,0x19);
    input.confused=active_condition(current,6); input.seeded=active_condition(current,18);
    input.disabled=active_condition(current,13); input.min_stage=13;
    for (unsigned k=0;k<7;++k) {
        unsigned stage=R8(current,0xFC+k);
        if (stage>12) return;
        if (stage+1<input.min_stage) input.min_stage=stage+1;
        input.positive[k]=stage>6 ? stage-6 : 0;
    }
    input.yawn=yawn;
    unsigned item=R16(current,0x12);
    input.yawn_ready=item==157 || item==149;
    input.sleep_cure=immediate_sleep_cure(current,player);
    for (unsigned k=0;k<4;++k) {
        if (FN(0x021BB400,u32,void*,u32)(current,k)==214) {
            input.yawn_ready=1; /* Preserve the R1 zero-positive baseline. */
            if (sleep_talk_available(current,k)) input.sleep_talk=1;
        }
    }
    if ((actions[0]&15)==1 && !move_data((actions[0]>>7)&0xFFFF,&input.incoming)) return;
    if(!query_begin()) { shin_diag.validation=3;return; }
    if(input.incoming.id && !targets_opponent(flow,player,current,input.incoming.id,actions[0]))
        input.incoming=(ShinMove){0};
    r3_inputs(flow,npc,p,player,&input);
    R4Lock lock;
    R4Encore encore;
    if(!r4_encore_prepare(flow,npc,p,player,&input,npc_word,&lock,&encore))
        r4_lock_prepare(flow,npc,p,player,&input,&lock);
    shin_diag.excluded_mask=input.excluded_mask;shin_diag.safe_mask=input.safe_mask;
    shin_diag.reactive_trigger=input.reactive_trigger;shin_diag.choice_trigger=input.choice_trigger;
    shin_diag.stage_threshold=shin_stage_threshold(&input);
    for(unsigned i=0;i<7;++i) if(input.ground_immune[i]) shin_diag.ground_immune_mask|=1u<<i;
    ShinResult result;
    if(!r4_encore90(flow,npc,p,player,&input,&lock,&encore,&result)) {
        ShinAttack attack=r5_attack(flow,p,player,&input);
        shin_decide_attack(&input,&result,bw2_effect,bw2_random,npc,&attack);
        r4_lock_finish(flow,npc,p,player,&input,&lock,&result);
        r4_encore_finish(flow,npc,p,player,&input,&encore,&result);
    }
    r4_bronzong_escape(flow,npc,p,player,&input,&result);
    ++shin_diag.evaluated; shin_diag.yawn=yawn;
    shin_diag.current_id=R8(current,0x19); shin_diag.target_index=result.target;
    shin_diag.current_score=result.current_score; shin_diag.best_score=result.best_score;
    shin_diag.trigger=result.trigger; shin_diag.penalty=result.yawn_penalty;
    shin_diag.rng_draws=result.rng_draws;
    shin_diag.rank_bonus=result.rank_bonus;
    shin_diag.rank_mode=(!input.sleep_cure && (input.yawn || (input.party[0].status&7))) ?
                         (input.sleep_talk ? 1 : 2) : 0;
    for (unsigned i=0;i<6;++i) shin_diag.scores[i]=result.scores[i];
    int retain=result.stage==SHIN_SWITCH && ko_veto(flow,npc,current,player,npc_word,actions[0]);
    query_end();
    if (result.stage!=SHIN_SWITCH) {
        const u8 map[4]={D_NO_BENCH,D_SCORE,D_HP,D_TRIGGER};
        shin_diag.stage=map[result.stage]; return;
    }
    ++shin_diag.triggered;
    if(retain) { shin_diag.stage=D_KO_VETO;return; }
    shin_diag.stage=D_ACTION_FAILED;
    if (result.target==0 || result.target>=input.count ||
        !input.party[result.target].hp || FN(0x021B5504,u32,void*,u32)(npc,result.target)) {
        ++shin_diag.action_failed; shin_diag.validation=1; return;
    }
    u32 replacement=0;
    if((planned_pivot || pivot_has_move(npc,current)) && query_begin()) {
        if(!planned_pivot) planned_pivot=pivot_escape_move(flow,npc,current,player,actions[0]);
        if(planned_pivot) replacement=pivot_action(flow,npc,current,planned_pivot);
        query_end();
    }
    if(replacement) {
        pivot_remember(flow,current,mon_at(p,result.target),planned_pivot);
        actions[3]=replacement; *payload=replacement; *client_word=replacement;
        shin_diag.final_word=replacement; shin_diag.stage=D_PIVOT;
        return;
    }
    if(eligible==2) return;
    FN(0x021BE2FC,void,u32*,u32,u32)(&replacement,0,result.target);
    if (replacement!=(3u|((u32)result.target<<7))) {
        ++shin_diag.action_failed; shin_diag.validation=2; return;
    }
    FN(0x021B5528,void,void*,u32,u32)(npc,0,result.target);
    actions[3]=replacement; *payload=replacement; *client_word=replacement;
    if (result.trigger==TR_INCOMING || result.trigger==TR_IMMUNE) state.flags|=1u<<R8(current,0x19);
    /* Other triggers call Shin ClearAISwitched, whose actual source never stores. */
    state.pending=1; state.pending_turn=turn; state.pending_id=input.party[result.target].roster_id;
    shin_diag.pending_turn=turn; shin_diag.target_id=state.pending_id;
    shin_diag.flags=state.flags; shin_diag.final_word=replacement;
    ++shin_diag.written; shin_diag.stage=D_WRITTEN;
}
void wrap_complete_inputs(void *server) {
    FN(0x0219F7EC,void,void*)(server);
    evaluate(server);
    sucker_reconsider(server);
}

/* Only 021B673C calls this wrapper. Voluntary-switch ranking at 021B5652
 * still calls the untouched native helper directly. */
void wrap_replacement(void *client,u8 *indices,u32 count,void *opponent) {
    FN(0x021B638C,void,void*,u8*,u32,void*)(client,indices,count,opponent);
    void *main=PTR(client,0);
    if (!scope(main) || client!=PTR(main,0x14)) return;
    void *server=PTR(main,8), *flow=server ? PTR(server,0x44) : 0;
    if (!flow) return;
    reset_state(main,flow);
    ++shin_diag.replacement_calls;
    ++shin_diag.replacement_rejected;
    shin_diag.replacement_target=255; shin_diag.replacement_count=count;
    for (unsigned i=0;i<6;++i) {
        shin_diag.replacement_scores[i]=0; shin_diag.replacement_order[i]=255;
    }
    void *p=PTR(client,0x120), *pc=PTR(client,4);
    if (!p || !pc || !indices || !count || count>5 || R8(p,0x18)>6 ||
        R8(client,0x1BB)!=1 || !mon_at(p,0)) return;
    if(R16(mon_at(p,0),0x10) || mon_at((u8*)pc+4,0)!=opponent) return;
    ShinInput input={0}; input.count=R8(p,0x18); input.current=255;
    if (!fill_mon(opponent,&input.player,1) || !input.player.hp) return;
    u32 seen=0, roster=0;
    for (unsigned k=0;k<count;++k) {
        unsigned i=indices[k];
        if (!i || i>=input.count || (seen&(1u<<i))) return;
        seen|=1u<<i;
        void *m=mon_at(p,i);
        if (!m || !FN(0x021BBABC,u32,void*)(m) ||
            !fill_mon(m,&input.party[i],0) || !input.party[i].hp) return;
        u32 bit=1u<<input.party[i].roster_id;
        if (roster&bit) return;
        roster|=bit;
    }
    ShinResult result;
    if(!query_begin()) return;
    common_effects(flow,p,opponent,&input);
    query_end();
    shin_replace(&input,&result,bw2_effect);
    if (result.target==255) return;
    for (unsigned a=0;a<count;++a) for (unsigned b=a+1;b<count;++b) {
        unsigned i=indices[a], j=indices[b];
        if (result.scores[j]>result.scores[i] ||
            (result.scores[j]==result.scores[i] &&
             input.party[j].roster_id<input.party[i].roster_id)) {
            indices[a]=j; indices[b]=i;
        }
    }
    state.enabled=1;
    --shin_diag.replacement_rejected; ++shin_diag.replacement_applied;
    shin_diag.replacement_target=indices[0];
    for (unsigned i=0;i<6;++i) {
        shin_diag.replacement_scores[i]=result.scores[i];
        shin_diag.replacement_order[i]=i<count ? indices[i] : 255;
    }
}

/* Freestanding compiler support, with no filesystem/libc dependency. */
void *__aeabi_memclr(void *p,unsigned n) { u8 *q=p; while(n--) *q++=0; return p; }
void *__aeabi_memclr4(void *p,unsigned n) { return __aeabi_memclr(p,n); }
void *__aeabi_memcpy(void *d,const void *s,unsigned n) {
    u8 *p=d; const u8 *q=s; while(n--) *p++=*q++; return d;
}
void *__aeabi_memcpy4(void *d,const void *s,unsigned n) { return __aeabi_memcpy(d,s,n); }

/* The native chooser skips attack-based ranking when no opposing mon is
 * still on the field. Supply the planned slot at candidate enumeration. */
u32 wrap_pivot_candidates(void *client,u8 *indices) {
    unsigned count=FN(0x021B632C,u32,void*,u8*)(client,indices);
    if(!pivot_request.move || !indices || !count || count>5) return count;
    void *main=PTR(client,0),*p=PTR(client,0x120);
    if(!p || R8(p,0x18)>6 || !scope(main) || client!=PTR(main,0x14)) return count;
    void *server=PTR(main,8),*flow=server ? PTR(server,0x44) : 0;
    if(flow && pivot_replacement(flow,client,p,indices,count)) return 1;
    return count;
}
