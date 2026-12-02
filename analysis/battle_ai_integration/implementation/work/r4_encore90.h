/* Encore follow-up: a single 90% forced-escape / 10% ordinary-Shin policy.
 * Only confirmed unfavorable attack locks and the existing forced status
 * classes enter here. Choice, Yawn, retry/evasion/unsupported Encore, role
 * planning and non-Encore switching retain their original paths.
 */
static int r4_encore90(void *flow,void *npc,void *p,void *player,
                       const ShinInput *in,const R4Lock *lock,
                       const R4Encore *encore,ShinResult *r) {
    unsigned kind=encore->kind;
    unsigned trigger=lock->reason==TR_ENCORE_ATTACK ? TR_ENCORE_ATTACK :
        kind && kind!=EC_RETRY && kind!=EC_EVASION && kind!=EC_UNSUPPORTED ?
        encore->trigger : 0;
    if(!trigger) return 0;

    /* Obtain the unchanged core scores without spending any RNG. The
     * nonzero explicit trigger prevents all probabilistic core branches;
     * this provisional action is discarded before the policy coin.
     */
    ShinInput scoring=*in;scoring.choice_trigger=trigger;
    shin_decide(&scoring,r,bw2_effect,bw2_random,npc);
    r->stage=SHIN_SCORE_STAY;r->target=255;r->trigger=0;
    unsigned incoming=in->incoming.id;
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
    if(target==255) { shin_diag.lock_hold_reason=4;return 1; }

    /* Exactly 90%, not a rounded 230/256 byte threshold. Rejection of the
     * six high byte values leaves 250 equiprobable outcomes: 225 escape,
     * 25 ordinary evaluation. Rejections are RNG draws, not extra policy
     * attempts, and use only the existing NPC AI generator.
     */
    unsigned roll,draws=0;
    do { roll=bw2_random(npc);++draws; } while(roll>=250);
    if(roll>=225) {
        shin_diag.encore_roll=2;
        /* The ordinary evaluation includes the newly agreed incoming policy;
           no Encore override or second Encore/lowHP coin is added. */
        ShinAttack attack=r5_attack(flow,p,player,in);
        shin_decide_attack(in,r,bw2_effect,bw2_random,npc,&attack);
        r->rng_draws+=draws;
        /* No second Encore override/low-HP coin after this ordinary branch. */
        return 1;
    }
    shin_diag.encore_roll=1;r->rng_draws=draws;
    r->target=target;r->best_score=r->scores[target];
    r->stage=SHIN_SWITCH;r->trigger=trigger;
    shin_diag.lock_hold_reason=0;
    shin_diag.lock_reason=trigger;shin_diag.lock_target=target;
    shin_diag.lock_entry_damage=damaging && !measured ? 65535 : entry;
    return 1;
}
