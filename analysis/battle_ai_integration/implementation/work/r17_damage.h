/* Use the same ability-event filter as the live attack, scoped to NPC
 * scoring for the two active battlers. Always restore the original filter. */
enum { TRIPLE_AXEL=167, SKILL_LINK=92 };
static void *ai_battler(void *flow,unsigned id) {
    return FN(0x0219D950,void*,void*,u32)(PTR(flow,8),id);
}
static void *ai_npc_actor(void *flow,unsigned attacker,unsigned target) {
    if(!scope(PTR(flow,4)) || !PTR(flow,8)) return 0;
    void *actor=mon_at(party(flow,1),0),*foe=mon_at(party(flow,0),0);
    if(!actor || !foe || R8(actor,0x19)!=attacker || R8(foe,0x19)!=target) return 0;
    return actor;
}
static int active_mold_breaker(void *actor) {
    return actor && breaks_ability(actor) && !active_condition(actor,16);
}
static void *ai_mold_filter(void *actor) {
    if(!active_mold_breaker(actor)) return 0;
    unsigned kind=ability(actor),owner=R8(actor,0x19),limit=132;
    for(void *node=*(void**)0x021DB8D8;node && limit;node=PTR(node,4),--limit)
        if(R32(node,0x10)==4 && R16(node,0x38)==kind && R8(node,0x3A)==owner)
            return (u8*)node+0xC;
    return 0;
}
u32 r17_ai_type(void *flow,u32 attacker,u32 target,u32 move) {
    u32 *filter=ai_mold_filter(ai_npc_actor(flow,attacker,target));
    u32 old=0;
    if(filter) { old=*filter;*filter=0x021C1111; }
    unsigned value=FN(0x021AC02C,u32,void*,u32,u32,u32)(flow,attacker,target,move);
    if(filter) *filter=old;
    return value;
}

static void axel_ai_power(void *node,void *flow,u32 owner,void *work) {
    (void)node;(void)flow;
    unsigned (*value)(u32)=FN(0x021BD6B0,u32,u32);
    if(value(3)==owner && value(0x12)==TRIPLE_AXEL)
        FN(0x021BD610,void,u32,u32)(0x30,R32(work,0));
}
static const struct {
    u32 event;
    void (*handler)(void*,void*,u32,void*);
} axel_ai_event={0x37,axel_ai_power};

static int phaze_move(unsigned move) {
    return move==18 || move==46 || move==509 || move==525;
}
static int retaliation_move(unsigned move) {
    return move==68 || move==243 || move==368;
}
static unsigned multihit_kind(unsigned move) {
    if(move>=560 || !move) return 0;
    unsigned kind=move_field(move,8);
    return kind==2 || kind==3 || kind==5 ? kind : 0;
}
static unsigned axel_hit(void *flow,u32 attacker,u32 target,u32 check_type,
                         u32 maximum,unsigned power) {
    PowerEvent event={0};
    link_power_event(&event,&axel_ai_event,attacker,TRIPLE_AXEL);
    R32(event.data,0x1C)=power;
    unsigned damage=acrobatics_ai_damage(flow,attacker,target,TRIPLE_AXEL,check_type,maximum);
    power_end(&event);
    return damage;
}
static unsigned axel_accuracy(void *flow,void *actor,u32 target) {
    void *foe=ai_battler(flow,target);
    if(!foe) return 90;
    u32 param[5];
    FN(0x021AA70C,void,void*,u32,void*,void*)(flow,TRIPLE_AXEL,actor,param);
    return hit_percent(flow,actor,foe,param);
}
static int ai_skill_link(void *actor) {
    return ability(actor)==SKILL_LINK && !active_condition(actor,16);
}
static unsigned ai_hit_damage(void *flow,u32 attacker,u32 target,u32 move,
                              u32 check_type,u32 maximum,unsigned hit) {
    if(move==TRIPLE_AXEL)
        return axel_hit(flow,attacker,target,check_type,maximum,20*hit);
    return acrobatics_ai_damage(flow,attacker,target,move,check_type,maximum);
}

u32 r17_ai_damage(void *flow,u32 attacker,u32 target,u32 move,u32 check_type,u32 maximum) {
    void *actor=ai_npc_actor(flow,attacker,target);
    u32 *filter=ai_mold_filter(actor),old=0;
    if(filter) { old=*filter;*filter=0x021C1111; }
    unsigned kind=actor ? multihit_kind(move) : 0;
    unsigned damage=kind ? ai_hit_damage(flow,attacker,target,move,check_type,maximum,1) :
        acrobatics_ai_damage(flow,attacker,target,move,check_type,maximum);
    if(kind==2) damage*=2;
    if(kind==5) damage=ai_skill_link(actor) ? damage*5 : (damage*31+5)/10;
    if(kind==3) {
        unsigned accuracy=ai_skill_link(actor) ? 100 : axel_accuracy(flow,actor,target);
        unsigned second=axel_hit(flow,attacker,target,check_type,maximum,40);
        unsigned third=axel_hit(flow,attacker,target,check_type,maximum,60);
        /* Like the stock damage comparison, condition on the first hit. */
        damage+=(second*accuracy*100+third*accuracy*accuracy+5000)/10000;
    }
    if(filter) *filter=old;
    return damage;
}

/* Conservative KO check assumes the first hit connects, as the native
 * selector does for ordinary attacks. Subsequent conditional hits differ. */
static int multihit_ko(void *flow,void *actor,void *foe,unsigned move,unsigned kind) {
    unsigned attacker=R8(actor,0x19),target=R8(foe,0x19);
    if(!r17_ai_type(flow,attacker,target,move)) return 0;
    u32 *filter=ai_mold_filter(actor),old=0;
    if(filter) { old=*filter;*filter=0x021C1111; }
    unsigned hits=kind==5 ? (ai_skill_link(actor) ? 5 : 2) : kind;
    if(kind==3 && !ai_skill_link(actor) && axel_accuracy(flow,actor,target)<100) hits=1;
    unsigned hp=R16(foe,0x10);
    unsigned doll=FN(0x021BCCBC,u32,void*)(foe) ? R16(foe,0x1F2) : 0;
    int protected=hp==R16(foe,0xE) &&
        (usable_item(flow,foe,275) || (!filter && ability(foe)==5 && !active_condition(foe,16)));
    unsigned per_hit=kind==3 ? 0 : ai_hit_damage(flow,attacker,target,move,1,0,1);
    for(unsigned hit=1;hit<=hits && hp;++hit) {
        unsigned damage=kind==3 ? ai_hit_damage(flow,attacker,target,move,1,0,hit) : per_hit;
        if(doll) { doll=damage>=doll ? 0 : doll-damage;continue; }
        if(!damage) continue;
        if(damage<hp) hp-=damage;
        else hp=protected ? 1 : 0;
        protected=0;
    }
    if(filter) *filter=old;
    return !hp;
}
