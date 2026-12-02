/* R10 replaces the original delta before its sole addition. */
static int choice_score_bad_target(unsigned item) {
    return item==215 || item==220 || item==287 || item==297 ||
           item==278 || item==279 || item==288 || (item>=289 && item<=294) ||
           item==272 || item==273 || item==281;
}
static int r10_choice_delta(void *ai,int native) {
    unsigned move=R16(ai,2),slot=R8(ai,1);
    void *m=PTR(ai,0xBC),*player=PTR(ai,0xC0),*server_m,*server_player;
    if(native!=5 || R8(ai,0x45)!=2 || !(R32(ai,0x40)&4) || slot>=4 ||
       (move!=271 && move!=415) || !r10_score_context(ai,&server_m,&server_player)) return native;
    unsigned item=R16(m,0x12);
    if((item!=220 && item!=287 && item!=297) ||
       choice_score_bad_target(R16(player,0x12)) ||
       !FN(0x021BB4C4,u32,void*,u32)(m,slot)) return native;
    unsigned count=0;
    for(unsigned k=0;k<4;++k) {
        unsigned v=FN(0x021BB400,u32,void*,u32)(player,k);
        if(v>=560) return native;
        if(v && !move_field(v,2)) ++count;
    }
    if(R16(player,0x12)==538 || count>=3) return 4;
    if(count==2) {
        unsigned roll=R32(ai,0xCC);
        return roll>255 ? native : roll<205 ? 4 : 0;
    }
    return -3;
}
/* Opcode4's original signed operand, PC advance, zero floor and return ABI.
 * Unrelated commands and non-Choice Trick item policies retain their delta. */
u32 r10_score_command(void *vm,void *ai) {
    unsigned offset=(u32)PTR(vm,0x20)-(u32)PTR(ai,0xAC);
    int delta=(int)FN(0x02015A18,u32,void*)(vm);
    delta=r10_choice_delta(ai,delta);
    delta=sleep_native_delta(ai,delta);
    /* The old Ground immunity script recognizes only Mold Breaker (104). */
    if(delta==-12 && R8(ai,0x45)==0 && offset==0x2368) {
        void *m,*player;
        if(r10_score_context(ai,&m,&player) &&
           ai_mold_filter(m) && r17_ai_type(PTR(ai,0xB4),R8(m,0x19),R8(player,0x19),R16(ai,2)))
            delta=0;
    }
    unsigned move=R16(ai,2);
    if(R8(ai,0x45)==2 && (phaze_move(move) || retaliation_move(move))) {
        void *m,*player;
        if(r10_score_context(ai,&m,&player)) delta=0;
    }
    /* This +1 is the Expert bonus for trapping an already afflicted target. */
    if(delta==1 && R8(ai,0x45)==2 && offset==0x18E8) {
        void *m,*player;
        if(r10_score_context(ai,&m,&player) && FN(0x021BCCBC,u32,void*)(player) &&
           !move_flag(R16(ai,2),13)) delta=0;
    }
    int *score=(int*)((u8*)ai+4+4*R8(ai,1));
    *score+=delta;if(*score<0)*score=0;
    return R32(ai,0xC4);
}

u32 substitute_attack_can_faint(void *vm,void *ai) {
    /* Evaluate Attack's first KO branch: continue to the ordinary damage
     * comparison when a single hit can only reach the substitute. */
    if(R8(ai,0x45)==1 && (u32)PTR(vm,0x20)-(u32)PTR(ai,0xAC)==8) {
        void *m,*player;
        if(r10_score_context(ai,&m,&player)) {
            unsigned move=R16(ai,2),kind=multihit_kind(move);
            if(retaliation_move(move) || kind) {
                int ko=0;
                if(kind && query_begin()) {
                    ko=multihit_ko(PTR(ai,0xB4),m,player,move,kind);
                    query_end();
                }
                FN(0x02015A18,u32,void*)(vm);
                int offset=(int)FN(0x02015A18,u32,void*)(vm);
                if(ko) PTR(vm,0x20)=(u8*)PTR(vm,0x20)+offset;
                return R32(ai,0xC4);
            }
            if(!FN(0x021BCCBC,u32,void*)(player))
                return FN(0x02180F90,u32,void*,void*)(vm,ai);
            /* The live damage list sends even flagged sound attacks to the doll. */
            if(move && move<560 && move_field(move,2) &&
               (!move_flag(move,13) || move_flag(move,8))) {
                unsigned effect=move_field(move,28);
                if(effect!=29 && effect!=44 && effect!=77 && effect!=104) {
                    FN(0x02015A18,u32,void*)(vm); /* Attacker operand. */
                    FN(0x02015A18,u32,void*)(vm); /* Relative KO branch. */
                    return R32(ai,0xC4);
                }
            }
        }
    }
    return FN(0x02180F90,u32,void*,void*)(vm,ai);
}
