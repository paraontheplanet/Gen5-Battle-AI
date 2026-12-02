/* R4 Step 2: only an already-active native Encore condition is considered.
 * No prediction of an Encore selected this turn, no extra AI move selection,
 * and no general stagnation timer. Query callers own query_begin/end. */
enum { EC_NONE=0, EC_USELESS=1, EC_RAISE=2, EC_LOWER=3, EC_ROOM=4,
       EC_RETRY=5, EC_EVASION=6, EC_UNSUPPORTED=7, EC_TAILWIND=8,
       EC_SIDE=9, EC_ATTACK=10 };
typedef struct { unsigned kind, trigger; } R4Encore;

/* Native opcode 87 uses this side-effect count query. Positions have side
 * parity; obtain the actual singles position rather than assuming a mon ID.
 * Side IDs were checked against the real move handlers: Reflect0, Screen1,
 * Tailwind4, Spikes6, ToxicSpikes7, StealthRock8. */
static unsigned r4_side_count(void *flow,unsigned client,unsigned effect) {
    unsigned pos=FN(0x0219CB98,u32,void*,u32,u32)(PTR(flow,4),client,0);
    return pos<6 ? FN(0x021AC550,u32,void*,u32,u32)(flow,pos,effect) : 0;
}
static unsigned r4_encore_status(void *flow,void *current,void *player,unsigned move) {
    /* Recovery / protection / Substitute always precede failure checks. An
       existing Substitute or a temporarily full HP bar is not a forced exit. */
    if(move==182 || move==197 || move==203 || move==469 || move==501 ||
       move==164 || move==156 || move==273 || move_field(move,1)==3) return EC_RETRY;
    if(move==433) return EC_ROOM;
    if(move==104 || move==107) return EC_EVASION;
    /* Pure stat-change records, not damaging moves with a stat side effect.
       Special-script raises are explicit; Acupressure can raise evasion and
       is deliberately outside this forced rule. Ghost Curse is not a raise. */
    if(move_field(move,1)==2) {
        unsigned stat=move_field(move,16);int delta=(int)move_field(move,17);
        if(stat>=1 && stat<=7 && delta)
            return stat==7 && delta>0 ? EC_EVASION : delta>0 ? EC_RAISE : EC_LOWER;
    }
    if(move==187 || move==254 || move==504 || move==116) return EC_RAISE;
    if(move==174) {
        u8 one,two;FN(0x021BB6E8,void,void*,u8*,u8*)(current,&one,&two);
        if(one!=7 && two!=7) return EC_RAISE;
        return EC_UNSUPPORTED;
    }
    if(move==366 && r4_side_count(flow,1,4)) return EC_TAILWIND;
    if((move==115 && r4_side_count(flow,1,0)) ||
       (move==113 && r4_side_count(flow,1,1)) ||
       (move==446 && r4_side_count(flow,0,8)) ||
       (move==191 && r4_side_count(flow,0,6)>=3) ||
       (move==390 && r4_side_count(flow,0,7)>=2)) return EC_SIDE;
    /* Only pure condition moves aimed at the opponent enter this branch.
       Mixed effects (e.g. Swagger) and damage side effects are not guessed. */
    if(move_field(move,1)==1) {
        unsigned c=move_field(move,11);
        u32 param[5];FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,current,param);
        unsigned target=R32(param,12);
        if(target!=0 && target!=3 && target!=4 && target!=5 && target!=8 && target!=9)
            return EC_UNSUPPORTED;
        if(c>=1 && c<=5) {
            for(unsigned k=1;k<=5;++k) if(active_condition(player,k)) return EC_USELESS;
        }
        if((c==6 || c==7) && active_condition(player,c)) return EC_USELESS;
        /* These two status moves use their attack-type immunity handling.
           Do not generalize this to e.g. Normal/Ghost Yawn or Confuse Ray. */
        if((move==86 || move==261) && !actual_effect(flow,current,player,move)) return EC_USELESS;
        if(c>0 && c<36 && c!=7 && status_safe_current(flow,current,player,move))
            return EC_USELESS;
    }
    return EC_UNSUPPORTED;
}

static int r4_encore_prepare(void *flow,void *npc,void *p,void *player,
                             ShinInput *in,u32 action,R4Lock *lock,R4Encore *encore) {
    *encore=(R4Encore){0};
    void *current=mon_at(p,in->current);
    if(!active_condition(current,23)) return 0;
    unsigned move=FN(0x021CEB00,u32,u32)(condition(current,23));
    unsigned slot=move && move<560 ? FN(0x021BB6B8,u32,void*,u32)(current,move) : 4;
    if(slot>=4 || ((action>>7)&65535)!=move) return 0;
    unsigned pp=FN(0x021BB4C4,u32,void*,u32)(current,slot);
    /* PP0/absent-move Encore is not assumed to remain a valid lock. Keep the
       engine's expiry/Struggle behavior, including any independent Choice. */
    if(!pp) return 0;
    *lock=(R4Lock){0};lock->move=move;lock->pp=pp;
    shin_diag.lock_kind=r4_choice(flow,current) ? 3 : 2;
    shin_diag.locked_move=move;shin_diag.locked_pp=pp;
    in->choice_trigger=0; /* Do not inherit a Choice-only reason for this lock. */
    r4_lock_project(flow,npc,current,in,move,pp);
    if(!move_field(move,2)) {
        encore->kind=r4_encore_status(flow,current,player,move);
        encore->trigger=encore->kind==EC_RAISE || encore->kind==EC_LOWER ? TR_ENCORE_STATS :
                        encore->kind==EC_ROOM ? TR_ENCORE_ROOM :
                        encore->kind==EC_RETRY ? TR_ENCORE_RETRY : TR_ENCORE_USELESS;
        shin_diag.encore_class=encore->kind;
        return 1;
    }
    shin_diag.encore_class=EC_ATTACK;
    if(FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,current,move,0)) return 1;
    /* Unsupported damage needs only its proven zero, not a damage estimate.
     * Supported attacks retain the original path without an extra query. */
    if(!ordinary_damage(move)) {
        if(!actual_effect(flow,current,player,move))
            lock->reason=in->choice_trigger=TR_ENCORE_ATTACK;
        return 1;
    }
    lock->damage=native_damage(flow,current,player,move);
    shin_diag.lock_move_damage=lock->damage;
    if(lock->damage>=R16(player,0x10)) { shin_diag.lock_hold_reason=1;return 1; }
    int unfavorable=actual_effect(flow,current,player,move)<=2;
    if(move==284 || move==323) {
        u32 copy[126];for(unsigned i=0;i<126;++i) copy[i]=((u32*)current)[i];
        R32(copy,0x1C+23*4)=0;R32(copy,0x1C+27*4)=0;
        unsigned best=0,bestmove=0;
        for(unsigned k=0;k<4;++k) {
            unsigned v=FN(0x021BB400,u32,void*,u32)(current,k);
            if(!v || v>=560 || v==move || !move_field(v,2) || !ordinary_damage(v) ||
               !FN(0x021BB4C4,u32,void*,u32)(current,k) ||
               FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,copy,v,0)) continue;
            unsigned d=native_damage(flow,current,player,v);
            if(d>best) { best=d;bestmove=v; }
        }
        shin_diag.locked_power=hp_move_power(flow,current,move);
        shin_diag.locked_damage=lock->damage;
        shin_diag.alternative_damage=best;shin_diag.alternative_move=bestmove;
        if(best>lock->damage && best*4>=lock->damage*5) unfavorable=1;
    }
    if(unfavorable) lock->reason=in->choice_trigger=TR_ENCORE_ATTACK;
    return 1;
}

static int r4_encore_ready(void *npc,void *m,void *player) {
    if(active_condition(m,1) ||
       (active_condition(m,2) && !immediate_sleep_cure(m,player)) || ability(m)==54) return 0;
    u32 copy[126];for(unsigned k=0;k<126;++k) copy[k]=((u32*)m)[k];
    R32(copy,0x1C+23*4)=0;R32(copy,0x1C+27*4)=0;
    for(unsigned k=0;k<4;++k) {
        unsigned v=FN(0x021BB400,u32,void*,u32)(m,k);
        if(v && v<560 && FN(0x021BB4C4,u32,void*,u32)(m,k) &&
           !FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,copy,v,0)) return 1;
    }
    return 0;
}
static void r4_encore_finish(void *flow,void *npc,void *p,void *player,
                            const ShinInput *in,const R4Encore *encore,ShinResult *r) {
    unsigned kind=encore->kind;
    if(!kind || kind==EC_EVASION || kind==EC_UNSUPPORTED || r->stage==SHIN_SWITCH) return;
    unsigned incoming=in->incoming.id;
    /* Narrow extra entry check for supported ordinary damage. Unsupported
       damage retains the common Shin candidate ranking; it must not silently
       disable the user's escape policy (e.g. whenever the player uses Surf).
       0xffff in the diagnostic means entry damage was not modeled. */
    int damaging=incoming && move_field(incoming,2);
    int measured=damaging && ordinary_damage(incoming);
    unsigned target=255,entry=0;
    for(unsigned id=0;id<24;++id) for(unsigned i=0;i<in->count;++i) {
        if(i==in->current || !in->party[i].hp || in->party[i].roster_id!=id ||
           (in->excluded_mask&(1u<<i))) continue;
        void *m=mon_at(p,i);
        if(!r4_encore_ready(npc,m,player)) continue;
        unsigned damage=measured ? r4_damage_max(flow,player,m,incoming) : 0;
        if(measured && damage>=R16(m,0x10)) continue;
        shin_diag.lock_candidate_mask|=1u<<i;
        if(target==255 || r->scores[i]>r->scores[target]) { target=i;entry=damage; }
    }
    if(target==255) { shin_diag.lock_hold_reason=4;return; }
    /* Protection/recovery/Substitute retain the score comparison. The
       explicitly forced classes bypass it, including positive-rank value. */
    if(kind==EC_RETRY && r->current_score>=r->scores[target]) {
        shin_diag.lock_hold_reason=8;return;
    }
    void *current=mon_at(p,in->current);
    int low=R16(current,0x10)<(R16(current,0xE)>>2);
    if(kind==EC_RETRY || low) {
        ++r->rng_draws;
        if(bw2_random(npc)>=128) {
            shin_diag.encore_roll=2;shin_diag.lock_hold_reason=7;return;
        }
        shin_diag.encore_roll=1;
    }
    r->target=target;r->best_score=r->scores[target];
    r->stage=SHIN_SWITCH;r->trigger=encore->trigger;
    shin_diag.lock_reason=encore->trigger;shin_diag.lock_target=target;
    shin_diag.lock_entry_damage=damaging && !measured ? 65535 : entry;
}
