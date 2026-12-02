/* R3-only adapter queries. Addresses verified in the supplied IREO image.
 * Evidence: native_r3 disassemblies. No server RNG calls or battle mutations.
 */
static unsigned ability(void *m) { return FN(0x021BB8F4,u32,void*,u32)(m,17); }
static unsigned move_field(unsigned move,unsigned field) { return FN(0x02021294,u32,u32,u32)(move,field); }
static int move_flag(unsigned move,unsigned flag) { return FN(0x02021424,u32,u32,u32)(move,flag)!=0; }
static int usable_item(void *flow,void *m,unsigned item) {
    return R16(m,0x12)==item && FN(0x021AC4CC,u32,void*,u32)(flow,R8(m,0x19)) &&
           !FN(0x021BBAF0,u32,void*,u32)(m,9);
}
static int grounded_override(void *flow,void *m) {
    return usable_item(flow,m,278) || FN(0x021D61B4,u32,u32)(2) || active_condition(m,21) || active_condition(m,31);
}
static int balloon_immune(void *flow,void *m) {
    return usable_item(flow,m,541) && !grounded_override(flow,m);
}
static int breaks_ability(void *m) {
    unsigned a=ability(m);return a==104 || a==163 || a==164;
}
/* Singles still carry an explicit target position in action bits4..6.
   Native MoveParam target kind distinguishes opponent/all from self/ally. */
static int targets_opponent(void *flow,void *a,void *d,unsigned move,u32 word) {
    u32 param[5];FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,a,param);
    unsigned kind=R32(param,12);
    if(kind==4 || kind==5 || kind==8 || kind==9) return 1;
    if(kind!=0 && kind!=3) return 0;
    int client=member(party(flow,0),d)==0 ? 0 : member(party(flow,1),d)==0 ? 1 : -1;
    if(client<0) return 0;
    unsigned pos=FN(0x0219CB98,u32,void*,u32,u32)(PTR(flow,4),client,0);
    return pos<6 && ((word>>4)&7)==pos;
}
static int reflected(unsigned move) { return move && move<560 && !move_field(move,2) && move_flag(move,4); }
/* Native event handlers may cache temporary query results in node work[].
   Single-threaded AI query scope: keep those 28-byte fields exactly intact. */
typedef struct { void *node; u32 work[7]; } QueryWork;
static QueryWork query_work[132];
static unsigned query_count;
static int query_begin(void) {
    query_count=0;
    for(void *p=*(void**)0x021DB8D8;p;p=PTR(p,4)) {
        if(query_count==132) return 0;
        QueryWork *q=&query_work[query_count++];q->node=p;
        for(unsigned k=0;k<7;++k) q->work[k]=R32(p,0x1C+4*k);
    }
    return 1;
}
static void query_end(void) {
    for(unsigned i=0;i<query_count;++i)
        for(unsigned k=0;k<7;++k) R32(query_work[i].node,0x1C+4*k)=query_work[i].work[k];
}
static unsigned type_effect(void *flow,void *a,void *d,unsigned t,unsigned move) {
    u8 one,two;FN(0x021BB6E8,void,void*,u8*,u8*)(d,&one,&two);
    unsigned ab=breaks_ability(a) ? 0 : ability(d);
    if(t>=18) return 3;
    unsigned e1=FN(0x021AB290,u32,void*,void*,void*,u32,u32)(flow,a,d,t,one);
    unsigned e2=one==two ? 3 : FN(0x021AB290,u32,void*,void*,void*,u32,u32)(flow,a,d,t,two);
    /* Ring Target's event intentionally skips native AI query mode; apply its
       type-only rule to the actual usable item, including off-field targets. */
    if(usable_item(flow,d,543)) { if(!e1)e1=3;if(!e2)e2=3; }
    unsigned e=FN(0x021BD93C,u32,u32,u32)(e1,e2);
    if(t==4) {
        if(grounded_override(flow,d)) { if(!e)e=3; }
        else if(balloon_immune(flow,d) || ab==26 || active_condition(d,30) || active_condition(d,32)) return 0;
    }
    /* Exact type predicates of native absorb handlers; effective generated
       ability comes from BattleMon, never species/personal-data inference. */
    if((t==9 && ab==18) || (t==10 && (ab==11 || ab==87 || ab==114)) ||
       (t==12 && (ab==10 || ab==31 || ab==78)) || (t==11 && ab==157)) return 0;
    if(move && ab==43 && move_flag(move,8)) return 0;
    if(move && ab==25 && move!=165 && move_field(move,2) && e<4) return 0;
    return e;
}
static unsigned actual_effect(void *flow,void *a,void *d,unsigned move) {
    u32 param[5];FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,a,param);
    return type_effect(flow,a,d,R8(param,6),move);
}
static u8 shin_effect_value(unsigned e) {
    const u8 values[6]={0,2,5,10,20,40};return e<6 ? values[e] : 10;
}
static u8 projected_effect(unsigned native,u8 legacy) {
    /* Preserve R2's stored/base-type nonzero weights. Add proven full-zero
       mechanics (and native removal of a type zero), not a type/stage rewrite. */
    return !native ? 0 : legacy ? legacy : shin_effect_value(native);
}
static void common_effects(void *flow,void *p,void *player,ShinInput *in) {
    in->ground_immune[6]=balloon_immune(flow,player);
    for(unsigned i=0;i<in->count;++i) {
        if(!in->party[i].hp) continue;
        void *m=mon_at(p,i);in->ground_immune[i]=balloon_immune(flow,m);
        for(unsigned k=0;k<4;++k) {
            unsigned v=in->player.moves[k].id,own=in->party[i].moves[k].id;
            if(v && in->player.moves[k].power>=2)
                in->incoming_effect[i][k]=projected_effect(actual_effect(flow,player,m,v),bw2_effect(in->player.moves[k].type,in->party[i].type[0],in->party[i].type[1]));
            if(own && in->party[i].moves[k].power>=2)
                in->outgoing_effect[i][k]=projected_effect(actual_effect(flow,m,player,own),bw2_effect(in->party[i].moves[k].type,in->player.type[0],in->player.type[1]));
        }
        for(unsigned k=0;k<2;++k)
            in->potential_effect[i][k]=projected_effect(type_effect(flow,player,m,in->player.type[k],0),bw2_effect(in->player.type[k],in->party[i].type[0],in->party[i].type[1]));
    }
    if(in->incoming.id && in->incoming.power>=2)
        in->selected_effect=projected_effect(actual_effect(flow,player,mon_at(p,in->current),in->incoming.id),bw2_effect(in->incoming.type,in->active_type[0],in->active_type[1]));
    in->effects_valid=1;
}

/* AICalcDamage doesn't register move events. The supported variable-power
   moves borrow their native read-only power handler. A 60-byte stack node is linked
   for the query and removed before return; it never consumes pool capacity. */
typedef struct { u32 data[15]; void *head; u8 linked; } PowerEvent;
enum { GYRO_BALL=360 };
static void link_power_event(PowerEvent *s, const void *handlers, unsigned owner, unsigned move) {
    s->head=*(void**)0x021DB8D8;
    PTR(s->data,4)=s->head;PTR(s->data,8)=(void*)handlers;
    R32(s->data,0x18)=0x20010000;R16(s->data,0x38)=move;
    R8(s->data,0x3A)=owner;R8(s->data,0x3B)=owner;
    *(void**)0x021DB8D8=s->data;s->linked=1;
}
static int power_begin(PowerEvent *s,void *actor,unsigned move) {
    *s=(PowerEvent){0};
    if(move!=284 && move!=323 && move!=GYRO_BALL) return 1;
    const void *handlers=move==GYRO_BALL ? (void*)0x021D9C50 : (void*)0x021D9C68;
    unsigned owner=R8(actor,0x19),n=0;
    void *p=*(void**)0x021DB8D8,*existing=0;
    for (void *q=p;q;q=PTR(q,4)) {
        if (++n>132) return 0;
        if (!existing && !R32(q,0x10) && R8(q,0x3A)==owner && PTR(q,8)==handlers)
            existing=q;
    }
    /* Other moves can retain an event for this owner across turns. The
       engine allows them to coexist. Reuse an active, matching power handler. */
    if (existing && R16(existing,0x38)==move && R32(existing,0x18)==0x20010000) return 1;
    link_power_event(s,handlers,owner,move);
    return 1;
}
static void power_end(PowerEvent *s) { if(s->linked) *(void**)0x021DB8D8=s->head; }

enum { ACROBATICS = 512, FLYING_GEM = 556, FLYING_TYPE = 2 };

static void acrobatics_gem_power(void *node, void *flow, u32 owner, void *work) {
    (void)node;(void)flow;(void)work;
    unsigned (*value)(u32)=FN(0x021BD6B0,u32,u32);
    if (value(3)==owner && value(0x12)==ACROBATICS && value(0x16)==FLYING_TYPE)
        FN(0x021CE7E0,void,u32)(2);
}

static const struct {
    u32 event;
    void (*handler)(void*,void*,u32,void*);
} acrobatics_gem_event = {0x37,acrobatics_gem_power};

/* The native AI preserves the Gem and applies its regular power modifier.
 * Supply the move-power event without consuming or modifying any held item. */
u32 acrobatics_ai_damage(void *flow, u32 attacker, u32 target, u32 move,
                        u32 check_type, u32 maximum) {
    u32 (*calculate)(void*,u32,u32,u32,u32,u32)=
        FN(0x021AC094,u32,void*,u32,u32,u32,u32,u32);
    if (move!=ACROBATICS || attacker>=24)
        return calculate(flow,attacker,target,move,check_type,maximum);
    void *actor=FN(0x0219D950,void*,void*,u32)(PTR(flow,8),attacker);
    if (!actor) return calculate(flow,attacker,target,move,check_type,maximum);
    unsigned item=R16(actor,0x12);
    if (item && !usable_item(flow,actor,FLYING_GEM))
        return calculate(flow,attacker,target,move,check_type,maximum);
    const void *const native_acrobatics=(void*)0x021D9E50;
    const void *const native_gem=(void*)0x021D91E8;
    int apply_gem=0, has_acrobatics=0;
    unsigned scanned=0;
    for (void *node=*(void**)0x021DB8D8;node;node=PTR(node,4)) {
        if (++scanned>132) return calculate(flow,attacker,target,move,check_type,maximum);
        if (R8(node,0x3A)!=attacker) continue;
        const void *handlers=PTR(node,8);
        if (handlers==native_acrobatics && !R32(node,0x10) &&
            R16(node,0x38)==ACROBATICS && R32(node,0x18)==0x20010000)
            has_acrobatics=1;
        if (handlers==native_gem && R32(node,0x10)==5 &&
            R16(node,0x38)==FLYING_GEM && R32(node,0x18)==0x20030000)
            apply_gem=1;
    }
    const void *handlers=item ? (apply_gem ? &acrobatics_gem_event : 0) :
                                (has_acrobatics ? 0 : native_acrobatics);
    PowerEvent event={0};
    if (handlers) link_power_event(&event,handlers,attacker,move);
    u32 damage=calculate(flow,attacker,target,move,check_type,maximum);
    power_end(&event);
    return damage;
}

static unsigned native_damage(void *flow,void *a,void *d,unsigned move) {
    if (!actual_effect(flow,a,d,move)) return 0;
    PowerEvent s;if(!power_begin(&s,a,move)) return 0;
    unsigned damage=acrobatics_ai_damage(flow,R8(a,0x19),R8(d,0x19),move,1,0);
    power_end(&s);return damage;
}
static unsigned hp_move_power(void *flow,void *a,unsigned move) {
    u32 item[15]={0};R16(item,0x38)=move;
    FN(0x021BD448,void,u32)(0);
    FN(0x021BD540,void,u32,u32)(3,R8(a,0x19));
    FN(0x021BD4FC,void,u32,u32)(0x30,move_field(move,3));
    FN(0x021C8900,void,void*,void*,u32)(item,flow,R8(a,0x19));
    unsigned value=FN(0x021BD6B0,u32,u32)(0x30);
    FN(0x021BD494,void,u32)(0);return value;
}

/* Failure queries below cover pure conditions and single-stat changes.
   Mixed effects, side hazards and special-script effects are fail-closed: a
   reflection flag alone cannot prove that current is actually threatened. */
static int status_supported(unsigned move) {
    unsigned quality=move_field(move,1),c=move_field(move,11);
    return move==269 || quality==2 || (quality==1 && c>0 && c<36 && c!=7);
}
static int status_safe_current(void *flow,void *player,void *m,unsigned move) {
    if (reflected(move) && ability(m)==156 && !breaks_ability(player)) return 1;
    if (FN(0x021BBB70,u32,void*)(m)) return 1;
    if (ability(m)==43 && !breaks_ability(player) && move_flag(move,8)) return 1;
    if (FN(0x021BCCBC,u32,void*)(m) && !move_flag(move,13)) return 1;
    /* Normal/Ghost does not invalidate Yawn. TWave alone uses type immunity. */
    if (move==86 && !actual_effect(flow,player,m,move)) return 1;
    unsigned c=move_field(move,11);
    if(move==269) c=11; /* Native Taunt handler checks this volatile condition. */
    if(move_field(move,1)==2) {
        unsigned stat=move_field(move,16);int delta=(int)move_field(move,17);
        if(stat>=1 && stat<=7) {
            unsigned stage=R8(m,0xFC+stat-1);
            int effective=ability(m)==126 && !breaks_ability(player) ? -delta : delta;
            if((effective<0 && stage==0) || (effective>0 && stage>=12)) return 1;
            if(!breaks_ability(player) && !FN(0x021ABA08,u32,void*,void*,u32,u32,int,u32)
                (flow,m,stat,R8(player,0x19),effective,0)) return 1;
        }
    }
    if (c && c<36) {
        if (FN(0x021A6A1C,u32,void*,void*,u32,u32,u32)(flow,m,c,0,0)) return 1;
        if (FN(0x021A6D2C,u32,void*,void*,void*,u32)(flow,player,m,c)) return 1;
    }
    return 0;
}

/* Conditional/fixed/charge moves cannot certify a KO using a plain power
   query. EQ is safe after rejecting semi-invulnerability; HP moves explicitly
   install their verified native handler. Same guard protects comparisons. */
static int ordinary_damage(unsigned move) {
    if (move==89 || move==284 || move==323 || move==ACROBATICS) return 1;
    const u32 *table=(const u32*)0x021DA7F4;
    for (unsigned i=0;i<258;++i) if ((table[2*i]&0xFFFF)==move) return 0;
    return move_field(move,3)>=2 && !move_flag(move,1);
}
static void r3_inputs(void *flow,void *npc,void *p,void *player,ShinInput *in) {
    void *current=mon_at(p,0);
    common_effects(flow,p,player,in);
    for (unsigned i=0;i<in->count;++i) {
        void *m=mon_at(p,i);in->ground_immune[i]=balloon_immune(flow,m);
        if(i && FN(0x021B5504,u32,void*,u32)(npc,i)) in->excluded_mask|=1u<<i;
    }
    unsigned move=in->incoming.id;
    if(move) {
        int damaging=move_field(move,2)!=0;
        int react=!damaging && status_supported(move) && (move==92 || move==86 || reflected(move)) &&
                  !status_safe_current(flow,player,current,move);
        for(unsigned i=1;i<in->count;++i) {
            void *m=mon_at(p,i);
            if(!in->party[i].hp || (in->excluded_mask&(1u<<i))) continue;
            if(damaging && R16(m,0x10)==R16(m,0xE) && usable_item(flow,m,275) &&
                actual_effect(flow,player,m,move)) in->excluded_mask|=1u<<i;
            if(react) {
                u8 one,two;FN(0x021BB6E8,void,void*,u8*,u8*)(m,&one,&two);
                int safe=(move==92 && (one==3 || two==3 || one==8 || two==8) &&
                          status_safe_current(flow,player,m,move)) ||
                         (move==86 && (one==4 || two==4) && !actual_effect(flow,player,m,move)) ||
                         (reflected(move) && ability(m)==156 && !breaks_ability(player));
                if(safe) in->safe_mask|=1u<<i;
            }
        }
        if(in->safe_mask) in->reactive_trigger=move==92 ? TR_TOXIC_SAFE : move==86 ? TR_TWAVE_SAFE : TR_BOUNCE;
    }
    unsigned atk=R8(current,0xFC),spa=R8(current,0xFE);
    in->attack_drop=atk<6 ? 6-atk : 0;in->spattack_drop=spa<6 ? 6-spa : 0;
    unsigned item=R16(current,0x12);
    if(!active_condition(current,27) || (item!=220 && item!=287 && item!=297) ||
       !usable_item(flow,current,item)) return;
    unsigned locked=FN(0x021CEB00,u32,u32)(condition(current,27));
    if(!locked || locked>=560) return;
    unsigned slot=FN(0x021BB6B8,u32,void*,u32)(current,locked);if(slot>=4) return;
    unsigned pp=FN(0x021BB4C4,u32,void*,u32)(current,slot);
    shin_diag.locked_move=locked;shin_diag.locked_pp=pp;
    if(!pp) { in->choice_trigger=TR_CHOICE_PP;return; }
    if(locked!=284 && locked!=323) return;
    shin_diag.locked_power=hp_move_power(flow,current,locked);
    unsigned locked_damage=native_damage(flow,current,player,locked),best=0,bestmove=0;
    shin_diag.locked_damage=locked_damage;
    u32 copy[126];for(unsigned i=0;i<126;++i) copy[i]=((u32*)current)[i];
    R32(copy,0x1C+27*4)=0; /* Availability projection only; real Choice is intact. */
    for(unsigned k=0;k<4;++k) {
        unsigned alt=FN(0x021BB400,u32,void*,u32)(current,k);
        if(!alt || alt>=560 || alt==locked || !move_field(alt,2) || !ordinary_damage(alt) ||
           !FN(0x021BB4C4,u32,void*,u32)(current,k) ||
           FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,copy,alt,0)) continue;
        unsigned damage=native_damage(flow,current,player,alt);
        if(damage>best) { best=damage;bestmove=alt; }
    }
    shin_diag.alternative_damage=best;shin_diag.alternative_move=bestmove;
    /* 25% minimum-damage margin, no HP cutoff. Both use the same native scale. */
    if(best>locked_damage && best*4>=locked_damage*5) in->choice_trigger=TR_CHOICE_POWER;
}

static unsigned hit_percent(void *flow,void *a,void *d,void *param) {
    if(FN(0x021A350C,u32,void*,void*,void*,void*)(flow,a,d,param) ||
       FN(0x021AAC10,u32,void*,void*,void*,u32)(flow,a,d,R16(param,0)) || active_condition(d,32)) return 100;
    unsigned base=FN(0x021AAC5C,u32,void*,void*,void*,void*)(flow,a,d,param);
    FN(0x021BD448,void,u32)(0x13A6);
    FN(0x021BD540,void,u32,u32)(3,R8(a,0x19));FN(0x021BD540,void,u32,u32)(4,R8(d,0x19));
    FN(0x021BD584,void,u32,u32)(0x4B,0);
    FN(0x021BD4FC,void,u32,u32)(0x27,FN(0x021BB8F4,u32,void*,u32)(a,6));
    FN(0x021BD4FC,void,u32,u32)(0x28,FN(0x021BB8F4,u32,void*,u32)(d,7));
    FN(0x021BD5C8,void,u32,u32,u32,u32)(0x35,4096,41,131072);
    FN(0x021BD040,void,void*,u32)(flow,0x33);
    int acc=(signed char)FN(0x021BD6B0,u32,u32)(0x27),eva=(signed char)FN(0x021BD6B0,u32,u32)(0x28);
    if((active_condition(d,17) && eva>6) || FN(0x021BD6B0,u32,u32)(0x4B)) eva=6;
    if(FN(0x021BBAF0,u32,void*,u32)(a,14)) FN(0x021BD658,void,u32,u32)(0x35,0x1333);
    unsigned ratio=FN(0x021BD6B0,u32,u32)(0x35);FN(0x021BD494,void,u32)(0x13BF);
    int stage=acc+6-eva;if(stage<0)stage=0;if(stage>12)stage=12;
    unsigned hit=FN(0x021BDA64,u32,u32,u32)(FN(0x021BD85C,u32,u32,u32)((u8)base,stage),ratio);
    return hit>100 ? 100 : hit;
}
static int ko_veto(void *flow,void *npc,void *current,void *player,u32 nw,u32 pw) {
    shin_diag.ko_reason=1;
    if((nw&15)!=1 || (pw&15)!=1) return 0;
    unsigned move=(nw>>7)&65535,pmove=(pw>>7)&65535;
    if(!move || move>=560 || !pmove || pmove>=560 || !move_field(move,2) || !ordinary_damage(move)) return 0;
    if(!targets_opponent(flow,current,player,move,nw)) return 0;
    if(ability(current)==54 || active_condition(current,1) || active_condition(current,2) ||
       active_condition(current,3) || active_condition(current,6) || active_condition(current,7) ||
       FN(0x021BBB70,u32,void*)(player) || FN(0x021BCCBC,u32,void*)(player)) return 0;
    if(FN(0x021BBAF0,u32,void*,u32)(current,4) || FN(0x021BBAF0,u32,void*,u32)(player,7) ||
       FN(0x021BBB1C,u32,void*,u32)(current,12) || active_condition(current,26) || active_condition(current,33)) return 0;
    unsigned slot=FN(0x021BB6B8,u32,void*,u32)(current,move);
    if(slot>=4 || !FN(0x021BB4C4,u32,void*,u32)(current,slot) ||
       FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,current,move,0)) return 0;
    shin_diag.ko_reason=2;
    if(usable_item(flow,player,230) || (R16(player,0x10)==R16(player,0xE) &&
       (usable_item(flow,player,275) || (ability(player)==5 && !breaks_ability(current))))) return 0;
    unsigned np=FN(0x021A0AC0,u32,void*,u32,void*)(flow,move,current);
    unsigned pp=FN(0x021A0AC0,u32,void*,u32,void*)(flow,pmove,player);
    shin_diag.npc_priority=np;shin_diag.player_priority=pp;
    shin_diag.ko_reason=3;
    if(np<pp) return 0;
    if(np==pp) {
        void *mons[2]={current,player};
        for(unsigned i=0;i<2;++i) {
            void *m=mons[i];if(ability(m)==100 || usable_item(flow,m,217) || usable_item(flow,m,210) ||
                usable_item(flow,m,279) || usable_item(flow,m,316)) return 0;
        }
        unsigned ns=FN(0x021A0B1C,u32,void*,void*,u32)(flow,current,1)&0x1FFF;
        unsigned ps=FN(0x021A0B1C,u32,void*,void*,u32)(flow,player,1)&0x1FFF;
        shin_diag.npc_order_speed=ns;shin_diag.player_order_speed=ps;
        if(ns<=ps) return 0;
    }
    u32 param[5];FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,current,param);
    shin_diag.hit_percent=hit_percent(flow,current,player,param);shin_diag.ko_reason=4;
    if(shin_diag.hit_percent!=100) return 0;
    unsigned damage=native_damage(flow,current,player,move);shin_diag.ko_damage=damage;
    shin_diag.ko_reason=5;if(damage<R16(player,0x10)) return 0;
    shin_diag.ko_reason=6;return 1;
}
