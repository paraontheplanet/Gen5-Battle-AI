enum { HP1_PRIORITY_ROLL_LIMIT=179, ACCELEROCK=328, FEINT=364 };

static int priority_fake_out_ready(void *mon,unsigned move) {
    /* The native Fake Out failure event uses this appearance flag. */
    return move!=SETUP_FAKE_OUT || !FN(0x021BBB1C,u32,void*,u32)(mon,0);
}

static unsigned priority_foe_action(void *ai,void *flow,void *m,void *player) {
    if(active_condition(player,23)) {
        unsigned lock=FN(0x021CEB00,u32,u32)(condition(player,23));
        if(setup_known_usable(player,lock)) {
            if(!move_field(lock,2) || !priority_fake_out_ready(player,lock) ||
               !actual_effect(flow,player,m,lock)) return 0;
            return pivot_priority(flow,player,lock);
        }
    }
    /* An unrevealed attack is assumed to have normal priority. */
    unsigned target=R8(ai,0x95),priority=SETUP_NEUTRAL_PRIORITY;
    for(unsigned k=0;k<4;++k) {
        unsigned move=R16(ai,0x4C+8*target+2*k);
        if(!setup_known_usable(player,move) || !move_field(move,2) ||
           !priority_fake_out_ready(player,move)) continue;
        unsigned foe=pivot_priority(flow,player,move);
        if(foe>priority && actual_effect(flow,player,m,move)) priority=foe;
    }
    return priority;
}

static void hp1_priority_scores(void *ai,void *flow,void *m,void *player) {
    /* Share the native scoring byte across all eligible slots. */
    if(R16(m,0x10)!=1 || !(R32(ai,0x40)&2) || R32(ai,0xCC)>=HP1_PRIORITY_ROLL_LIMIT ||
       !pivot_can_act(flow,m) || !pivot_targetable(player) ||
       FN(0x021BCCBC,u32,void*)(player)) return;

    unsigned speed=setup_order_speed(flow,m,0,0);
    u32 saved=setup_suspend_player_item(player);
    unsigned foe_speed=setup_order_speed(flow,player,0,0);
    setup_resume_player_item(player,saved);
    if(speed>=foe_speed) return;

    unsigned foe_priority=priority_foe_action(ai,flow,m,player);
    if(foe_priority<SETUP_NEUTRAL_PRIORITY) return;
    void *npc=PTR(PTR(flow,4),0x14);
    int *scores=(int*)((u8*)ai+4);
    for(unsigned slot=0;slot<4;++slot) {
        if(scores[slot]<=0 || scores[slot]>=104) continue;
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,slot);
        if(!move || move>=560 || !move_field(move,2) || !pivot_usable(npc,m,move,slot) ||
           pivot_priority(flow,m,move)<=foe_priority) continue;
        /* Accelerock has legacy trapping events, and Feint breaks protection.
         * Both have fixed power. Fake Out's use window is checked separately. */
        if(!priority_fake_out_ready(m,move) ||
           (move!=ACCELEROCK && move!=FEINT && move!=SETUP_FAKE_OUT &&
            !ordinary_damage(move))) continue;
        unsigned damage=native_damage(flow,m,player,move);
        if(damage && damage<R16(player,0x10) && pivot_hit(flow,m,player,move))
            scores[slot]+=2;
    }
}
