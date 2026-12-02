/* R12.2: keep native penalties for blocked direct sleep instead of forcing
 * zero. Drowsy-target Yawn is capped at 90 without raising a lower score.
 * Retain native negative deltas and R5 Encore risk.
 * Knowledge is the native AI's observed target view, not its selected action.
 * The caller validates distinct client/server mons and owns query_begin/end.
 */
static unsigned sleep_kind(unsigned move) {
    if(!move || move>=560) return 0;
    if(move==281) return 2;
    return move_field(move,28)==1;
}
/* Test the equipped set, regardless of temporary move restrictions. */
static int sleep_bonus_eligible(void *mon, unsigned move) {
    enum { SLEEP_POWDER=79, SPORE=147, PROTECT=182, DETECT=197,
           COMPOUND_EYES=14 };
    if(move==SPORE || (move==SLEEP_POWDER && ability(mon)==COMPOUND_EYES))
        return 1;
    for(unsigned slot=0;slot<4;++slot) {
        unsigned other=FN(0x021BB400,u32,void*,u32)(mon,slot);
        if(!other || other>=560 || other==move || other==PROTECT || other==DETECT)
            continue;
        if(!move_field(other,2) && !sleep_kind(other)) return 1;
    }
    return 0;
}
static int sleep_ability_blocks(unsigned move,unsigned a) {
    return a==15 || a==72 || (a==156 && reflected(move)) ||
           (a==43 && move_flag(move,8));
}

static struct {
    void *ai;
    u8 ability[4], valid, target;
} sleep_view;

/* The first mon lookup in the native singles selector starts a fresh view. */
void *sleep_begin_view(void *ai,unsigned side) {
    sleep_view.ai=ai;
    sleep_view.valid=0;
    sleep_view.target=R8(ai,0x95);
    return FN(0x0218213C,void*,void*,u32)(ai,side);
}

u32 sleep_basic_ability(void *vm,void *ai) {
    unsigned site=(u32)PTR(vm,0x20)-(u32)PTR(ai,0xAC);
    u32 result=FN(0x02180D6C,u32,void*,void*)(vm,ai);
    /* PC points at the first operand. Basic's GetAbility at 0x148 feeds
     * the sound immunity branch. 0x770 follows status and Safeguard checks. */
    enum { BASIC_SOUND=0x14A, BASIC_SLEEP=0x772 };
    unsigned slot=R8(ai,1),move=R16(ai,2);
    if(ai!=sleep_view.ai || R8(ai,0x95)!=sleep_view.target ||
       R8(ai,0x45)!=0 || !(R32(ai,0x40)&4) || slot>=4 ||
       (site!=BASIC_SOUND && site!=BASIC_SLEEP) || sleep_kind(move)!=1)
        return result;

    unsigned seen=R32(ai,0x38);
    sleep_view.ability[slot]=seen;
    sleep_view.valid|=1u<<slot;
    int blocks=site==BASIC_SOUND ? seen==43 && move_flag(move,8)
                               : seen==15 || seen==72 || (seen==156 && reflected(move));
    void *m,*player;
    if(blocks && r10_score_context(ai,&m,&player) && breaks_ability(m))
        R32(ai,0x38)=0;
    return result;
}

static int sleep_native_delta(void *ai,int native) {
    if(!(R32(ai,0x40)&4) || R8(ai,0x45)!=2 || native!=1 ||
       R8(ai,1)>=4 || sleep_kind(R16(ai,2))!=1) return native;
    void *m,*player;
    return r10_score_context(ai,&m,&player) && sleep_bonus_eligible(m,R16(ai,2))
        ? 0 : native;
}

static unsigned sleep_view_for_slot(void *ai,unsigned slot) {
    unsigned target=R8(ai,0x95);
    if(sleep_view.ai==ai && sleep_view.target==target && (sleep_view.valid&(1u<<slot)))
        return sleep_view.ability[slot];
    /* A path without a Basic observation can use the public view. */
    if(active_condition(PTR(ai,0xC0),16)) return 0;
    return FN(0x021E0C2C,u32,u32)(target);
}
static void sleep_score(void *ai,void *flow,void *m,void *player) {
    if(!(R32(ai,0x40)&4)) return;
    unsigned roll=R32(ai,0xCC);
    for(unsigned k=0;k<4;++k) {
        int *score=(int*)((u8*)ai+4+4*k);
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,k),kind=sleep_kind(move);
        if(!kind || *score<=0 || !FN(0x021BB4C4,u32,void*,u32)(m,k)) continue;
        /* No new Yawn bonus, immunity rewrite or consecutive-turn cooldown.
         * A failed attempt or a different clean target may be tried again. */
        if(kind==2) {
            if(active_condition(player,14) && *score>90) *score=90;
            continue;
        }
        void *npc=PTR(PTR(ai,0xB0),0x14);
        if(FN(0x021B4EF8,u32,void*,void*,u32,void*)(npc,PTR(ai,0xBC),move,0)) {
            *score=0;continue;
        }
        if(roll>=205 || !sleep_bonus_eligible(m,move)) continue;
        unsigned target=R8(ai,0x95),risk=0;
        for(unsigned j=0;j<4;++j) {
            unsigned known=R16(ai,0x4C+8*target+2*j);
            if(known==214 || known==277) risk=1;
        }
        int blocked=FN(0x021BC1E8,u32,void*)(player) ||
            FN(0x021AC550,u32,void*,u32,u32)(flow,target,2) ||
            (FN(0x021BCCBC,u32,void*)(player) && !move_flag(move,13)) ||
            risk || (!breaks_ability(m) && sleep_ability_blocks(move,sleep_view_for_slot(ai,k)));
        if(!blocked) *score+=3;
    }
}
