/* Expert Encore can reuse the original probability and score commands.
 * These offsets are in the verified /a/1/6/9 Expert member, not overlay RAM. */
enum {
    ENCORE_MOVE = 227, ENCORE_COMPARE_OPERANDS = 0x1DF0,
    ENCORE_TRY_BONUS = 0x1E0A, ENCORE_NO_BONUS = 0x1E26,
    ENCORE_DISCOURAGE = 0x1E20,
    FLAME_CHARGE_MOVE = 488, FLAME_CHARGE_COMPARE_OPERANDS = 0x5776,
    FLAME_CHARGE_RETURN = 0x57A4, AGILITY_COMPARE_OPERANDS = 0x09DA
};

static int encore_previous_valid(void *player, unsigned move) {
    switch (move) {
    case 0: case 102: case 119: case 144: case 165: case 166: case ENCORE_MOVE:
        return 0; /* No move, Mimic, Mirror Move, Transform, Struggle, Sketch, Encore. */
    }
    if (move >= 560) return 0;
    unsigned slot = FN(0x021BB6B8,u32,void*,u32)(player,move);
    return slot < 4 && FN(0x021BB4C4,u32,void*,u32)(player,slot);
}

static int encore_expected_first(void *ai, void *flow, void *m, void *player,
                                 unsigned previous) {
    unsigned target = R8(ai,0x95);
    int opponent_priority = 0;
    /* Compare against an ordinary action and any other revealed move.
     * Repeating the last move does not change which move Encore locks. */
    unsigned public_ability = active_condition(player,16) ? 0 :
        FN(0x021E0C2C,u32,u32)(target);
    for (unsigned slot = 0; slot < 4; ++slot) {
        unsigned move = R16(ai,0x4C+8*target+2*slot);
        if (!move || move >= 560 || move == previous) continue;
        int priority = (int)move_field(move,6);
        if (public_ability == 158 && !move_field(move,2)) ++priority;
        if (priority > opponent_priority) opponent_priority = priority;
    }
    int priority = (int)FN(0x021A0AC0,u32,void*,u32,void*)(flow,ENCORE_MOVE,m) - 7;
    if (priority != opponent_priority) return priority > opponent_priority;
    unsigned speed = FN(0x021A0B1C,u32,void*,void*,u32)(flow,m,0);
    unsigned opponent_speed = FN(0x021A0B1C,u32,void*,void*,u32)(flow,player,0);
    if (FN(0x021D61B4,u32,u32)(1)) return speed < opponent_speed;
    return speed > opponent_speed;
}

static unsigned encore_expert_branch(void *ai, void *flow, void *m, void *player) {
    if (active_condition(player,23)) return ENCORE_NO_BONUS; /* Basic already penalizes. */
    unsigned previous = R16(PTR(ai,0xC0),0x14C);
    if (!encore_previous_valid(player,previous) ||
        !encore_expected_first(ai,flow,m,player,previous)) return ENCORE_DISCOURAGE;
    if (!move_field(previous,2)) {
        if (sleep_kind(previous) || move_field(previous,11) == 6)
            return ENCORE_DISCOURAGE;
        return ENCORE_TRY_BONUS;
    }
    unsigned effect = actual_effect(flow,player,m,previous);
    if (!effect) return ENCORE_TRY_BONUS;
    if (effect != 1 || move_field(previous,28) == 228 || !ordinary_damage(previous))
        return ENCORE_DISCOURAGE;
    /* One deterministic normal maximum roll for the observed move only.
     * Zero or unsupported damage cannot certify survival on a 1/4 hit. */
    unsigned damage = r4_damage_max(flow,player,m,previous);
    return damage && damage < R16(m,0x10) ? ENCORE_TRY_BONUS : ENCORE_NO_BONUS;
}

static int setup_expert_speed_comparison(unsigned move,unsigned offset) {
    switch(move) {
    case 97: case 397: case 475: /* Agility, Rock Polish, Autotomize. */
        return offset==AGILITY_COMPARE_OPERANDS;
    case 349: return offset==0x37FC; /* Dragon Dance. */
    case 483: return offset==0x56BA; /* Quiver Dance. */
    case 508: return offset==0x5ABE; /* Shift Gear. */
    default: return 0;
    }
}

u32 encore_speed_command(void *vm, void *ai) {
    u8 *script = PTR(ai,0xAC);
    void *m, *player;
    unsigned move=R16(ai,2),slot=R8(ai,1);
    unsigned offset=(u32)PTR(vm,0x20)-(u32)script;
    int bond=move==194 && offset==0x2000;
    int encore=move==ENCORE_MOVE && offset==ENCORE_COMPARE_OPERANDS;
    int flame_charge=move==FLAME_CHARGE_MOVE && offset==FLAME_CHARGE_COMPARE_OPERANDS;
    if ((!bond && !encore && !flame_charge && !setup_expert_speed_comparison(move,offset)) ||
        R8(ai,0x45)!=2 || !(R32(ai,0x40)&4) || slot>=4 ||
        !r10_score_context(ai,&m,&player) || !query_begin())
        return FN(0x02180C64,u32,void*,void*)(vm,ai);
    if (bond) {
        void *flow=PTR(ai,0xB4);
        /* Compare with the opponent's last observed usable move. If none is
         * public, keep the existing ordinary-priority assumption. */
        unsigned previous=R16(PTR(ai,0xC0),0x14C);
        unsigned opposing=7;
        if(encore_previous_valid(player,previous)) {
            opposing=(unsigned)((int)move_field(previous,6)+7);
            if(!active_condition(player,16) && !move_field(previous,2) &&
               FN(0x021E0C2C,u32,u32)(R8(ai,0x95))==158) ++opposing;
        }
        unsigned priority=FN(0x021A0AC0,u32,void*,u32,void*)(flow,move,m);
        if(priority!=opposing) {
            FN(0x02015A18,u32,void*)(vm);
            int delta=(int)FN(0x02015A18,u32,void*)(vm);
            if(priority<opposing) PTR(vm,0x20)=(u8*)PTR(vm,0x20)+delta;
            query_end();
            return R32(ai,0xC4);
        }
        u32 result=FN(0x02180C64,u32,void*,void*)(vm,ai);
        query_end();
        return result;
    }
    if (encore) {
        unsigned branch=encore_expert_branch(ai,PTR(ai,0xB4),m,player);
        query_end();
        PTR(vm,0x20)=script+branch;
        return R32(ai,0xC4);
    }
    if (flame_charge) {
        void *flow=PTR(ai,0xB4);
        int score=((int*)((u8*)ai+4))[slot];
        /* Keep the original attack and immunity scores. Only the Expert
         * speed incentive uses Agility's native comparison and random gate. */
        int can_gain=score>0 && score<104 && R8(m,0x100)<12 && ability(m)!=126 &&
            actual_effect(flow,m,player,move);
        PTR(vm,0x20)=script+(can_gain ? AGILITY_COMPARE_OPERANDS : FLAME_CHARGE_RETURN);
        if (!can_gain) {
            query_end();
            return R32(ai,0xC4);
        }
    }
    u32 saved=setup_suspend_player_item(player);
    u32 result=FN(0x02180C64,u32,void*,void*)(vm,ai);
    setup_resume_player_item(player,saved);
    query_end();
    return result;
}
