/* Client and server own separate BattleMons. Validate the active slots and
 * map their stable IDs before mechanics queries; never compare their pointers. */
static void *r10_client_party(void *con,unsigned side) {
    return (u8*)con+4+0x1C*side;
}
static int r10_score_context(void *ai,void **attacker,void **defender) {
    void *main=PTR(ai,0xB0),*flow=PTR(ai,0xB4),*con=PTR(ai,0xB8);
    if(!scope(main) || !flow || PTR(flow,4)!=main || R8(ai,0x94)!=1 ||
       R8(ai,0x95)!=0 || !con) return 0;
    void *server=PTR(main,8),*npc=PTR(main,0x14);
    if(!server || PTR(server,0x44)!=flow || PTR(npc,4)!=con) return 0;
    void *clients[2]={PTR(ai,0xC0),PTR(ai,0xBC)};
    void *servers[2]={mon_at(party(flow,0),0),mon_at(party(flow,1),0)};
    for(unsigned side=0;side<2;++side) {
        void *p=r10_client_party(con,side),*m=clients[side],*s=servers[side];
        if(!m || !s || member(p,m)!=0 || R8(m,0x19)>=24 ||
           R8(m,0x19)!=R8(s,0x19) || !R16(m,0x10) || !R16(s,0x10)) return 0;
        for(unsigned k=0;k<4;++k)
            if(FN(0x021BB400,u32,void*,u32)(m,k)!=
               FN(0x021BB400,u32,void*,u32)(s,k)) return 0;
    }
    if(R8(clients[0],0x19)==R8(clients[1],0x19)) return 0;
    *attacker=servers[1];*defender=servers[0];return 1;
}
