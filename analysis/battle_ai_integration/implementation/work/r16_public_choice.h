/* A successful exchange can make the player's Choice item public. Keep it
 * by battle-local mon ID. A hidden starting item or a lock alone proves nothing. */
static struct {
    void *main;
    unsigned turn;
    u16 known[24], npc_item, player_item;
    u8 npc_id, player_id;
} setup_items;

static void setup_items_reset(void *main) {
    __builtin_memset(&setup_items,0,sizeof(setup_items));
    setup_items.main=main;
}

static int setup_choice_item(unsigned item) {
    return item==220 || item==287 || item==297;
}

static int setup_item_exchange(void *mon) {
    unsigned move=FN(0x021BC6E8,u32,void*)(mon);
    return move==271 || move==415; /* Trick, Switcheroo. */
}

static void setup_observe_items(void *flow,void *m,void *player) {
    void *main=PTR(flow,4);
    if(setup_items.main!=main) setup_items_reset(main);
    unsigned id=R8(player,0x19),own_id=R8(m,0x19),turn=R32(flow,0x10);
    unsigned item=R16(player,0x12),own_item=R16(m,0x12);
    if(id>=24 || own_id>=24) return;
    if(setup_items.known[id]!=item) setup_items.known[id]=0;
    /* Both inventories must reflect the transfer and the participants must
     * be the same. Read the other inventory only to confirm the exchange. */
    if(setup_items.npc_item && setup_items.turn+1==turn &&
       setup_items.npc_id==own_id && setup_items.player_id==id &&
       item==setup_items.npc_item && own_item==setup_items.player_item &&
       item!=own_item && (setup_item_exchange(m) || setup_item_exchange(player)))
        setup_items.known[id]=item;
    setup_items.turn=turn;
    setup_items.npc_id=own_id;
    setup_items.player_id=id;
    setup_items.npc_item=setup_choice_item(own_item) ? own_item : 0;
    setup_items.player_item=setup_items.npc_item ? item : 0;
}

static int setup_public_choice(void *flow,void *player) {
    unsigned id=R8(player,0x19);
    return id<24 && setup_items.main==PTR(flow,4) && setup_items.known[id] &&
           usable_item(flow,player,setup_items.known[id]);
}
