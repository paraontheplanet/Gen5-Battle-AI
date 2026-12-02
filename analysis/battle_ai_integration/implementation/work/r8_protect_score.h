/* Compare current battle speeds before an end-turn speed benefit. */
static int protect_speed_preparation(void *flow,void *m,void *player) {
    return !FN(0x021D61B4,u32,u32)(1) &&
           FN(0x021A0B1C,u32,void*,void*,u32)(flow,m,0) <
           FN(0x021A0B1C,u32,void*,void*,u32)(flow,player,0);
}

static unsigned orb_protect_bonus(void *flow,void *m,void *player,unsigned a) {
    enum { GUTS=62, QUICK_FEET=95, TOXIC_BOOST=137, TOXIC_ORB=272, FLAME_ORB=273 };
    if(a!=GUTS && a!=QUICK_FEET && a!=TOXIC_BOOST) return 0;
    unsigned item=R16(m,0x12);
    if(item!=TOXIC_ORB && (item!=FLAME_ORB || a==TOXIC_BOOST)) return 0;
    if(!usable_item(flow,m,item)) return 0;

    /* Mirror the orb's status-admission query on the server holder. Mode
     * and notification flag are zero. Do not queue or apply the effect. */
    unsigned condition_id=item==TOXIC_ORB ? 5 : 4;
    unsigned data=item==TOXIC_ORB ? FN(0x021CE9D8,u32,void)() :
                                    FN(0x021BDC6C,u32,u32)(condition_id);
    if(FN(0x021A6990,u32,void*,void*,void*,u32,u32,u32,u32)
        (flow,m,m,condition_id,data,0,0)) return 0;
    if(a==QUICK_FEET) return protect_speed_preparation(flow,m,player) ? 4 : 0;
    return 3;
}

/* R8 replaces the native Expert Protect/Detect preference at the existing
 * post-score hook. Native zero/PP gates and the later R5 Encore penalty stay.
 * No final-action writer, damage search, RNG draw or new persistent state. */
static void protect_score(void *ai,void *flow,void *m,void *player) {
    if(!(R32(ai,0x40)&4)) return;
    unsigned slots=0;
    for(unsigned k=0;k<4;++k) {
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,k);
        if((move==182 || move==197) && ((int*)((u8*)ai+4))[k]>0 &&
           FN(0x021BB4C4,u32,void*,u32)(m,k)) slots|=1u<<k;
    }
    if(!slots) return;
    unsigned bonus=0,previous=FN(0x021BC6E8,u32,void*)(m);
    unsigned roll=R32(ai,0xCC);
    /* Previous attempt is native state too. Its successful-chain counter
     * resets after a failure; a failed previous Protect still gets no bonus. */
    if(previous!=182 && previous!=197 && previous!=203 && roll<256) {
        unsigned a=ability(m),d=ability(player);
        if(R16(m,0x10)<R16(m,0xE) && (roll&1) && !active_condition(m,15)) {
            if(a==90 && active_condition(m,5)) bonus=3;
            else if(usable_item(flow,m,234)) bonus=2;
        }
        if((roll&2) && d!=98 &&
           ((active_condition(player,5) && d!=90) || active_condition(player,4) ||
            active_condition(player,18) || active_condition(player,10) || active_condition(player,8))) bonus+=2;
        if(roll<205) {
            if(a==3 && R8(m,0x100)<12 && protect_speed_preparation(flow,m,player)) bonus+=4;
            unsigned orb=orb_protect_bonus(flow,m,player,a);
            if(orb>bonus) bonus=orb;
        }
        if(bonus>4) bonus=4;
    }
    for(unsigned k=0;k<4;++k) if(slots&(1u<<k)) ((int*)((u8*)ai+4))[k]=100+bonus;
}
