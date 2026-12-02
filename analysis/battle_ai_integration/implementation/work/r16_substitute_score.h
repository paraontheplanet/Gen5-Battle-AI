enum { SUBSTITUTE_MOVE=164, BRIGHT_POWDER=213, SNOW_CLOAK=81, HAIL_WEATHER=3 };

static int substitute_evasion(void *flow,void *m) {
    return R8(m,0x102)>6 || usable_item(flow,m,BRIGHT_POWDER) ||
        (ability(m)==SNOW_CLOAK && !active_condition(m,16) &&
         FN(0x021AC508,u32,void*)(flow)==HAIL_WEATHER);
}

static int substitute_rank_score(void *ai,void *flow,void *npc,void *m) {
    unsigned own=ability(m);
    int best=100+(R32(ai,0xCC)<230);
    const int *scores=(const int*)((u8*)ai+4);
    for(unsigned k=0;k<4;++k) {
        int score=scores[k];
        if(score<=best || score>102 || prevention_diag.penalty[k]) continue;
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,k);
        int stage=setup_attack_stage(flow,npc,m,move);
        if((setup_dance_can_raise(m,move,own) ||
            (own!=SETUP_CONTRARY && stage>=0 && stage<12)) &&
           recovery_usable(npc,m,move,k)) best=score;
    }
    return best;
}

static void substitute_score(void *ai,void *flow,void *m,void *player) {
    if(!(R32(ai,0x40)&4)) return;
    unsigned slot=FN(0x021BB6B8,u32,void*,u32)(m,SUBSTITUTE_MOVE);
    if(slot>=4) return;
    int *score=(int*)((u8*)ai+4+4*slot);
    void *npc=PTR(PTR(flow,4),0x14);
    if(*score<=0 || !recovery_usable(npc,m,SUBSTITUTE_MOVE,slot)) return;
    if(*score>1) --*score;
    unsigned cost=R16(m,0xE)/4;
    if(!cost || R16(m,0x10)<=cost || FN(0x021BCCBC,u32,void*)(m)) return;

    unsigned lock=setup_player_lock(flow,player),lock_damage=0;
    unsigned foe_priority=SETUP_NEUTRAL_PRIORITY;
    int bypass=0,sleep_hazard=0;
    for(unsigned k=0;k<(lock ? 1u : 4u);++k) {
        unsigned move=lock ? lock : FN(0x021BB400,u32,void*,u32)(player,k);
        if(!setup_known_usable(player,move)) continue;
        /* Anticipate the planned sound bypass when deciding whether to
         * create a doll. Only counters may use unrevealed moves. */
        int sound_attack=move_field(move,2) && move_flag(move,8);
        if(substitute_bypass_threat(flow,m,player,move) ||
           (sound_attack && actual_effect(flow,player,m,move))) bypass=1;
        if(!lock) {
            unsigned target=R8(ai,0x95),j=0;
            while(j<4 && R16(ai,0x4C+8*target+2*j)!=move) ++j;
            if(j==4) continue;
        }
        if(move==173 || move==214) sleep_hazard=1;
        if(!move_field(move,2) || !priority_fake_out_ready(player,move)) continue;
        unsigned priority=pivot_priority(flow,player,move);
        if(priority>foe_priority && actual_effect(flow,player,m,move)) foe_priority=priority;
    }

    unsigned speed=setup_order_speed(flow,m,0,0),foe_speed=setup_foe_speed(flow,player);
    unsigned priority=pivot_priority(flow,m,SUBSTITUTE_MOVE);
    int reliable=!setup_npc_unreliable_order(flow,m) && ability(player)!=100;
    int first=setup_first(speed,foe_speed,priority,foe_priority,reliable);
    if(!first || bypass) {
        if(*score>1 && (!first || !prevention_diag.penalty[slot])) --*score;
        return;
    }
    if(prevention_diag.penalty[slot] || R32(ai,0xCC)>255) return;

    /* The target score supersedes the rounded-percent HP deductions only
     * in a favorable situation, so 37/145 can pay the actual 36 HP cost. */
    int target=0;
    if(substitute_evasion(flow,m)) target=103;
    else if((lock && setup_encore_safe(flow,m,player,lock,&lock_damage)) ||
            (active_condition(player,2) && !sleep_hazard && !immediate_sleep_cure(player,m)))
        target=substitute_rank_score(ai,flow,npc,m);
    if(*score<target) *score=target;
}
