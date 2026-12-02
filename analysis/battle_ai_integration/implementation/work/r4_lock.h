/* R4: evaluate an effective Choice lock as an actual restriction. This is
 * deliberately local to confirmed locks; unrelated Shin decisions and the
 * move-selection AI are unchanged. Query callers own query_begin/end. */
typedef struct { unsigned move, damage, pp, reason; } R4Lock;

/* Projection shared by confirmed Choice and Encore attack restrictions. Keep
 * slot IDs intact: Shin's original loop stops at the first zero move ID. */
static void r4_lock_project(void *flow,void *npc,void *current,
                            ShinInput *in,unsigned move,unsigned pp) {
    for(unsigned k=0;k<4;++k) {
        unsigned v=in->party[in->current].moves[k].id;
        if(v==move && pp &&
           !FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,current,v,0)) {
            shin_diag.lock_usable_mask|=1u<<k;
            if(move==284 || move==323)
                in->party[in->current].moves[k].power=hp_move_power(flow,current,move);
        } else in->party[in->current].moves[k].power=0;
    }
}

static int r4_choice(void *flow,void *m) {
    unsigned item=R16(m,0x12);
    return active_condition(m,27) && (item==220 || item==287 || item==297) &&
           usable_item(flow,m,item);
}
static unsigned r4_damage_max(void *flow,void *a,void *d,unsigned move) {
    if(!actual_effect(flow,a,d,move)) return 0;
    PowerEvent s;if(!power_begin(&s,a,move)) return 0;
    /* Native AICalcDamage's final flag selects the full damage roll. Probed
       independently against the R3 minimum roll; neither consumes RNG. */
    unsigned v=acrobatics_ai_damage(flow,R8(a,0x19),R8(d,0x19),move,1,1);
    power_end(&s);return v;
}
static unsigned r4_weighted_damage(void *flow,void *a,void *d,unsigned move,unsigned damage) {
    u32 param[5];FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,a,param);
    return damage*hit_percent(flow,a,d,param);
}
static void r4_lock_prepare(void *flow,void *npc,void *p,void *player,
                            ShinInput *in,R4Lock *lock) {
    *lock=(R4Lock){0};
    void *current=mon_at(p,in->current);
    if(!r4_choice(flow,current)) return;
    unsigned move=FN(0x021CEB00,u32,u32)(condition(current,27));
    unsigned slot=move && move<560 ? FN(0x021BB6B8,u32,void*,u32)(current,move) : 4;
    if(slot>=4) return;
    lock->move=move;lock->pp=FN(0x021BB4C4,u32,void*,u32)(current,slot);
    shin_diag.lock_kind=1;shin_diag.locked_move=move;shin_diag.locked_pp=lock->pp;
    /* Repeated status-move utility belongs to the separate Encore/role work.
       This first revision does not reinterpret a live status lock as stalled. */
    if(lock->pp && !move_field(move,2)) { shin_diag.lock_hold_reason=5;return; }
    /* Keep IDs and slot positions for diagnostics/effect arrays. A zero power
       removes an unavailable attack from scoring without introducing a null
       hole that would terminate Shin's original move loop. */
    r4_lock_project(flow,npc,current,in,move,lock->pp);
    if(!lock->pp) { lock->reason=TR_CHOICE_PP;return; }
    if(!move_field(move,2) || !ordinary_damage(move) ||
       FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,current,move,0)) return;
    lock->damage=native_damage(flow,current,player,move);
    shin_diag.lock_move_damage=lock->damage;
    /* A finishing attack remains available to the existing KO/order veto.
       Do not change move selection or force a pivot merely for overkill. */
    if(lock->damage>=R16(player,0x10)) { shin_diag.lock_hold_reason=1;return; }
    if(in->choice_trigger==TR_CHOICE_POWER) lock->reason=TR_CHOICE_POWER;
    else if(actual_effect(flow,current,player,move)<=2) {
        lock->reason=TR_CHOICE_LOCK;
        in->choice_trigger=TR_CHOICE_LOCK; /* Ordinary score/HP gates still apply. */
    }
}
static void r4_lock_finish(void *flow,void *npc,void *p,void *player,
                           const ShinInput *in,const R4Lock *lock,ShinResult *r) {
    if(!lock->reason || r->stage==SHIN_SWITCH || in->yawn) return;
    void *current=mon_at(p,in->current);
    if(R16(current,0x10)<(R16(current,0xE)>>2)) { shin_diag.lock_hold_reason=2;return; }
    unsigned incoming=in->incoming.id;
    /* A new override must have a known ordinary direct attack for entry.
       Status/self/field/non-fight actions can change the next-turn threat;
       keep the corrected ordinary Shin evaluation for those cases. */
    if(!incoming || !move_field(incoming,2) || !ordinary_damage(incoming)) {
        shin_diag.lock_hold_reason=3;return;
    }
    unsigned current_value=lock->pp ? r4_weighted_damage(flow,current,player,lock->move,lock->damage) : 0;
    unsigned target=255,best=0,bestmove=0,bestentry=0;
    for(unsigned id=0;id<24;++id) for(unsigned i=0;i<in->count;++i) {
        if(i==in->current || !in->party[i].hp || in->party[i].roster_id!=id ||
           (in->excluded_mask&(1u<<i))) continue;
        void *m=mon_at(p,i);
        /* Do not treat an unusable sleeping/frozen reserve as if its best
           attack were immediately available. Sleep Talk is not a guarantee
           that the strongest attack will be selected. */
        if(active_condition(m,1) ||
           (active_condition(m,2) && !immediate_sleep_cure(m,player)) || ability(m)==54) continue;
        unsigned entry=incoming && move_field(incoming,2) ? r4_damage_max(flow,player,m,incoming) : 0;
        if(entry>=R16(m,0x10)) continue;
        unsigned worst=entry;int supported=1;
        for(unsigned k=0;k<4;++k) {
            unsigned v=in->player.moves[k].id;
            if(!v || !move_field(v,2)) continue;
            if(v==incoming) continue; /* Already calculated as entry. */
            if(!ordinary_damage(v)) { supported=0;break; }
            unsigned d=r4_damage_max(flow,player,m,v);
            if(d>worst) worst=d;
        }
        /* Known-move robustness, not a claim to know the next selected move:
           survive entry plus the strongest supported known normal-roll hit.
           Do not override a defensive score gate into a known immediate KO. */
        if(!supported || entry+worst>=R16(m,0x10)) continue;
        u32 copy[126];for(unsigned n=0;n<126;++n) copy[n]=((u32*)m)[n];
        R32(copy,0x1C+27*4)=0;R32(copy,0x1C+23*4)=0;
        unsigned value=0,attack=0,damage=0;
        for(unsigned k=0;k<4;++k) {
            unsigned v=FN(0x021BB400,u32,void*,u32)(m,k);
            if(!v || v>=560 || !move_field(v,2) || !ordinary_damage(v) ||
               !FN(0x021BB4C4,u32,void*,u32)(m,k) ||
               FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,copy,v,0)) continue;
            /* Its HP will change on entry. Do not value a reserve's Eruption
               at pre-entry HP in this deliberately narrow two-turn override. */
            if(entry && (v==284 || v==323)) continue;
            unsigned d=native_damage(flow,m,player,v);
            if(d>R16(player,0x10)) d=R16(player,0x10);
            unsigned x=r4_weighted_damage(flow,m,player,v,d);
            if(x>value) { value=x;attack=v;damage=d; }
        }
        /* Switching spends this turn. Compare the reserve's one attack to
           two current attacks, then require R3's 25% margin. This deliberately
           avoids overriding a score gate for a small, tempo-losing upgrade. */
        if(value<=current_value || value*4<current_value*10) continue;
        shin_diag.lock_candidate_mask|=1u<<i;
        if(target==255 || value>best || (value==best && r->scores[i]>r->scores[target])) {
            target=i;best=value;bestmove=attack;bestentry=entry;
            shin_diag.lock_candidate_damage=damage;
        }
    }
    if(target==255) { shin_diag.lock_hold_reason=4;return; }
    r->target=target;r->best_score=r->scores[target];r->stage=SHIN_SWITCH;r->trigger=lock->reason;
    shin_diag.lock_reason=lock->reason;shin_diag.lock_target=target;
    shin_diag.lock_candidate_move=bestmove;shin_diag.lock_entry_damage=bestentry;
}
