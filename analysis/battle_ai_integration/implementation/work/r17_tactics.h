static int phaze_hazard(void *flow,void *reserve,unsigned layers) {
    unsigned ab=active_condition(reserve,16) ? 0 : ability(reserve);
    if(ab==98) layers&=2; /* Magic Guard blocks both damaging hazards. */
    if(layers&4) return 1; /* Stealth Rock is effective regardless of grounding. */
    u8 one,two;
    FN(0x021BB6E8,void,void*,u8*,u8*)(reserve,&one,&two);
    if(!grounded_override(flow,reserve) &&
       (one==2 || two==2 || ability(reserve)==26 || balloon_immune(flow,reserve))) return 0;
    return (layers&1) || ((layers&2) && one!=3 && two!=3 && one!=8 && two!=8 &&
                         !FN(0x021BC1E8,u32,void*)(reserve));
}

static int phaze_reasons(void *flow,void *m,void *foe,unsigned move) {
    if(active_condition(foe,21) || !pivot_targetable(foe)) return 0;
    unsigned ab=active_mold_breaker(m) || active_condition(foe,16) ? 0 : ability(foe);
    if(ab==21) return 0; /* Suction Cups. */
    if(move==18 || move==46) {
        if(ab==156 || (move==46 && ab==43)) return 0;
        unsigned limit=132;
        for(void *node=*(void**)0x021DB8D8;node && limit;node=PTR(node,4),--limit)
            if(!R32(node,0x10) && R16(node,0x38)==277 && R8(node,0x3A)==R8(foe,0x19))
                return 0; /* Active Magic Coat move event. */
    } else {
        if(FN(0x021BCCBC,u32,void*)(foe) ||
           !r17_ai_type(flow,R8(m,0x19),R8(foe,0x19),move)) return 0;
    }

    void *p=party(flow,0);
    unsigned count=R8(p,0x18);
    if(count>6) return 0;
    unsigned layers=0;
    for(unsigned i=0;i<3;++i)
        if(FN(0x021AC550,u32,void*,u32,u32)(flow,R8(foe,0x19),6+i)) layers|=1u<<i;
    int ready=0,hazard=0;
    for(unsigned slot=1;slot<count;++slot)
        if(pivot_ready(p,slot)) {
            ready=1;
            hazard|=phaze_hazard(flow,mon_at(p,slot),layers);
        }
    if(!ready) return 0;
    unsigned boost=0;
    for(unsigned i=0;i<7;++i) {
        unsigned stage=R8(foe,0xFC+i);
        if(stage>6) boost+=stage-6;
    }
    int sleep=active_condition(foe,2) && R8(foe,0xAE);
    return (boost>=2)+hazard+sleep;
}

static int full_hp_protection(void *flow,void *m,void *attacker) {
    return R16(m,0x10)==R16(m,0xE) &&
        (usable_item(flow,m,275) ||
         (ability(m)==5 && !active_condition(m,16) && !active_mold_breaker(attacker)));
}

static int phaze_certain_ko(void *flow,void *m,void *foe,unsigned move) {
    unsigned attack=setup_player_lock(flow,foe);
    if(!attack || !move_field(attack,2) || !ordinary_damage(attack) ||
       multihit_kind(attack) || FN(0x021BCCBC,u32,void*)(m) ||
       full_hp_protection(flow,m,foe) ||
       !pivot_first(flow,foe,m,attack,1u|(move<<7))) return 0;
    return pivot_hit(flow,foe,m,attack)==100 &&
           native_damage(flow,foe,m,attack)>=R16(m,0x10);
}

static int bastiodon_role_259(void *m) {
    if(FN(0x021BB384,u32,void*)(m)!=411) return 0;
    /* This unique set signature was checked against every current a256 record.
     * Read the base moves so temporary battle replacements cannot grant it. */
    unsigned mask=0;
    for(unsigned slot=0;slot<4;++slot) switch(FN(0x021BB410,u32,void*,u32)(m,slot)) {
    case 368: mask|=1;break;
    case 156: mask|=2;break;
    case 90: mask|=4;break;
    case 86: mask|=8;break;
    }
    return mask==15;
}

static int retaliation_score(void *ai,void *flow,void *m,void *foe,unsigned move,int score) {
    if(score<=0 || !r17_ai_type(flow,R8(m,0x19),R8(foe,0x19),move)) return score;
    if(score>99) score=99;
    unsigned status=0;
    for(unsigned slot=0;slot<4;++slot) {
        unsigned known=FN(0x021BB400,u32,void*,u32)(foe,slot);
        if(known && !move_field(known,2)) ++status;
    }
    if(status>=3) return score;
    if(move==368) {
        if(setup_order_speed(flow,m,0,0)>=setup_foe_speed(flow,foe)) return score;
    } else {
        unsigned category=setup_inferred_categories(foe);
        if(category!=(move==68 ? SETUP_PHYSICAL : SETUP_SPECIAL)) return score;
    }
    if(full_hp_protection(flow,m,foe)) {
        u8 one,two;
        FN(0x021BB6E8,void,void*,u8*,u8*)(foe,&one,&two);
        if(type_effect(flow,foe,m,one,0)>=4 || (one!=two && type_effect(flow,foe,m,two,0)>=4))
            return 102;
    }
    if(move==368 && bastiodon_role_259(m) && R32(ai,0xCC)<64) return 101;
    return score;
}

static void phaze_retaliation_scores(void *ai,void *flow,void *m,void *foe) {
    if(!(R32(ai,0x40)&4)) return;
    void *npc=PTR(PTR(flow,4),0x14);
    for(unsigned slot=0;slot<4;++slot) {
        int *score=(int*)((u8*)ai+4+4*slot);
        if(*score<=0) continue;
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,slot);
        if((!phaze_move(move) && !retaliation_move(move)) ||
           !pivot_usable(npc,m,move,slot)) continue;
        if(retaliation_move(move)) {
            *score=retaliation_score(ai,flow,m,foe,move,*score);
            continue;
        }
        int status=move==18 || move==46;
        int reasons=phaze_reasons(flow,m,foe,move);
        if(reasons && phaze_certain_ko(flow,m,foe,move)) reasons=0;
        if(status) {
            if(!reasons) *score-=*score>=3 ? 3 : *score;
            else if(*score>=100) *score=99+reasons;
        } else *score+=reasons;
    }
}
