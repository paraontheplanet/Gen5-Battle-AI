#include "shin_core.h"

/* Decision rules from jojobear13/shinpokered a7a9b1361e55...
 * Preserve executed source quirks, including current-only byte wrapping.
 * R2 adds positive-stage retention and required-sendout ranking.
 * Zero-positive normal-turn behavior stays identical to R1.
 */
static u8 plus(u8 s, unsigned n) { return s+n>255 ? 255 : s+n; }
static u8 minus(u8 s, unsigned n) { return s<n ? 0 : s-n; }
static u8 matchup(const ShinInput *in,ShinEffect eff,u8 a,u8 one,u8 two,unsigned defender) {
    return a==4 && in->ground_immune[defender] ? 0 : eff(a,one,two);
}
u8 shin_stage_threshold(const ShinInput *in) {
    unsigned n=in->min_stage<7 ? 7-in->min_stage : 0;
    unsigned drop=in->attack_drop>in->spattack_drop ? in->attack_drop : in->spattack_drop;
    unsigned custom=drop>=4 ? 8 : drop==3 ? 6 : drop==2 ? 4 : drop;
    return n>custom ? n : custom;
}
static u8 base_score(const ShinInput *in, unsigned n, ShinEffect eff, int entering) {
    const ShinMon *m=&in->party[n], *p=&in->player;
    u8 s=160, tracker=0;
    if (!m->hp) return 15;
    if (m->speed>p->speed) s=plus(s,2);
    /* Original full-HP helper compares low bytes even when high HP > max. */
    if ((m->hp>>8)>=(m->max_hp>>8) && (u8)m->hp>=(u8)m->max_hp) s=plus(s,2);
    else {
        if (m->hp < 3*(m->max_hp>>2)) s=minus(s,1);
        if (m->hp < (m->max_hp>>1)) s=minus(s,2);
        if (m->hp < (m->max_hp>>2)) s=minus(s,2);
    }
    unsigned sleep=m->status&7;
    if (sleep>=2) s=minus(s,5);
    /* The source's jr nz tests cp 2; do not 'fix' awake status penalties. */
    if (sleep==2) {
        if (m->status&0x58) s=minus(s,2);
        else if (m->status&0x20) s=minus(s,10);
    }
    /* Resistance bonuses are erased by the actual loop minimum clamp. */
    for (int k=3;k>=0;--k) {
        ShinMove v=p->moves[k];
        if (!v.id || v.power<2) continue;
        if ((in->effects_valid ? in->incoming_effect[n][k] : matchup(in,eff,v.type,m->type[0],m->type[1],n))>=20) {
            s=minus(s,v.power>>2);
            if (!entering && n!=in->current && !in->trapped) s=minus(s,15);
        }
    }
    for (unsigned k=0;k<4;++k) {
        ShinMove v=m->moves[k];
        if (!v.id) break;
        if (v.power<2) continue;
        u8 e=in->effects_valid ? in->outgoing_effect[n][k] : matchup(in,eff,v.type,p->type[0],p->type[1],6);
        if (e >= (tracker&127)) tracker=e | (v.power>=60 ? 128 : 0);
    }
    unsigned best=tracker&127;
    if (best<10) s=minus(s,5);
    else if (best>=20) s=plus(s,2);
    if (best!=10 && (tracker&128)) s=plus(s,3);
    if (entering || m->flagged) s=minus(s,5);
    for (unsigned k=0;k<2;++k) {
        if (k && p->type[1]==p->type[0]) continue;
        u8 e=in->effects_valid ? in->potential_effect[n][k] : matchup(in,eff,p->type[k],m->type[0],m->type[1],n);
        if (e>=0x10) s=minus(s,3);
        if (e>=0x15) s=minus(s,3);
    }
    return s;
}
u8 shin_rank_bonus(const ShinInput *in) {
    /* Positive increments: Atk, Def, SpA, SpD, Spe, Acc, Eva. */
    unsigned action=4u*in->positive[0]+4u*in->positive[2]+
                    4u*in->positive[4]+3u*in->positive[5];
    unsigned passive=6u*in->positive[1]+6u*in->positive[3]+16u*in->positive[6];
    if ((in->yawn || (in->party[in->current].status&7)) && !in->sleep_cure)
        action>>=in->sleep_talk ? 1 : 2;
    unsigned value=action+passive;
    return value>32 ? 32 : value;
}
void shin_replace(const ShinInput *in, ShinResult *r, ShinEffect eff) {
    *r=(ShinResult){0}; r->target=255;
    if (!in->count || in->count>6) return;
    /* Fresh sendouts: no voluntary-entry penalty, volatile ranks, HP stay
       veto, triggers/RNG, or current-turn input. Appearance sets the flag. */
    for (unsigned i=0;i<in->count;++i)
        if (in->party[i].hp) r->scores[i]=base_score(in,i,eff,1);
    for (unsigned id=0;id<24;++id) for (unsigned i=0;i<in->count;++i)
        if (in->party[i].hp && in->party[i].roster_id==id &&
            (r->target==255 || r->scores[i]>r->best_score)) {
            r->target=i; r->best_score=r->scores[i];
        }
}
static u8 draw(ShinResult *r, ShinRandom rng, void *ctx) {
    ++r->rng_draws;
    return rng(ctx);
}
static unsigned incoming_chance(unsigned power) {
    unsigned old=(power>>1)+(power>>2);
    unsigned linear=power>20 ? ((power-20)*128+50)/100 : 0;
    unsigned chance=old>linear ? old : linear;
    return chance>256 ? 256 : chance;
}
static u8 attack_target(const ShinInput *in,const ShinResult *r,u8 mask) {
    u8 target=255;
    for(unsigned id=0;id<24;++id) for(unsigned i=0;i<in->count;++i)
        if(i!=in->current && in->party[i].hp && in->party[i].roster_id==id &&
           (mask&(1u<<i)) && !(in->excluded_mask&(1u<<i)) &&
           r->scores[i]>r->current_score &&
           (target==255 || r->scores[i]>r->scores[target])) target=i;
    return target;
}
void shin_decide_attack(const ShinInput *in, ShinResult *r, ShinEffect eff, ShinRandom rng, void *ctx,const ShinAttack *attack) {
    *r=(ShinResult){0}; r->target=255;
    if (!in->count || in->count>6 || in->current>=in->count) return;
    for (unsigned i=0;i<in->count;++i) r->scores[i]=base_score(in,i,eff,0);
    /* Iterate in original stable roster order, not the swapped BW2 party order. */
    for (unsigned id=0;id<24;++id) for (unsigned i=0;i<in->count;++i) {
        if (i==in->current || !in->party[i].hp || in->party[i].roster_id!=id || (in->excluded_mask&(1u<<i))) continue;
        if (!r->best_score || r->scores[i]>r->best_score) {
            r->target=i; r->best_score=r->scores[i];
        }
    }
    u8 current=r->scores[in->current];
    current-=in->toxic ? 5:0;
    current-=in->trapped ? 5:0;
    current-=in->confused ? 2:0;
    current-=in->seeded ? 2:0;
    current-=in->disabled ? 2:0;
    if (in->min_stage<7) current-=7-in->min_stage;
    r->current_score=current;
    if (in->yawn && !in->yawn_ready) { r->current_score-=20; r->yawn_penalty=20; }
    r->rank_bonus=shin_rank_bonus(in);
    r->current_score+=r->rank_bonus;
    u8 safe_target=255; int safe_score=-1;
    for (unsigned id=0;id<24;++id) for (unsigned i=0;i<in->count;++i)
        if (i!=in->current && in->party[i].hp && in->party[i].roster_id==id &&
            (in->safe_mask&(1u<<i)) && !(in->excluded_mask&(1u<<i)) && r->scores[i]>safe_score) {
            safe_target=i; safe_score=r->scores[i];
        }
    int safe_trigger=in->reactive_trigger && safe_target!=255 && safe_score>r->current_score;
    if (safe_trigger && !in->choice_trigger) { r->target=safe_target; r->best_score=safe_score; }
    if (r->target==255) return;
    r->stage=SHIN_SCORE_STAY;
    if (r->current_score>=r->best_score) return;
    r->stage=SHIN_HP_VETO;
    u8 immune=255,resist=255;
    if(attack && attack->damaging && attack->current_effect) {
        immune=attack_target(in,r,attack->immune_mask);
        if(attack->current_effect>=20) resist=attack_target(in,r,attack->resist_mask);
    }
    int low=in->party[in->current].hp < (in->party[in->current].actual_max_hp>>2);
    if(low && immune==255) return;
    u8 t=TR_NONE, status=in->party[in->current].status;
    if(low) goto incoming;
    /* User's sole custom trigger comes after the original score and HP gates. */
    if (in->yawn) t=TR_YAWN;
    else if (in->choice_trigger) t=in->choice_trigger;
    else if (safe_trigger) t=in->reactive_trigger;
    else if (in->toxic && draw(r,rng,ctx)<85) t=TR_TOXIC;
    else if (in->trapped && draw(r,rng,ctx)<64) t=TR_TRAP;
    else if (in->confused && draw(r,rng,ctx)<64) t=TR_CONFUSION;
    else if ((status&7) && (draw(r,rng,ctx)&7)<((status&7)>>2)) t=TR_SLEEP;
    else if (in->seeded && draw(r,rng,ctx)<32) t=TR_SEED;
    else if (in->disabled && draw(r,rng,ctx)<32) t=TR_DISABLE;
    else if (in->min_stage<7 && (draw(r,rng,ctx)&7)<shin_stage_threshold(in)) t=TR_STAGES;
    else {
incoming:
      if(attack) {
        if(immune!=255) {
            /* Exact 80% of accepted AI bytes; no second weakness lottery. */
            u8 value; do { value=draw(r,rng,ctx); } while(value>=250);
            if(value<200) { t=TR_IMMUNE;r->target=immune;r->best_score=r->scores[immune]; }
        } else if(!low && resist!=255 && in->incoming.power>=2 &&
                  draw(r,rng,ctx)<incoming_chance(in->incoming.power)) {
            t=TR_INCOMING;r->target=resist;r->best_score=r->scores[resist];
        }
      } else if (in->incoming.power>=2 &&
             (in->effects_valid ? in->selected_effect : matchup(in,eff,in->incoming.type,in->active_type[0],in->active_type[1],in->current))>=20 &&
             draw(r,rng,ctx)<((in->incoming.power>>1)+(in->incoming.power>>2))) t=TR_INCOMING;
      if(!t && !low && !in->party[in->current].flagged && (status&0xF8) && draw(r,rng,ctx)<64) t=TR_STATUS;
    }
    r->trigger=t; r->stage=t ? SHIN_SWITCH : SHIN_TRIGGER_FAILED;
}
void shin_decide(const ShinInput *in,ShinResult *r,ShinEffect eff,ShinRandom rng,void *ctx) {
    shin_decide_attack(in,r,eff,rng,ctx,0);
}
