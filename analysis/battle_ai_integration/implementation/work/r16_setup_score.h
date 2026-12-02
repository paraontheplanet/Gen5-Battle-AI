/* R16 singles setup. Use the AI's revealed move view and public types.
 * The common score caller owns the native read-only query scope. */
enum {
    SETUP_SWORDS_DANCE=14, SETUP_GROWTH=74, SETUP_BARRIER=112, SETUP_FOCUS_ENERGY=116,
    SETUP_AMNESIA=133, SETUP_ACID_ARMOR=151, SETUP_CURSE=174, SETUP_STOCKPILE=254,
    SETUP_TAIL_GLOW=294, SETUP_COSMIC_POWER=322, SETUP_BULK_UP=339,
    SETUP_IRON_DEFENSE=334, SETUP_CALM_MIND=347, SETUP_NASTY_PLOT=417, SETUP_COIL=489,
    SETUP_DEFEND_ORDER=455, SETUP_HONE_CLAWS=468, SETUP_COTTON_GUARD=538,
    SETUP_DRAGON_DANCE=349, SETUP_QUIVER_DANCE=483, SETUP_SHELL_SMASH=504,
    SETUP_SHIFT_GEAR=508, SETUP_FAKE_OUT=252,
    SETUP_PHYSICAL=1, SETUP_SPECIAL=2, SETUP_EITHER=3, SETUP_NEUTRAL_PRIORITY=7,
    SETUP_SIMPLE=86, SETUP_UNAWARE=109, SETUP_CONTRARY=126,
    SETUP_SALAC_BERRY=203, SETUP_STORED_POWER=500, SETUP_UNAWARE_ONLY=2,
    SETUP_DOUBLE_TEAM=104, SETUP_MINIMIZE=107, SETUP_BELLY_DRUM=187,
    SETUP_SITRUS_BERRY=158
};

typedef struct {
    u8 effect, priority, boosted, multi, defense_category, weak_priority;
} SetupThreat;

typedef struct {
    u8 applies, defense, special_defense;
    signed char speed;
} SetupGain;

typedef struct {
    unsigned walls, screened, unscreened, substitute_priority;
} DrumThreats;

static SetupGain setup_gain(void *flow,void *m,unsigned move) {
    switch(move) {
    case SETUP_SWORDS_DANCE: case SETUP_NASTY_PLOT: case SETUP_TAIL_GLOW:
    case SETUP_FOCUS_ENERGY: case SETUP_HONE_CLAWS:
        return (SetupGain){1,0,0,0};
    case SETUP_GROWTH:
        return (SetupGain){FN(0x021A6CA0,u32,void*)(flow)==1 ? 1 : SETUP_UNAWARE_ONLY,0,0,0};
    case 159: /* The original Sharpen slot is Nuzzle in Redux. */
        return (SetupGain){move_field(move,2) ? 0 : SETUP_UNAWARE_ONLY,0,0,0};
    case 96: case 336: case 526: /* Meditate, Howl, Work Up. */
    case SETUP_BELLY_DRUM:
    case SETUP_DOUBLE_TEAM: case SETUP_MINIMIZE:
        return (SetupGain){SETUP_UNAWARE_ONLY,0,0,0};
    case 106: case 110: case 111: /* Harden, Withdraw, Defense Curl. */
        return (SetupGain){SETUP_UNAWARE_ONLY,1,0,0};
    case SETUP_DRAGON_DANCE: case SETUP_QUIVER_DANCE: return (SetupGain){1,0,0,1};
    case SETUP_SHIFT_GEAR: return (SetupGain){1,0,0,2};
    case SETUP_SHELL_SMASH:
        /* Holding Salac alone exempts Shell Smash from the shared risk score. */
        return (SetupGain){R16(m,0x12)!=SETUP_SALAC_BERRY,0,0,2};
    case SETUP_BULK_UP: case SETUP_COIL: return (SetupGain){1,1,0,0};
    case SETUP_BARRIER: case SETUP_ACID_ARMOR: case SETUP_IRON_DEFENSE:
        return (SetupGain){1,2,0,0};
    case SETUP_COTTON_GUARD: return (SetupGain){1,3,0,0};
    case SETUP_CALM_MIND: return (SetupGain){1,0,1,0};
    case SETUP_AMNESIA: return (SetupGain){1,0,2,0};
    case SETUP_COSMIC_POWER: case SETUP_DEFEND_ORDER: return (SetupGain){1,1,1,0};
    case SETUP_STOCKPILE:
        /* Leave the native failure score at the three-use cap. */
        return (SetupGain){R8(m,0x157)<3,1,1,0};
    case SETUP_CURSE:
        if(!FN(0x021BB754,u32,void*,u32)(m,7)) return (SetupGain){1,1,0,-1};
        break;
    }
    return (SetupGain){0};
}

static int setup_stage_after(int stage,int delta,unsigned a) {
    if(a==SETUP_SIMPLE) delta*=2;
    if(a==SETUP_CONTRARY) delta=-delta;
    int after=stage+delta;
    if(after<0) return 0;
    return after>12 ? 12 : after;
}

static int setup_dance_can_raise(void *m,unsigned move,unsigned own_ability) {
    if(own_ability==SETUP_CONTRARY) return 0;
    switch(move) {
    case SETUP_DRAGON_DANCE: case SETUP_SHIFT_GEAR:
        return R8(m,0xFC)<12 || R8(m,0x100)<12;
    case SETUP_QUIVER_DANCE:
        return R8(m,0xFE)<12 || R8(m,0xFF)<12 || R8(m,0x100)<12;
    default:
        return 0;
    }
}


static int setup_known_usable(void *mon,unsigned move) {
    if(!move || move>=560) return 0;
    unsigned slot=FN(0x021BB6B8,u32,void*,u32)(mon,move);
    return slot<4 && FN(0x021BB4C4,u32,void*,u32)(mon,slot) &&
        !(active_condition(mon,13) &&
          FN(0x021CEB00,u32,u32)(condition(mon,13))==move) &&
        (!active_condition(mon,11) || move_field(move,2));
}

static unsigned setup_player_lock(void *flow,void *player) {
    unsigned kind=active_condition(player,23) ? 23 :
        setup_public_choice(flow,player) && r4_choice(flow,player) ? 27 : 0;
    if(!kind) return 0;
    unsigned move=FN(0x021CEB00,u32,u32)(condition(player,kind));
    return setup_known_usable(player,move) ? move : 0;
}

static int substitute_bypass_threat(void *flow,void *m,void *player,unsigned move) {
    if(move==227) /* Even a newly created doll can be Encored. */
        return !active_condition(m,23) && !r4_choice(flow,m) &&
               !status_safe_current(flow,player,m,move);
    /* This engine uses flag 13 when filtering status targets. Its ordinary
     * damage list ignores it and the sound flag, so sound damage hits the doll. */
    if(move_field(move,2) || !move_flag(move,8) || !move_flag(move,13)) return 0;
    u32 param[5];FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,player,param);
    unsigned target=R32(param,12);
    if(target!=0 && target!=3 && target!=4 && target!=5 && target!=8 && target!=9) return 0;
    if(move==46 && !pivot_has_bench(party(flow,1))) return 0; /* Roar. */
    return !status_safe_current(flow,player,m,move);
}

static int setup_encore_safe(void *flow,void *m,void *player,unsigned move,unsigned *damage) {
    if(move_field(move,2)) {
        unsigned effect=actual_effect(flow,player,m,move);
        if(!effect) return 1;
        if(effect!=1 || pivot_move(move) || !ordinary_damage(move)) return 0;
        *damage=r4_damage_max(flow,player,m,move);
        return *damage && *damage<R16(m,0x10);
    }
    /* Active protection or recovery is a window. A failed or redundant
     * status move uses R4's existing target-specific classification. */
    if(move==182 || move==197 || move==203 || move==469 ||
       move==156 || move_field(move,1)==3) return 1;
    return r4_encore_status(flow,player,m,move)==EC_USELESS;
}

static int setup_screen_applies(unsigned move) {
    return move!=280 && move!=480 && move!=524;
}

static unsigned setup_halves(void *flow,void *m,unsigned type,unsigned move,
                             unsigned walls,unsigned weather,int unnerve) {
    /* Index by the engine's type enum. Native Dark and Ghost differ
     * from their order in the resist-berry item IDs. */
    static const u16 berries[18]={
        200,189,192,190,191,195,194,196,199,184,185,187,186,193,188,197,198,0
    };
    unsigned halves=type==10 && weather==1;
    if(!unnerve && type<18 && berries[type] && usable_item(flow,m,berries[type])) ++halves;
    if(walls && setup_screen_applies(move)) ++halves;
    return halves;
}

static unsigned setup_reduced(unsigned effect,unsigned halves) {
    while(effect>3 && halves) { --effect; --halves; }
    return effect;
}

/* Public species and form supply a category for hypothetical STAB. */
static unsigned setup_inferred_categories(void *player) {
    if(FN(0x021BCB64,u32,void*)(player)) return SETUP_EITHER;
    unsigned species=FN(0x021BB384,u32,void*)(player);
    if(!species) return SETUP_EITHER;
    unsigned form=FN(0x021BB8F4,u32,void*,u32)(player,19);
    unsigned attack=FN(0x0201EF30,u32,u32,u32,u32)(species,form,1);
    unsigned special=FN(0x0201EF30,u32,u32,u32,u32)(species,form,4);
    if(!attack || !special || attack==special) return SETUP_EITHER;
    return attack>special ? SETUP_PHYSICAL : SETUP_SPECIAL;
}

static int setup_fixed_damage(unsigned effect) {
    switch(effect) {
    case 26: case 38:                       /* Bide, one-hit KO. */
    case 40: case 41: case 87: case 88:      /* Super Fang, Dragon Rage, level damage, Psywave. */
    case 89: case 144: case 227:            /* Counter, Mirror Coat, Metal Burst. */
    case 130: case 189: case 320:           /* Sonic Boom, Endeavor, Final Gambit. */
        return 1;
    default:
        return 0;
    }
}

/* The protection policy uses the stat a usable attack actually benefits from.
 * Growth is in this group only under effective sun, as in setup_gain().
 * For a mixed attacker take the lower relevant stage. Do not reward an
 * increase in a stat that cannot benefit any available damaging move. */
static int setup_attack_stage(void *flow,void *npc,void *m,unsigned move) {
    switch(move) {
    case SETUP_SWORDS_DANCE: case SETUP_HONE_CLAWS:
        return R8(m,0xFC);
    case SETUP_NASTY_PLOT: case SETUP_TAIL_GLOW:
        return R8(m,0xFE);
    case SETUP_GROWTH: {
        if(FN(0x021A6CA0,u32,void*)(flow)!=1) return -1;
        unsigned categories=0;
        for(unsigned k=0;k<4;++k) {
            unsigned v=FN(0x021BB400,u32,void*,u32)(m,k);
            if(v==SETUP_FAKE_OUT || !recovery_usable(npc,m,v,k)) continue;
            unsigned category=move_field(v,2);
            if(category!=SETUP_PHYSICAL && category!=SETUP_SPECIAL) continue;
            unsigned effect=move_field(v,28);
            if(setup_fixed_damage(effect) || effect==297) continue;
            categories|=category;
        }
        if(categories==SETUP_PHYSICAL) return R8(m,0xFC);
        if(categories==SETUP_SPECIAL) return R8(m,0xFE);
        if(categories==SETUP_EITHER) {
            int atk=R8(m,0xFC),spatk=R8(m,0xFE);
            return atk<spatk ? atk : spatk;
        }
        return -1;
    }
    default: return -1;
    }
}

/* Keep native high/low scores and all outer eligibility checks. Only a safe
 * doll by itself stops favoring repeated boosts once the stage reaches +2. */
static int setup_protected_attack_score(int score,int stage,int safe_repeat,
                                        int safe_substitute,unsigned roll,int attack_score) {
    if(stage<0 || stage>=12) return score;
    if(safe_repeat) {
        int boost=100+(roll<230);
        if(score<boost) score=boost;
    } else if(safe_substitute) {
        int boost=100+(stage<=7);
        if(score<boost) score=boost;
        if(stage>7 && attack_score>1 && score>=attack_score)
            score=attack_score-1;
    }
    return score;
}

static unsigned setup_collect(void *ai,void *flow,void *m,void *player,
                              unsigned lock,unsigned player_ability,int defensive,int substitute,
                              SetupThreat out[6],int *sleep_hazard,int *doll_hazard,DrumThreats *drum) {
    unsigned count=0,target=R8(ai,0x95),weather=FN(0x021A6CA0,u32,void*)(flow);
    unsigned reflect=0,screen=0,seen_types=0;
    if(player_ability!=151) { /* Infiltrator ignores both screens. */
        reflect=r4_side_count(flow,1,0);
        screen=r4_side_count(flow,1,1);
    }
    unsigned walls=(reflect ? SETUP_PHYSICAL : 0)|(screen ? SETUP_SPECIAL : 0);
    if(drum) drum->walls=walls;
    for(unsigned i=0;i<(lock ? 1u : 4u);++i) {
        unsigned move=lock ? lock : R16(ai,0x4C+8*target+2*i);
        if(!setup_known_usable(player,move)) continue;
        if(move==214 || move==173) *sleep_hazard=1; /* Sleep Talk, Snore. */
        unsigned category=move_field(move,2);
        if(!category) {
            if(substitute && substitute_bypass_threat(flow,m,player,move)) {
                *doll_hazard=1;
                if(drum) {
                    unsigned priority=pivot_priority(flow,player,move);
                    if(priority>drum->substitute_priority) drum->substitute_priority=priority;
                }
            }
            continue;
        }
        unsigned effect_id=move_field(move,28);
        unsigned multi=effect_id==29 || effect_id==44 || effect_id==77 || effect_id==104;
        if(substitute && !drum && !multi) continue;
        u32 param[5];FN(0x021AA70C,void,void*,u32,void*,void*)(flow,move,player,param);
        unsigned type=R8(param,6),effect=type_effect(flow,player,m,type,move);
        if(type<18) seen_types|=1u<<type;
        if(!effect) continue;
        int fixed=setup_fixed_damage(effect_id);
        if(substitute && multi) *doll_hazard=1;
        if(drum) {
            if(!fixed && (walls&category) && setup_screen_applies(move)) drum->screened=1;
            else drum->unscreened=1;
            if(substitute && (multi || effect_id==154)) {
                unsigned priority=pivot_priority(flow,player,move);
                if(priority>drum->substitute_priority) drum->substitute_priority=priority;
            }
        }
        if(substitute) continue;
        if(fixed) effect=3; /* Immunities still apply. No weakness multiplier. */
        unsigned halves=setup_halves(flow,m,type,move,walls&category,weather,player_ability==127);
        /* Foul Play uses the defender's Attack, and fixed damage uses neither. */
        unsigned boosted=!fixed && effect_id!=297 && R8(player,category==SETUP_PHYSICAL ? 0xFC : 0xFE)>=8;
        unsigned defense_category=0;
        if(defensive && effect==4 && !boosted && move!=480 && move!=524) {
            /* Psyshock, Psystrike and Secret Sword still use Defense. */
            defense_category=move==473 || move==540 || move==548 ? SETUP_PHYSICAL : category;
        }
        unsigned priority=pivot_priority(flow,player,move);
        int weak_priority=defense_category && priority>SETUP_NEUTRAL_PRIORITY &&
            !multi && move!=SETUP_FAKE_OUT && move_field(move,3)<=40 &&
            ordinary_damage(move);
        out[count++]=(SetupThreat){setup_reduced(effect,halves),priority,boosted,multi,
            defense_category,weak_priority};
    }
    if(lock || substitute) return count;
    u8 one,two;FN(0x021BB6E8,void,void*,u8*,u8*)(player,&one,&two);
    unsigned types[2]={one,two};
    unsigned inferred=0;
    for(unsigned i=0;i<2;++i) {
        unsigned type=types[i];
        if(type>=18 || (i && type==types[0]) || (seen_types&(1u<<type))) continue;
        unsigned effect=type_effect(flow,player,m,type,0);
        if(effect<4) continue;
        unsigned defense_category=0;
        int need_defense=defensive && effect==4 && walls!=SETUP_EITHER;
        if(!inferred && (need_defense || walls==SETUP_PHYSICAL || walls==SETUP_SPECIAL))
            inferred=setup_inferred_categories(player);
        if(need_defense) defense_category=inferred;
        unsigned category=inferred ? inferred : SETUP_EITHER;
        unsigned halves=setup_halves(flow,m,type,0,(walls&category)==category,weather,player_ability==127);
        out[count++]=(SetupThreat){setup_reduced(effect,halves),SETUP_NEUTRAL_PRIORITY,0,0,defense_category,0};
    }
    return count;
}

static unsigned setup_order_speed(void *flow,void *m,int delta,unsigned a) {
    unsigned stage=R8(m,0x100);
    unsigned after=delta && stage<=12 ? setup_stage_after(stage,delta,a) : stage;
    if(after!=stage) R8(m,0x100)=after;
    unsigned speed=FN(0x021A0B1C,u32,void*,void*,u32)(flow,m,1)&0x1fff;
    if(after!=stage) R8(m,0x100)=stage;
    return speed;
}

static unsigned setup_foe_speed(void *flow,void *player) {
    if(setup_public_choice(flow,player)) return setup_order_speed(flow,player,0,0);
    u32 saved=setup_suspend_player_item(player);
    unsigned speed=setup_order_speed(flow,player,0,0);
    setup_resume_player_item(player,saved);
    return speed;
}

static int setup_npc_unreliable_order(void *flow,void *mon) {
    return ability(mon)==100 || usable_item(flow,mon,217) ||
           usable_item(flow,mon,210) || usable_item(flow,mon,279) ||
           usable_item(flow,mon,316);
}

static int setup_first(unsigned speed,unsigned other,unsigned priority,
                       unsigned opposing,int reliable) {
    return priority==opposing ? reliable && speed>other : priority>opposing;
}

static int setup_drum_screened(void *player,const DrumThreats *drum,unsigned lock) {
    if(!drum->walls || drum->unscreened) return 0;
    if(drum->screened) return 1;
    /* With no usable public attack, infer the attacking side from species. */
    return !lock && (drum->walls==SETUP_EITHER || drum->walls==setup_inferred_categories(player));
}

static void setup_scores(void *ai,void *flow,void *m,void *player) {
    if(!(R32(ai,0x40)&4)) return;
    int *scores=(int*)((u8*)ai+4);
    unsigned moves[4],choices=0,setups=0,outgoing_priority=0;
    int stored_power=0,attack_score=0;
    SetupGain gains[4];
    for(unsigned k=0;k<4;++k) {
        moves[k]=FN(0x021BB400,u32,void*,u32)(m,k);
        gains[k]=setup_gain(flow,m,moves[k]);
        if(scores[k]>0 && gains[k].applies) setups|=1u<<k;
    }
    if(!setups) return;
    void *npc=PTR(PTR(flow,4),0x14);
    for(unsigned k=0;k<4;++k) {
        unsigned move=moves[k];
        if(!recovery_usable(npc,m,move,k)) {
            setups&=~(1u<<k);
            continue;
        }
        ++choices;
        /* This attack is for the turn after setup; Fake Out's window closes. */
        if(scores[k]>0 && move!=SETUP_FAKE_OUT &&
           move_field(move,2) && actual_effect(flow,m,player,move)) {
            unsigned priority=pivot_priority(flow,m,move);
            if(priority>outgoing_priority) outgoing_priority=priority;
            if(scores[k]>attack_score) attack_score=scores[k];
            if(move==SETUP_STORED_POWER) stored_power=1;
        }
    }
    if(!setups || choices<2) return;

    unsigned lock=setup_player_lock(flow,player),lock_damage=0;
    SetupThreat threats[6];
    int safe_lock=lock && setup_encore_safe(flow,m,player,lock,&lock_damage);
    int sleep_hazard=0,doll_hazard=0;
    unsigned target=R8(ai,0x95);
    unsigned own_ability=ability(m);
    unsigned hp=R16(m,0x10),hp_cost=R16(m,0xE)/2;
    int drum_ready=hp>hp_cost && R8(m,0xFC)<12 && own_ability!=SETUP_CONTRARY;
    DrumThreats drum={0};
    DrumThreats *drum_view=0;
    if(drum_ready) for(unsigned k=0;k<4;++k)
        if((setups&(1u<<k)) && moves[k]==SETUP_BELLY_DRUM) drum_view=&drum;
    unsigned player_ability=(safe_lock && !drum_view) || active_condition(player,16)
        ? 0 : FN(0x021E0C2C,u32,u32)(target);
    unsigned def_stage=R8(m,0xFD),spdef_stage=R8(m,0xFF);
    unsigned relief_slots=0;
    if(player_ability!=SETUP_UNAWARE && own_ability!=SETUP_CONTRARY) {
        for(unsigned k=0;k<4;++k)
            if((setups&(1u<<k)) && gains[k].applies!=SETUP_UNAWARE_ONLY &&
                                   ((gains[k].defense && def_stage<12) ||
                                   (gains[k].special_defense && spdef_stage<12)))
                relief_slots|=1u<<k;
    }
    int substitute=FN(0x021BCCBC,u32,void*)(m)!=0;
    unsigned count=safe_lock && !drum_view ? 0 :
        setup_collect(ai,flow,m,player,lock,player_ability,relief_slots!=0,substitute,
                      threats,&sleep_hazard,&doll_hazard,drum_view);
    int safe_substitute=substitute && !doll_hazard;
    unsigned max_priority=SETUP_NEUTRAL_PRIORITY;
    for(unsigned i=0;i<count;++i)
        if(threats[i].priority>max_priority) max_priority=threats[i].priority;
    unsigned speed=setup_order_speed(flow,m,0,own_ability);
    unsigned opponent=setup_foe_speed(flow,player);
    int reliable=!setup_npc_unreliable_order(flow,m) && ability(player)!=100;
    unsigned roll=R32(ai,0xCC);
    if(roll>255) return;
    int full_hp=R16(m,0xE)==R16(m,0x10);
    int full_safety=full_hp &&
        (usable_item(flow,m,275) || (ability(m)==5 && !breaks_ability(player))) &&
        recovery_end_hp(flow,m,1,FN(0x021A6CA0,u32,void*)(flow))>0 &&
        ability(m)!=84 && ability(m)!=160 && ability(player)!=84 && ability(player)!=160;

    for(unsigned k=0;k<4;++k) if(setups&(1u<<k)) {
        unsigned move=moves[k];
        SetupGain gain=gains[k];
        unsigned priority=pivot_priority(flow,m,move);
        unsigned after=gain.speed ? setup_order_speed(flow,m,gain.speed,own_ability) : speed;
        int safe_sleep=active_condition(player,2) && !sleep_hazard &&
           !immediate_sleep_cure(player,m) &&
           setup_first(speed,opponent,priority,max_priority,reliable);
        if((safe_lock || safe_sleep) && scores[k]==100 && roll<230 &&
           setup_dance_can_raise(m,move,own_ability)) scores[k]=101;
        /* Bypass the native HP and high-rank deductions in protected turns.
         * A doll alone favors boosts below +2. Sleep and Encore can favor repeats. */
        if(scores[k]>=97 && own_ability!=SETUP_CONTRARY &&
           !prevention_diag.penalty[k]) {
            int stage=setup_attack_stage(flow,npc,m,move);
            scores[k]=setup_protected_attack_score(scores[k],stage,
                safe_lock || (safe_sleep && speed>opponent),safe_substitute,roll,attack_score);
        }
        /* Unaware ignores the relevant ranks. Speed gains and critical-hit
         * rate still work, as do attack boosts against it with Mold Breaker. */
        int unaware=player_ability==SETUP_UNAWARE && !substitute && gain.speed<=0 &&
            !stored_power && move!=SETUP_FOCUS_ENERGY &&
            (!breaks_ability(m) || gain.defense || gain.special_defense ||
             move==SETUP_DOUBLE_TEAM || move==SETUP_MINIMIZE);
        if(move==SETUP_BELLY_DRUM && drum_ready && !prevention_diag.penalty[k]) {
            int protected=(safe_lock && (lock_damage<hp-hp_cost ||
                setup_first(speed,opponent,priority,pivot_priority(flow,player,lock),reliable))) ||
                (substitute && (!drum.substitute_priority ||
                 setup_first(speed,opponent,priority,drum.substitute_priority,reliable)));
            if(safe_sleep || protected) {
                scores[k]+=2;
                if(scores[k]<101) scores[k]=101;
                continue;
            }
            int berry=player_ability!=127 && usable_item(flow,m,SETUP_SITRUS_BERRY);
            if((!unaware || safe_lock) && roll<205 && scores[k]>1 && !berry &&
               !setup_drum_screened(player,&drum,lock))
                --scores[k];
        }
        if(safe_lock || safe_sleep) continue;
        unsigned considered=gain.applies==SETUP_UNAWARE_ONLY ? 0 : count;
        unsigned penalty=unaware ? 230 : 0;
        int can_finish=full_safety && outgoing_priority;
        unsigned defense=0,special_defense=0;
        if(relief_slots&(1u<<k)) {
            if(def_stage<12)
                defense=setup_stage_after(def_stage,gain.defense,own_ability)-def_stage;
            if(spdef_stage<12)
                special_defense=setup_stage_after(spdef_stage,gain.special_defense,own_ability)-spdef_stage;
        }
        for(unsigned i=0;i<considered;++i) {
            SetupThreat t=threats[i];
            int first=outgoing_priority &&
                setup_first(after,opponent,outgoing_priority,t.priority,reliable);
            if(t.multi || !first) can_finish=0;
            unsigned risk=t.effect>=5 || t.boosted ? 230 :
                t.effect==4 ? (first ? 192 : 230) : 0;
            /* At full HP, a weak priority hit can precede the boost
             * without blocking relief for the relevant defense stat. */
            if(risk && t.defense_category &&
               ((full_hp && t.weak_priority) ||
                setup_first(speed,opponent,priority,t.priority,reliable))) {
                unsigned increase=defense;
                if(t.defense_category==SETUP_SPECIAL ||
                   (t.defense_category==SETUP_EITHER && special_defense<increase))
                    increase=special_defense;
                if(increase>=2) risk=0;
                else if(increase==1) risk-=64;
            }
            if(risk>penalty) penalty=risk;
        }
        if(!penalty || prevention_diag.penalty[k]) continue;
        if(can_finish && !unaware) {
            if(move==SETUP_SHELL_SMASH) continue;
            penalty=64;
        }
        if(roll<penalty && scores[k]>3) scores[k]-=3;
    }
}
