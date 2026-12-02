/* Revealed Encore knowledge belongs to this battle, shared by the NPC team.
 * The AI constructor hook explicitly clears it even if the allocator reuses
 * every pointer. Never inspect the player's selected action for this policy. */
typedef struct { u32 magic,version,size,known,observations,selections,penalized,role_released; u8 penalty[4]; } PreventionDiag;
volatile PreventionDiag prevention_diag={0x454E4335,1,sizeof(PreventionDiag)};
static void *prevention_main;
static u32 prevention_known;
#include "r16_public_choice.h"

u32 wrap_prevention_create(void *main) {
    if(scope(main)) {
        prevention_main=main;prevention_known=0;
        setup_items_reset(main);
        prevention_diag=(PreventionDiag){0x454E4335,1,sizeof(PreventionDiag)};
    }
    /* Original constructor's battle-mode query, including its return value. */
    return FN(0x0219C4C0,u32,void*)(main);
}
static void prevention_observe(void *flow) {
    void *main=PTR(flow,4);
    if(prevention_main!=main) { prevention_main=main;prevention_known=0; }
    void *p=party(flow,0);unsigned count=R8(p,0x18);
    if(count>6) return;
    for(unsigned i=0;i<count;++i) {
        void *m=mon_at(p,i);
        if(m && R8(m,0x19)<24 && FN(0x021BC6E8,u32,void*)(m)==227) {
            u32 bit=1u<<R8(m,0x19);
            if(!(prevention_known&bit)) ++prevention_diag.observations;
            prevention_known|=bit;
        }
    }
    prevention_diag.known=prevention_known;
}
static int prevention_threat(void *flow,void *m,void *player) {
    prevention_observe(flow);
    if(R8(player,0x19)>=24 || !(prevention_known&(1u<<R8(player,0x19))) ||
       !R16(player,0x10) || active_condition(player,11) ||
       active_condition(m,23) || r4_choice(flow,m)) return 0;
    if(active_condition(player,13) && FN(0x021CEB00,u32,u32)(condition(player,13))==227) return 0;
    if(active_condition(player,23) && FN(0x021CEB00,u32,u32)(condition(player,23))!=227) return 0;
    return !status_safe_current(flow,player,m,227);
}
static int prevention_first(void *flow,void *m,void *player,unsigned move) {
    int np=(signed char)FN(0x021A0AC0,u32,void*,u32,void*)(flow,move,m);
    int pp=(signed char)FN(0x021A0AC0,u32,void*,u32,void*)(flow,227,player);
    if(np!=pp) return np>pp;
    void *mons[2]={m,player};
    for(unsigned i=0;i<2;++i) {
        void *q=mons[i];
        if(ability(q)==100 || usable_item(flow,q,217) || usable_item(flow,q,210) ||
           usable_item(flow,q,279) || usable_item(flow,q,316)) return 0;
    }
    unsigned ns=FN(0x021A0B1C,u32,void*,void*,u32)(flow,m,1)&0x1FFF;
    unsigned ps=FN(0x021A0B1C,u32,void*,void*,u32)(flow,player,1)&0x1FFF;
    return ns>ps;
}
static unsigned prevention_penalty(void *flow,void *m,void *player,unsigned move) {
    if(!move || move>=560 || move_field(move,2)) return 0;
    /* Counters are exempt only when they can act before the known Encore.
     * Taunt additionally must affect the target and have certain accuracy. */
    if((move==269 || move==277) && prevention_first(flow,m,player,move)) {
        if(move==277 && reflected(227)) return 0;
        if(move==269 && !status_safe_current(flow,m,player,269)) {
            u32 param[5];FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,m,param);
            if(hit_percent(flow,m,player,param)==100) return 0;
        }
    }
    if(move==182 || move==197 || move==203 || move==469 || move==501 ||
       move==164 || move==156 || move==273 || move_field(move,1)==3) return 2;
    return 4;
}
/* Called once after native singles scoring, before native maximum/tie choice.
 * Zero/illegal scores stay zero; no action, target, lock or RNG is rewritten. */
#include "r16_setup_score.h"
#include "r16_priority_score.h"
#include "r16_substitute_score.h"
static void blocked_status_scores(void *ai,void *m,void *player) {
    if(!(R32(ai,0x40)&1) || !FN(0x021BCCBC,u32,void*)(player)) return;
    for(unsigned k=0;k<4;++k) {
        int *score=(int*)((u8*)ai+4+4*k);
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,k);
        if(*score<=90 || !move || move>=560 || move_field(move,2) || move_flag(move,13)) continue;
        /* Leech Seed, Thunder Wave, Toxic, Glare, Will-O-Wisp and sleep. */
        if(move==73 || move==86 || move==92 || move==137 || move==261 || sleep_kind(move))
            *score=90;
    }
}
static void will_o_wisp_score(void *ai,void *flow,void *m,void *player) {
    enum { WILL_O_WISP=261, GUTS=62, QUICK_FEET=95, MAGIC_GUARD=98,
           MAGIC_BOUNCE=156, INFILTRATOR=151, SAFEGUARD=2 };
    if(!(R32(ai,0x40)&4)) return;
    unsigned slot=FN(0x021BB6B8,u32,void*,u32)(m,WILL_O_WISP);
    if(slot>=4) return;
    int *score=(int*)((u8*)ai+4+4*slot);
    if(*score!=100 || !reflected(WILL_O_WISP)) return;
    unsigned target=R8(ai,0x95);
    void *npc=PTR(PTR(flow,4),0x14);
    if(!pivot_usable(npc,m,WILL_O_WISP,slot) || !pivot_targetable(player) ||
       (FN(0x021BCCBC,u32,void*)(player) && !move_flag(WILL_O_WISP,13)) ||
       FN(0x021BC1E8,u32,void*)(player) || FN(0x021BB754,u32,void*,u32)(player,9) ||
       (ability(m)!=INFILTRATOR && FN(0x021AC550,u32,void*,u32,u32)(flow,target,SAFEGUARD))) return;
    unsigned seen=active_condition(player,16) ? 0 : FN(0x021E0C2C,u32,u32)(target);
    if(seen==MAGIC_GUARD) return;
    if(seen==MAGIC_BOUNCE && !breaks_ability(m)) return;
    if((seen==GUTS || seen==QUICK_FEET) && R32(ai,0xCC)<192) return;
    if(setup_inferred_categories(player)==SETUP_PHYSICAL) *score=103;
}
static void nuzzle_score(void *ai,void *flow,void *m,void *player) {
    enum { NUZZLE=159, PARALYSIS=1, LIMBER=7, SHIELD_DUST=19, LEAF_GUARD=102,
           SHEER_FORCE=125, INFILTRATOR=151, SAFEGUARD=2 };
    if(!(R32(ai,0x40)&4) || R32(ai,0xCC)>=236) return;
    unsigned slot=FN(0x021BB6B8,u32,void*,u32)(m,NUZZLE);
    if(slot>=4) return;
    int *score=(int*)((u8*)ai+4+4*slot);
    if(*score<=0 || *score>=104 || !move_field(NUZZLE,2) ||
       move_field(NUZZLE,11)!=PARALYSIS || move_field(NUZZLE,12)!=100) return;
    void *npc=PTR(PTR(flow,4),0x14);
    if(!pivot_usable(npc,m,NUZZLE,slot) || !pivot_targetable(player) ||
       FN(0x021BCCBC,u32,void*)(player) || FN(0x021BC1E8,u32,void*)(player)) return;
    unsigned target=R8(ai,0x95),own_ability=ability(m);
    if(own_ability==SHEER_FORCE ||
       (own_ability!=INFILTRATOR && FN(0x021AC550,u32,void*,u32,u32)(flow,target,SAFEGUARD)) ||
       !actual_effect(flow,m,player,NUZZLE)) return;
    if(!breaks_ability(m) && !active_condition(player,16)) {
        unsigned seen=FN(0x021E0C2C,u32,u32)(target);
        if(seen==LIMBER || seen==SHIELD_DUST ||
           (seen==LEAF_GUARD && FN(0x021A6CA0,u32,void*)(flow)==1)) return;
    }
    /* CompareSpeed in the existing paralysis script uses this same query. */
    unsigned speed=FN(0x021AC448,u32,void*,void*,u32)(flow,m,1);
    unsigned foe_speed=FN(0x021AC448,u32,void*,void*,u32)(flow,player,1);
    if(speed>=foe_speed) return;
    *score=*score<=100 ? *score+3 : 103;
}
#include "r17_tactics.h"
#include "r17_sucker.h"

void prevention_scores(void *ai) {
    for(unsigned k=0;k<4;++k) prevention_diag.penalty[k]=0;
    void *main=PTR(ai,0xB0),*flow=PTR(ai,0xB4);
    if(!scope(main) || !flow || PTR(flow,4)!=main || R8(ai,0x94)!=1) return;
    void *m,*player;
    if(!r10_score_context(ai,&m,&player) || !query_begin()) return;
    ++prevention_diag.selections;
    setup_observe_items(flow,m,player);
    protect_score(ai,flow,m,player);
    recovery_score(ai,flow,m,player);
    sleep_score(ai,flow,m,player);
    pivot_ko_scores(ai,flow,m,player);
    if(prevention_threat(flow,m,player)) for(unsigned k=0;k<4;++k) {
        int *score=(int*)((u8*)ai+4+4*k);
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,k);
        if(*score<=0 || !FN(0x021BB4C4,u32,void*,u32)(m,k)) continue;
        unsigned penalty=prevention_penalty(flow,m,player,move);
        if(penalty) {
            *score=*score>(int)penalty ? *score-penalty : 0;
            prevention_diag.penalty[k]=penalty;++prevention_diag.penalized;
        }
    }
    setup_scores(ai,flow,m,player);
    substitute_score(ai,flow,m,player);
    blocked_status_scores(ai,m,player);
    nuzzle_score(ai,flow,m,player);
    will_o_wisp_score(ai,flow,m,player);
    hp1_priority_scores(ai,flow,m,player);
    phaze_retaliation_scores(ai,flow,m,player);
    sucker_capture(ai,flow,m,player);
    query_end();
}
