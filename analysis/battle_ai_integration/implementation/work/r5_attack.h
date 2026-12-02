/* Only the incoming-attack reason uses these masks. Other reasons keep their
 * own candidate selection, gates and RNG. Caller owns native query scope. */
static ShinAttack r5_attack(void *flow,void *p,void *player,const ShinInput *in) {
    ShinAttack a={0};unsigned move=in->incoming.id;
    if(!move || !move_field(move,2)) return a;
    a.damaging=1;
    a.current_effect=shin_effect_value(actual_effect(flow,player,mon_at(p,in->current),move));
    for(unsigned i=0;i<in->count;++i) {
        if(i==in->current || !in->party[i].hp || (in->excluded_mask&(1u<<i))) continue;
        unsigned e=actual_effect(flow,player,mon_at(p,i),move);
        if(!e) a.immune_mask|=1u<<i;
        else if(e<3) a.resist_mask|=1u<<i;
    }
    return a;
}
