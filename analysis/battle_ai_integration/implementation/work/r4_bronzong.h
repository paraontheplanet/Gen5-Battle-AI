/* Support Bronzong sets Trick Room and Electrode sets screens. Both can
 * finish a target with their other attack or use Explosion to bring in a teammate.
 * Query callers own query_begin/end; no move/field event is executed here. */
enum { BR_NONE=0, BR_SETUP=1, BR_ROOM=2, BR_EXPLODE=3, BR_ESCAPE=4, BR_GYRO=5,
       BR_OVERHEAT=6 };
enum { BI_OK=0, BI_MOVE=1, BI_REFLECT=2, BI_LOCK=3, BI_DAMP=4,
       BI_ASLEEP=5, BI_FROZEN=6 };
enum { SUPPORT_ELECTRODE=101, SUPPORT_OVERHEAT=315 };
typedef struct { unsigned move,phase,issue; } R4Role;

static int r4_bronzong_match(void *m) {
    if(!m || !R16(m,0x10) || R16(m,0xC)!=437 || active_condition(m,25)) return 0;
    unsigned mask=0;
    for(unsigned k=0;k<4;++k) {
        unsigned v=FN(0x021BB400,u32,void*,u32)(m,k);
        if(v==153) mask|=1;
        else if(v==433) mask|=2;
        else if(v==446 || v==115 || v==113) mask|=4;
        else if(v && v!=GYRO_BALL) return 0;
    }
    return mask==7;
}
static int r4_electrode_match(void *m) {
    if(!m || R16(m,0xC)!=SUPPORT_ELECTRODE || !R16(m,0x10) || active_condition(m,25)) return 0;
    unsigned mask=0;
    for(unsigned k=0;k<4;++k) {
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,k);
        switch(move) {
        case 153: mask|=1;break;
        case 115: mask|=2;break;
        case 113: mask|=4;break;
        case SUPPORT_OVERHEAT: mask|=8;break;
        default: return 0;
        }
    }
    return mask==15;
}
static int r4_support_match(void *m) {
    return r4_bronzong_match(m) || r4_electrode_match(m);
}
static int r4_support_usable(void *npc,void *m,unsigned move) {
    unsigned slot=move && move<560 ? FN(0x021BB6B8,u32,void*,u32)(m,move) : 4;
    return slot<4 && FN(0x021BB4C4,u32,void*,u32)(m,slot) &&
           !FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,m,move,0);
}
static int bronzong_stab_weakness(void *flow,void *m,void *player) {
    u8 first,second;
    FN(0x021BB6E8,void,void*,u8*,u8*)(player,&first,&second);
    unsigned types[2]={first,second};
    int heatproof=ability(m)==85 && !breaks_ability(player);
    for(unsigned k=0;k<2;++k) {
        unsigned type=types[k];
        if(k && type==first) break;
        unsigned neutral=(type==9 && heatproof) ? 4 : 3;
        if(type_effect(flow,player,m,type,0)>neutral) return 1;
    }
    return 0;
}
static int support_ko(void *flow,void *npc,void *m,void *player,unsigned move) {
    if(!r4_support_usable(npc,m,move) || !pivot_can_act(flow,m) ||
       !pivot_targetable(player) || FN(0x021BCCBC,u32,void*)(player)) return 0;
    unsigned hp=R16(player,0x10);
    if(usable_item(flow,player,230) || (hp==R16(player,0xE) &&
       (usable_item(flow,player,275) || (ability(player)==5 && !breaks_ability(m))))) return 0;
    return pivot_hit(flow,m,player,move)>=move_field(move,4) &&
           native_damage(flow,m,player,move)>=hp;
}
static int support_faster(void *flow,void *m,void *player) {
    /* Order speed includes Trick Room. Gyro Ball's damage uses real speed. */
    return setup_order_speed(flow,m,0,0)>setup_order_speed(flow,player,0,0);
}
static unsigned electrode_screen(void *flow,void *npc,void *m,void *player) {
    int reflect=!r4_side_count(flow,1,0) && r4_support_usable(npc,m,115);
    int light=!r4_side_count(flow,1,1) && r4_support_usable(npc,m,113);
    if(reflect && light) return setup_inferred_categories(player)==SETUP_SPECIAL ? 113 : 115;
    if(reflect) return 115;
    return light ? 113 : 0;
}
static R4Role r4_support_plan(void *flow,void *npc,void *m,void *player) {
    R4Role r={0};
    if(!r4_support_match(m)) return r;
    ++bronzong_diag.probes;bronzong_diag.matched=1;
    if((active_condition(m,23) && FN(0x021CEB00,u32,u32)(condition(m,23))!=153) ||
       (r4_choice(flow,m) && FN(0x021CEB00,u32,u32)(condition(m,27))!=153)) r.issue=BI_LOCK;
    if(active_condition(m,1)) r.issue=BI_FROZEN;
    else if(active_condition(m,2) && !immediate_sleep_cure(m,player)) r.issue=BI_ASLEEP;
    int taunted=active_condition(m,11);
    int electrode=R16(m,0xC)==SUPPORT_ELECTRODE;
    if(!r.issue && taunted) {
        unsigned attack=electrode ? SUPPORT_OVERHEAT : GYRO_BALL;
        if(support_ko(flow,npc,m,player,attack)) {
            r.move=attack;r.phase=electrode ? BR_OVERHEAT : BR_GYRO;return r;
        }
        r.issue=BI_MOVE;
    }
    if(!r.issue && electrode) {
        /* BattleMon's turns-on-field counter resets on appearance. */
        if(!R16(m,0x146) && support_faster(flow,m,player) &&
           support_ko(flow,npc,m,player,SUPPORT_OVERHEAT)) {
            r.move=SUPPORT_OVERHEAT;r.phase=BR_OVERHEAT;return r;
        }
        r.move=electrode_screen(flow,npc,m,player);
        if(r.move) { r.phase=BR_SETUP;return r; }
    }
    if(!r.issue && !electrode) {
        int room_active=FN(0x021D61B4,u32,u32)(1)!=0;
        unsigned previous=FN(0x021BC6E8,u32,void*)(m);
        int just_set_room=room_active && previous==433, after_gyro=previous==GYRO_BALL;
        if(room_active && (just_set_room || after_gyro) &&
           support_faster(flow,m,player) && support_ko(flow,npc,m,player,GYRO_BALL)) {
            r.move=GYRO_BALL;r.phase=BR_GYRO;return r;
        }
        if(!room_active && !after_gyro && bronzong_stab_weakness(flow,m,player) &&
           r4_support_usable(npc,m,433)) {
            r.move=433;r.phase=BR_ROOM;return r;
        }
        if(!just_set_room && !after_gyro) for(unsigned k=0;k<4;++k) {
            unsigned v=FN(0x021BB400,u32,void*,u32)(m,k),client=1,effect;
            if(v==446) { client=0;effect=8; }
            else if(v==115) effect=0;
            else if(v==113) effect=1;
            else continue;
            if(r4_side_count(flow,client,effect)) continue;
            if(!r4_support_usable(npc,m,v)) { r.issue=BI_MOVE;break; }
            if(reflected(v) && ability(player)==156 && !breaks_ability(m)) {
                r.issue=BI_REFLECT;break;
            }
            r.move=v;r.phase=BR_SETUP;return r;
        }
        if(!r.issue && !room_active && !after_gyro) {
            if(r4_support_usable(npc,m,433)) { r.move=433;r.phase=BR_ROOM;return r; }
            r.issue=BI_MOVE;
        }
    }
    if(r.issue!=BI_ASLEEP && r.issue!=BI_FROZEN && r4_support_usable(npc,m,153)) {
        if(ability(m)==6 || (ability(player)==6 && !breaks_ability(m))) r.issue=BI_DAMP;
        else { r.move=153;r.phase=BR_EXPLODE;return r; }
    }
    if(!r.issue) r.issue=BI_MOVE;
    r.phase=BR_ESCAPE;return r;
}
static void r4_bronzong_record(void *flow,const R4Role *r) {
    bronzong_diag.turn=R32(flow,0x10);bronzong_diag.move=r->move;
    bronzong_diag.phase=r->phase;bronzong_diag.issue=r->issue;
}
static int r4_support_write(void *server,void *flow,void *npc,void *m) {
    u32 *actions=(u32*)((u8*)server+0xB4),*client_word=(u32*)((u8*)npc+0x12C);
    void *endpoint=PTR(server,0x20);u32 word=actions[3];
    bronzong_diag.original_word=word;bronzong_diag.final_word=word;
    if(R8(server,0xE4)!=1 || R8(server,0xE5)!=1 || (word&15)!=1 ||
       word!=*client_word || word>>23) { bronzong_diag.validation=1;return 1; }
    if(!endpoint || R32(endpoint,8)!=4) { bronzong_diag.validation=2;return 1; }
    u32 *payload=PTR(endpoint,4);
    if(!payload || *payload!=word) { bronzong_diag.validation=3;return 1; }
    void *player=mon_at(party(flow,0),0);
    if(!player || !R16(player,0x10) || !query_begin()) {
        bronzong_diag.validation=4;return 1;
    }
    R4Role r=r4_support_plan(flow,npc,m,player);r4_bronzong_record(flow,&r);
    if(!r.move) { query_end();return 0; }
    /* Native target calculation needs its own six-word RNG backup. Passing
       the client's AI LCG storage here would silently corrupt that generator. */
    u32 rng_backup[6],replacement=0;
    unsigned target=FN(0x021BE160,u32,void*,void*,void*,u32,u32*)
        (PTR(flow,4),PTR(npc,4),m,r.move,rng_backup);
    FN(0x021BE238,void,u32*,u32,u32)(&replacement,r.move,target);
    query_end();
    if(target>6 || replacement!=(1u|(r.move<<7)|(target<<4))) {
        bronzong_diag.validation=5;return 1;
    }
    actions[3]=replacement;*payload=replacement;*client_word=replacement;
    bronzong_diag.target=target;bronzong_diag.final_word=replacement;
    ++bronzong_diag.move_writes;
    shin_diag.original_word=word;shin_diag.final_word=replacement;
    shin_diag.current_id=R8(m,0x19);shin_diag.stage=D_ROLE;
    return 1;
}
static void r4_bronzong_escape(void *flow,void *npc,void *p,void *player,
                              const ShinInput *in,ShinResult *result) {
    void *m=mon_at(p,in->current);
    if(!r4_bronzong_match(m)) return;
    R4Role r=r4_support_plan(flow,npc,m,player);r4_bronzong_record(flow,&r);
    if(r.phase!=BR_ESCAPE || result->stage==SHIN_SWITCH) return;
    /* A still-usable Encore lock keeps its agreed policy and single coin.
       Do not turn a failed low-HP 50% draw into a second, certain escape. */
    if(active_condition(m,23) &&
       r4_support_usable(npc,m,FN(0x021CEB00,u32,u32)(condition(m,23)))) return;
    ++bronzong_diag.escape_evals;
    unsigned incoming=in->incoming.id,target=255;
    int measured=incoming && move_field(incoming,2) && ordinary_damage(incoming);
    for(unsigned id=0;id<24;++id) for(unsigned i=0;i<in->count;++i) {
        if(i==in->current || !in->party[i].hp || in->party[i].roster_id!=id ||
           (in->excluded_mask&(1u<<i))) continue;
        void *candidate=mon_at(p,i);
        if(!r4_encore_ready(npc,candidate,player)) continue;
        if(measured && r4_damage_max(flow,player,candidate,incoming)>=R16(candidate,0x10)) continue;
        if(target==255 || result->scores[i]>result->scores[target]) target=i;
    }
    if(target==255) return;
    result->target=target;result->best_score=result->scores[target];
    result->stage=SHIN_SWITCH;result->trigger=TR_ROLE_BLOCKED;
    bronzong_diag.target=target;
}
