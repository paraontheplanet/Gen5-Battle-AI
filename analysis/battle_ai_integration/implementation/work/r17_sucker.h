enum { SUCKER_PUNCH=389 };

static struct {
    void *flow,*actor,*foe;
    u32 turn;
    s16 score[4];
    u16 moves[4];
} sucker_view;

static void sucker_capture(void *ai,void *flow,void *m,void *foe) {
    sucker_view.flow=0;
    if(FN(0x021BB6B8,u32,void*,u32)(m,SUCKER_PUNCH)>=4) return;
    for(unsigned slot=0;slot<4;++slot) {
        unsigned move=FN(0x021BB400,u32,void*,u32)(m,slot);
        sucker_view.score[slot]=((int*)((u8*)ai+4))[slot];
        sucker_view.moves[slot]=move;
    }
    sucker_view.actor=m;sucker_view.foe=foe;sucker_view.turn=R32(flow,0x10);
    sucker_view.flow=flow;
}

static int sucker_likely_fails(void *flow,void *m,void *foe,u32 npc_word,u32 player_word) {
    unsigned command=player_word&15;
    if(command==3) return 1;
    if(command!=1) return 0;
    unsigned attack=(player_word>>7)&65535;
    if(!attack || attack>=560) return 0;
    return !move_field(attack,2) || pivot_first(flow,foe,m,attack,npc_word);
}

static void sucker_reconsider(void *server) {
    void *flow=sucker_view.flow;sucker_view.flow=0;
    if(!flow || flow!=PTR(server,0x44) || R32(flow,0x10)!=sucker_view.turn ||
       R8(server,0xE4)!=1 || R8(server,0xE5)!=1) return;
    u32 *actions=(u32*)((u8*)server+0xB4);
    u32 word=actions[3];
    if((word&15)!=1 || (word>>7)!=SUCKER_PUNCH) return;
    void *main=PTR(flow,4),*endpoint=PTR(server,0x20);
    if(!scope(main) || !endpoint || R32(endpoint,8)!=4) return;
    void *npc=PTR(main,0x14);
    u32 *payload=PTR(endpoint,4),*client_word=(u32*)((u8*)npc+0x12C);
    if(!payload || *payload!=word || *client_word!=word) return;

    void *m=mon_at(party(flow,1),0),*foe=mon_at(party(flow,0),0);
    void *client_view=PTR(npc,4);
    if(!client_view || m!=sucker_view.actor || foe!=sucker_view.foe ||
       !R16(m,0x10) || !R16(foe,0x10)) return;
    void *client_m=mon_at(r10_client_party(client_view,1),0);
    if(!client_m || R8(client_m,0x19)!=R8(m,0x19) || !query_begin()) return;
    u32 replacement=0;
    int best=0;
    if(sucker_likely_fails(flow,m,foe,word,actions[0])) {
        for(unsigned slot=0;slot<4;++slot) {
            unsigned move=sucker_view.moves[slot];
            int score=sucker_view.score[slot];
            if(!move || move==SUCKER_PUNCH || score<=best ||
               FN(0x021BB400,u32,void*,u32)(client_m,slot)!=move ||
               !pivot_usable(npc,client_m,move,slot) ||
               !FN(0x021BB4C4,u32,void*,u32)(m,slot)) continue;
            u32 rng_backup[6],alternate=0;
            unsigned target=FN(0x021BE160,u32,void*,void*,void*,u32,u32*)
                (main,client_view,client_m,move,rng_backup);
            if(target>6) continue;
            FN(0x021BE238,void,u32*,u32,u32)(&alternate,move,target);
            if(alternate!=(1u|(move<<7)|(target<<4))) continue;
            best=score;replacement=alternate;
        }
    }
    query_end();
    if(!replacement || bw2_random(npc)>=205) return;
    actions[3]=replacement;*payload=replacement;*client_word=replacement;
    shin_diag.final_word=replacement;
}
