/* The native speed event respects Embargo. Use it only for the synchronous
 * AI speed query so weather, paralysis, abilities and Trick Room keep their
 * normal calculation without the player's held-item modifiers. */
enum { SETUP_EMBARGO_WORD=0x1C+4*19 };

static u32 setup_suspend_player_item(void *player) {
    u32 saved=R32(player,SETUP_EMBARGO_WORD);
    R32(player,SETUP_EMBARGO_WORD)=saved|1;
    return saved;
}

static void setup_resume_player_item(void *player,u32 saved) {
    R32(player,SETUP_EMBARGO_WORD)=saved;
}
