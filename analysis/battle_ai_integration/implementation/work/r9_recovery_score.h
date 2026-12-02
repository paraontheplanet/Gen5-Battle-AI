/* R9: score-only healing. No new persistent state, RNG draw, mon copy or
 * selected-player-action read. The existing caller owns query_begin/end. */
static unsigned recovery_kind(unsigned move) {
    if(move==234 || move==235 || move==236) return 2;
    return move==105 || move==135 || move==208 || move==303 || move==355 || move==456;
}
static unsigned recovery_part(unsigned maximum,unsigned divisor) {
    unsigned n=maximum/divisor;return n ? n : 1;
}
static unsigned recovery_cap(unsigned hp,unsigned gain,unsigned maximum) {
    return hp+gain<maximum ? hp+gain : maximum;
}
static unsigned recovery_weather_damage(void *flow,void *m,unsigned weather) {
    if(ability(m)==98) return 0; /* Magic Guard is a later damage-action gate. */
    unsigned raw=FN(0x021BDB28,u32,void*,u32)(m,weather);
    return raw ? FN(0x021A9038,u32,void*,void*,u32,u32)(flow,m,weather,raw) : 0;
}
static int recovery_residual(void *flow,void *m,unsigned weather) {
    unsigned a=ability(m);
    return a!=98 && ((active_condition(m,5) && a!=90) || active_condition(m,4) ||
        active_condition(m,18) || active_condition(m,10) || active_condition(m,8) ||
        recovery_weather_damage(flow,m,weather));
}
/* Common end-turn HP costs and verified Leftovers/Poison Heal. Unknown
 * escalating poison or trapping detail withholds a new bonus, never assumes
 * zero damage. Weather comes before item recovery and may itself be fatal.
 * This is a conservative projection, not a full end-turn action simulator. */
static int recovery_end_hp(void *flow,void *m,unsigned hp,unsigned weather) {
    unsigned maximum=R16(m,0xE),a=ability(m);
    unsigned loss=recovery_weather_damage(flow,m,weather);
    if(loss>=hp) return 0;
    hp-=loss;
    if(!active_condition(m,15) && usable_item(flow,m,234))
        hp=recovery_cap(hp,recovery_part(maximum,16),maximum);
    if(a==98) return hp;
    loss=0;unsigned heal=0;
    if(active_condition(m,5)) {
        if(a==90) {
            if(!active_condition(m,15)) heal=recovery_part(maximum,8);
        } else {
            if(FN(0x021CE9F8,u32,u32)(condition(m,5))) return -1;
            loss+=recovery_part(maximum,8);
        }
    }
    if(active_condition(m,4)) loss+=recovery_part(maximum,a==85 ? 16 : 8);
    if(active_condition(m,18)) loss+=recovery_part(maximum,8);
    if(active_condition(m,10)) loss+=recovery_part(maximum,4);
    if(active_condition(m,8)) return -1;
    /* Do not let later Poison Heal resurrect a mon killed by Leech Seed.
     * Other residual ordering is conservatively grouped before that heal. */
    return loss>=hp ? 0 : recovery_cap(hp-loss,heal,maximum);
}
/* Native availability checks use the actual client and BattleMon, including
 * locks/Disable/Taunt/Heal Block. PP is a separate native slot query. */
static int recovery_usable(void *client,void *m,unsigned move,unsigned slot) {
    return move && move<560 && FN(0x021BB4C4,u32,void*,u32)(m,slot) &&
        !FN(0x021B4EF8,u32,void*,void*,u32,void*)(client,m,move,0);
}
static void recovery_score(void *ai,void *flow,void *m,void *player) {
    if(!(R32(ai,0x40)&4)) return;
    unsigned hp=R16(m,0x10),maximum=R16(m,0xE),roll=R32(ai,0xCC);
    if(!hp || !maximum || hp>=maximum || roll>255) return;
    void *main=PTR(flow,4),*client=PTR(main,0x14),*opponent=PTR(main,0x10);
    unsigned slots=0,first=0;
    for(unsigned k=0;k<4;++k) {
        unsigned v=FN(0x021BB400,u32,void*,u32)(m,k);
        if(((int*)((u8*)ai+4))[k]>0 && recovery_kind(v) && recovery_usable(client,m,v,k)) {
            slots|=1u<<k;first=v;
        }
    }
    if(!slots) return;
    unsigned ns=FN(0x021A0B1C,u32,void*,void*,u32)(flow,m,0);
    unsigned ps=FN(0x021A0B1C,u32,void*,void*,u32)(flow,player,0);
    int slower=ns<ps;
    if(FN(0x021D61B4,u32,u32)(1)) slower=ns>ps;
    /* Preserve native HP bands; use high seven bits for their exact70/256
     * and30/256 gates, independently of bit0's new50% +2. */
    int needed=slower ? hp*100<maximum*70 || (roll>>1)<15 :
        hp*100<maximum*50 || (hp*100<maximum*81 && (roll>>1)<35);
    if(!needed) {
        for(unsigned k=0;k<4;++k) if(slots&(1u<<k)) ((int*)((u8*)ai+4))[k]=97;
        return;
    }
    unsigned weather=FN(0x021A6CA0,u32,void*)(flow);
    unsigned before=0,after=0;
    int supported=1;
    unsigned priority=FN(0x021A0AC0,u32,void*,u32,void*)(flow,first,m);
    for(unsigned k=0;k<4;++k) {
        unsigned v=FN(0x021BB400,u32,void*,u32)(player,k);
        if(!recovery_usable(opponent,player,v,k) || !move_field(v,2)) continue;
        if(!ordinary_damage(v)) { supported=0;continue; }
        unsigned damage=r4_damage_max(flow,player,m,v);
        unsigned pp=FN(0x021A0AC0,u32,void*,u32,void*)(flow,v,player);
        int pre=pp>priority || (pp==priority && (slower || ns==ps));
        int post=pp<priority || (pp==priority && (!slower || ns==ps));
        /* Chance-order items/abilities: both possible orders, no RNG draw. */
        if(pp==priority && (ability(m)==100 || ability(player)==100 ||
            usable_item(flow,m,217) || usable_item(flow,player,217) ||
            usable_item(flow,m,210) || usable_item(flow,player,210) ||
            usable_item(flow,m,279) || usable_item(flow,player,279) ||
            usable_item(flow,m,316) || usable_item(flow,player,316))) pre=post=1;
        if(pre && damage>before) before=damage;
        if(post && damage>after) after=damage;
    }
    unsigned residual=supported && recovery_residual(flow,player,weather);
    unsigned snatch=FN(0x021BB690,u32,void*,u32)(player,289);
    for(unsigned k=0;k<4;++k) if(slots&(1u<<k)) {
        int value=100;
        unsigned v=FN(0x021BB400,u32,void*,u32)(m,k);
        {
            unsigned gain=recovery_part(maximum,2);
            if(recovery_kind(v)==2) gain=weather==1 ? maximum*2/3 :
                weather ? recovery_part(maximum,4) : gain;
            if(!gain) gain=1;
            if(before>=hp) value=97;
            else {
                unsigned early=recovery_cap(hp,gain,maximum);
                if(after>=early) value=97;
                else if(supported) {
                    unsigned late=recovery_cap(hp-before,gain,maximum);
                    unsigned end=early-after;
                    if(late<end) end=late;
                    int final=recovery_end_hp(flow,m,end,weather);
                    if(!final) value=97;
                    else if(final>0 && (unsigned)final>=hp &&
                        (!snatch || ((roll*73+41)&255)>=100))
                        value=100+((roll&1) ? 2 : 0)+residual;
                }
            }
        }
        ((int*)((u8*)ai+4))[k]=value;
    }
}
