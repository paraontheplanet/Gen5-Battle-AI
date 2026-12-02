enum { U_TURN=369, VOLT_SWITCH=521 };

typedef struct {
    void *flow;
    u32 turn, generation;
    u8 actor, replacement;
    u16 move;
} PivotRequest;

static PivotRequest pivot_request;

static int pivot_move(unsigned move) {
    return move==U_TURN || move==VOLT_SWITCH;
}

static int pivot_ready(void *p, unsigned slot) {
    void *m=mon_at(p,slot);
    return m && R16(m,0x10) && FN(0x021BBABC,u32,void*)(m);
}

static int pivot_has_bench(void *p) {
    unsigned count=R8(p,0x18);
    if(count>6) return 0;
    for(unsigned slot=1;slot<count;++slot) if(pivot_ready(p,slot)) return 1;
    return 0;
}

static int pivot_usable(void *npc,void *m,unsigned move,unsigned slot) {
    return FN(0x021BB4C4,u32,void*,u32)(m,slot) &&
           !FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,m,move,0);
}

static int pivot_has_move(void *npc,void *m) {
    for(unsigned slot=0;slot<4;++slot) {
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,slot);
        if(pivot_move(move) && pivot_usable(npc,m,move,slot)) return 1;
    }
    return 0;
}

static unsigned pivot_priority(void *flow,void *mon,unsigned move) {
    return FN(0x021A0AC0,u32,void*,u32,void*)(flow,move,mon);
}

/* Use the action already supplied to voluntary-switch planning. Switches
 * and items happen before attacks. A tie cannot replace a reliable switch. */
static int pivot_first(void *flow,void *m,void *player,unsigned move,u32 word) {
    if((word&15)!=1) return 0;
    unsigned opponent_move=(word>>7)&65535;
    if(!opponent_move || opponent_move>=560) return 0;
    unsigned np=pivot_priority(flow,m,move),pp=pivot_priority(flow,player,opponent_move);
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

static int pivot_can_act(void *flow,void *m) {
    return R16(m,0x10) && !active_condition(m,1) && !active_condition(m,2) &&
           !active_condition(m,25) && !active_condition(m,26) &&
           !active_condition(m,33) &&
           !(ability(m)==54 && FN(0x021BBB1C,u32,void*,u32)(m,12));
}

static unsigned pivot_hit(void *flow,void *m,void *player,unsigned move) {
    u32 param[5];
    FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,m,param);
    return hit_percent(flow,m,player,param);
}

/* Effect 228 registers a post-hit callback only. The weather attacks listed
 * here register accuracy/secondary effects; plain minimum power is valid. */
static int pivot_plain_power(unsigned move) {
    return pivot_move(move) || move==59 || move==87 || move==280 || move==542 ||
           ordinary_damage(move);
}

static int pivot_targetable(void *player) {
    return R16(player,0x10) && !FN(0x021BBB70,u32,void*)(player);
}

static unsigned pivot_escape_move(void *flow,void *npc,void *m,void *player,u32 player_word) {
    if(!pivot_can_act(flow,m) || !pivot_targetable(player)) return 0;
    unsigned chosen=0,best_hit=0,best_damage=0;
    for(unsigned slot=0;slot<4;++slot) {
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,slot);
        if(!pivot_move(move) || !pivot_usable(npc,m,move,slot) ||
           !pivot_first(flow,m,player,move,player_word) || !actual_effect(flow,m,player,move))
            continue;
        unsigned hit=pivot_hit(flow,m,player,move);
        if(!hit || hit<best_hit) continue;
        unsigned damage=native_damage(flow,m,player,move);
        if(hit>best_hit || damage>best_damage) {
            chosen=move;
            best_hit=hit;
            best_damage=damage;
        }
    }
    return chosen;
}

static u32 pivot_action(void *flow,void *npc,void *m,unsigned move) {
    u32 backup[6],word=0;
    unsigned target=FN(0x021BE160,u32,void*,void*,void*,u32,u32*)
        (PTR(flow,4),PTR(npc,4),m,move,backup);
    if(target>=6) return 0;
    FN(0x021BE238,void,u32*,u32,u32)(&word,move,target);
    return word==(1u|(move<<7)|(target<<4)) ? word : 0;
}

static void pivot_remember(void *flow,void *m,void *target,unsigned move) {
    pivot_request=(PivotRequest){flow,R32(flow,0x10),state.generation,R8(m,0x19),
                                 R8(target,0x19),move};
}

/* Effect 228 schedules work 0x29 -> 021AE3D8. That work sets flow+14
 * when suspending execution to select a replacement for the living actor.
 * The post-hit switch flag is shared with Baton Pass and Eject Button;
 * Eject Button uses work 0, and cannot satisfy the suspended-work check. */
static int pivot_replacement(void *flow,void *client,void *p,u8 *indices,unsigned count) {
    if(!pivot_request.move || pivot_request.flow!=flow || pivot_request.turn!=R32(flow,0x10) ||
       pivot_request.generation!=state.generation || !(R8(flow,0x78A)&8) ||
       R32(flow,0x14)!=1 || R8(client,0x1BB)!=1) return 0;
    unsigned position=FN(0x0219CB98,u32,void*,u32,u32)(PTR(flow,4),1,0);
    if(position>=6 || R8(client,0x1BE)!=position) return 0;
    void *current=mon_at(p,0);
    if(!current || !R16(current,0x10) || R8(current,0x19)!=pivot_request.actor) return 0;
    unsigned replacement=pivot_request.replacement;
    pivot_request.move=0;
    for(unsigned i=0;i<count;++i) {
        unsigned slot=indices[i];
        if(slot && pivot_ready(p,slot) && R8(mon_at(p,slot),0x19)==replacement) {
            indices[0]=slot;
            return 1;
        }
    }
    return 0;
}

typedef struct {
    u8 slot, priority, hit, penalty, loses_boost, ko;
} PivotAttack;

static unsigned pivot_self_penalty(void *m,unsigned move) {
    unsigned a=ability(m);
    unsigned penalty=move_field(move,30) && a!=69 && a!=98;
    /* The scalar getter's second and third stat slots index the record
     * incorrectly. All supported move records have the verified 36-byte layout. */
    if(move_field(move,1)!=7 || (int)move_field(move,17)>=0 || a==126) return penalty;
    u32 raw[9];
    FN(0x0204B014,void,void*,u32,u32)(raw,0x15,move);
    for(unsigned i=0;i<3;++i) {
        unsigned stat=R8(raw,21+i),stage=stat>=1 && stat<=7 ? R8(m,0xFB+stat) : 0;
        int delta=(signed char)R8(raw,24+i);
        if(delta<0 && stage) ++penalty;
    }
    return penalty;
}

static int pivot_better(PivotAttack a,PivotAttack b) {
    if(a.ko!=b.ko) return a.ko>b.ko;
    if(a.loses_boost!=b.loses_boost) return a.loses_boost<b.loses_boost;
    if(a.hit!=b.hit) return a.hit>b.hit;
    return a.penalty<b.penalty;
}

/* Compare attacks in the same action-priority bracket. Preserve the native
 * bracket maximum, other priorities, status choices, and unusable scores. */
static void pivot_ko_scores(void *ai,void *flow,void *m,void *player) {
    if(!(R32(ai,0x40)&2) || !pivot_can_act(flow,m) || !pivot_targetable(player) ||
       FN(0x021BCCBC,u32,void*)(player) || usable_item(flow,player,230) ||
       (R16(player,0x10)==R16(player,0xE) && (usable_item(flow,player,275) ||
        (ability(player)==5 && !breaks_ability(m))))) return;
    void *npc=PTR(PTR(flow,4),0x14);
    int *scores=(int*)((u8*)ai+4);
    PivotAttack attacks[4];
    unsigned count=0,stages=0;
    for(unsigned i=0;i<7;++i) {
        unsigned value=R8(m,0xFC+i);
        if(value>6 && value<=12) stages+=value-6;
    }
    int retain=stages>=2 && pivot_has_bench(party(flow,1)) && pivot_has_bench(party(flow,0));
    for(unsigned slot=0;slot<4;++slot) {
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,slot);
        if(scores[slot]<=0 || !move || move>=560 || !move_field(move,2) ||
           !pivot_usable(npc,m,move,slot) || !pivot_plain_power(move)) continue;
        attacks[count++]=(PivotAttack){slot,pivot_priority(flow,m,move),0,0,
                                      retain && pivot_move(move),0};
    }
    unsigned handled=0;
    for(unsigned i=0;i<count;++i) {
        if(handled&(1u<<i)) continue;
        unsigned group=0;
        int top=0;
        for(unsigned j=i;j<count;++j) if(attacks[i].priority==attacks[j].priority) {
            group|=1u<<j;
            int score=scores[attacks[j].slot];
            if(score>top) top=score;
        }
        handled|=group;
        if(!(group&(group-1)) || top<2) continue;
        unsigned best=4;
        for(unsigned j=i;j<count;++j) if(group&(1u<<j)) {
            PivotAttack *a=&attacks[j];
            unsigned move=FN(0x021BB400,u32,void*,u32)(m,a->slot);
            if(native_damage(flow,m,player,move)<R16(player,0x10)) continue;
            a->hit=pivot_hit(flow,m,player,move);
            if(!a->hit) continue;
            a->ko=1;
            a->penalty=pivot_self_penalty(m,move);
            if(best==4 || pivot_better(*a,attacks[best]) ||
               (!pivot_better(attacks[best],*a) && scores[a->slot]>scores[attacks[best].slot]))
                best=j;
        }
        if(best==4) continue;
        int best_native_score=scores[attacks[best].slot];
        for(unsigned j=i;j<count;++j) if(group&(1u<<j)) {
            PivotAttack a=attacks[j];
            if(pivot_better(attacks[best],a)) {
                if(scores[a.slot]==top) scores[a.slot]=top-1;
            } else if(scores[a.slot]==best_native_score) {
                scores[a.slot]=top;
            }
        }
    }
}
